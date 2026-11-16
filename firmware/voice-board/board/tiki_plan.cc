#include "tiki_plan.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "application.h"
#include "assets/lang_config.h"
#include "mcp_server.h"
#include "tiki_most.h"

#define TAG "TikiPlan"

namespace tiki_plan {
namespace {

constexpr int CZEKAJ_MS = 2000;                      // odpowiedź ekranu przychodzi zwykle w ~50 ms
constexpr int64_t OPIS_WAZNY_US = 3 * 60 * 1000000LL;  // starszy opis = pytamy ekran od nowa

std::mutex mutex_;
std::string opis_;            // ostatni opis planu z ekranu
int64_t opis_kiedy_ = 0;
SemaphoreHandle_t odpowiedz_ = nullptr;
int czekam_na_ = -1, nastepne_id_ = 1;
std::string wynik_;

// tekst do JSON bez cudzysłowów, ukośników i znaków sterujących (nazwy i tak są krótkie)
std::string Czysty(const std::string& s, size_t maks) {
    std::string w;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\' || c < 0x20) continue;
        w += static_cast<char>(c);
        if (w.size() >= maks) break;
    }
    return w;
}

// wysyła polecenie do ekranu i czeka na wynik; zwraca tekst dla modelu
std::string Zapytaj(const char* typ, const std::string& pola) {
    int id;
    {
        std::lock_guard<std::mutex> l(mutex_);
        id = nastepne_id_++;
        czekam_na_ = id;
        wynik_.clear();
    }
    xSemaphoreTake(odpowiedz_, 0);  // stara, spóźniona odpowiedź
    char linia[400];
    snprintf(linia, sizeof(linia), "{\"t\":\"%s\",\"id\":%d%s%s}", typ, id, pola.empty() ? "" : ",", pola.c_str());
    tiki_most::Wyslij(linia);
    ESP_LOGI(TAG, "do ekranu: %s", linia);
    if (xSemaphoreTake(odpowiedz_, pdMS_TO_TICKS(CZEKAJ_MS)) != pdTRUE) {
        std::lock_guard<std::mutex> l(mutex_);
        czekam_na_ = -1;
        return "error: Tiki's screen did not answer (it may be off or not on Wi-Fi). Nothing was changed.";
    }
    std::lock_guard<std::mutex> l(mutex_);
    czekam_na_ = -1;
    return wynik_;
}

// pory: „morning,evening” albo po polsku (rano, południe, wieczór, noc) -> bity 0..3
int Pory(const std::string& s) {
    int p = 0;
    auto jest = [&](const char* a) { return s.find(a) != std::string::npos; };
    if (jest("morning") || jest("rano")) p |= 1;
    if (jest("noon") || jest("lunch") || jest("midday") || jest("południe") || jest("poludnie")) p |= 2;
    if (jest("evening") || jest("wiecz")) p |= 4;
    if (jest("night") || jest("bed") || jest("noc")) p |= 8;
    return p;
}

int Pora(const std::string& s) {
    const int p = Pory(s);
    for (int j = 0; j < 4; j++) if (p == 1 << j) return j;
    return -1;   // „now” albo nic: ekran sam wybierze tę, która czeka
}

const char* Ikona(const std::string& s) {
    if (s == "phone") return "telefon";
    if (s == "list" || s == "shopping") return "lista";
    if (s == "clock") return "zegar";
    if (s == "bell") return "dzwonek";
    return "kalendarz";
}

const char* const OPIS_POR =
    "Times of day = compartments of Tiki's weekly pill capsule: morning 8:00 (compartment 1), noon 12:00 "
    "(compartment 2), evening 18:00 (compartment 3), night 22:00 (compartment 4). ";

void Przypomnij(const std::string& tekst) {
    auto& app = Application::GetInstance();
    app.Schedule([tekst]() {
        auto& app = Application::GetInstance();
        app.PlaySound(Lang::Sounds::OGG_POPUP);
        if (app.GetDeviceState() != kDeviceStateIdle) {
            ESP_LOGI(TAG, "przypomnienie bez głosu (trwa rozmowa): %s", tekst.c_str());
            return;
        }
        // Zdanie jako „słowo budzące”: serwer bierze je jak wypowiedź użytkownika i odpowiada głosem.
        const std::string prosba = "Przypomnij mi teraz jednym krótkim zdaniem: " + tekst + ".";
        ESP_LOGI(TAG, "przypomnienie na głos: %s", prosba.c_str());
        app.WakeWordInvoke(prosba);
    });
}

}  // namespace

void DodajNarzedzia() {
    if (!odpowiedz_) odpowiedz_ = xSemaphoreCreateBinary();
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool("self.tiki_plan.get",
        std::string("Get the user's plan for today from Tiki's screen: medicines by time of day with status "
                    "(taken, waiting now, not yet, skipped) and today's tasks with times. ") + OPIS_POR +
            "Use it when the user asks what they have today, what pills to take, or before changing the plan.",
        PropertyList(), [](const PropertyList&) -> ReturnValue {
            {
                std::lock_guard<std::mutex> l(mutex_);
                if (!opis_.empty() && esp_timer_get_time() - opis_kiedy_ < OPIS_WAZNY_US) return opis_;
            }
            return Zapytaj("plan_pokaz", "");
        });

    mcp.AddTool("self.tiki_plan.add_medicine",
        std::string("Add a medicine to Tiki's plan (or change times of one already there). ") + OPIS_POR +
            "name: short name as the user says it, max about 12 letters (e.g. 'magnez', 'witamina D'). "
            "times: comma-separated from morning, noon, evening, night. count: pills per dose, 1 or 2. "
            "Confirm briefly what you added.",
        PropertyList({Property("name", kPropertyTypeString), Property("times", kPropertyTypeString),
                      Property("count", kPropertyTypeInteger, 1, 1, 2)}),
        [](const PropertyList& p) -> ReturnValue {
            const int pory = Pory(p["times"].value<std::string>());
            if (!pory) return std::string("error: times must contain morning, noon, evening or night");
            char pola[200];
            snprintf(pola, sizeof(pola), "\"nazwa\":\"%s\",\"pory\":%d,\"ile\":%d",
                     Czysty(p["name"].value<std::string>(), 40).c_str(), pory, p["count"].value<int>());
            return Zapytaj("plan_lek", pola);
        });

    mcp.AddTool("self.tiki_plan.add_task",
        "Add a task or reminder for today to Tiki's day ring (e.g. call mum at 15:00). If a task with this name "
        "exists, its time is changed. name: max about 12 letters. time: HH:MM, 24h. icon: phone, list, calendar, "
        "clock or bell. Tiki will remind the user at that time.",
        PropertyList({Property("name", kPropertyTypeString), Property("time", kPropertyTypeString),
                      Property("icon", kPropertyTypeString, std::string("calendar"))}),
        [](const PropertyList& p) -> ReturnValue {
            int h = -1, m = 0;
            const std::string t = p["time"].value<std::string>();
            if (sscanf(t.c_str(), "%d:%d", &h, &m) < 1 || h < 0 || h > 23 || m < 0 || m > 59)
                return std::string("error: time must be HH:MM (24h)");
            char pola[200];
            snprintf(pola, sizeof(pola), "\"nazwa\":\"%s\",\"min\":%d,\"ik\":\"%s\"",
                     Czysty(p["name"].value<std::string>(), 40).c_str(), h * 60 + m,
                     Ikona(p["icon"].value<std::string>()));
            return Zapytaj("plan_zadanie", pola);
        });

    mcp.AddTool("self.tiki_plan.remove",
        "Remove a task or a medicine from Tiki's plan by its name (as shown by self.tiki_plan.get).",
        PropertyList({Property("name", kPropertyTypeString)}),
        [](const PropertyList& p) -> ReturnValue {
            char pola[120];
            snprintf(pola, sizeof(pola), "\"nazwa\":\"%s\"", Czysty(p["name"].value<std::string>(), 40).c_str());
            return Zapytaj("plan_usun", pola);
        });

    mcp.AddTool("self.tiki_plan.mark_taken",
        std::string("Mark a dose as taken when the user says they took their pills. ") + OPIS_POR +
            "time: morning, noon, evening, night, or now (the dose that is due).",
        PropertyList({Property("time", kPropertyTypeString, std::string("now"))}),
        [](const PropertyList& p) -> ReturnValue {
            char pola[40];
            snprintf(pola, sizeof(pola), "\"pora\":%d", Pora(p["time"].value<std::string>()));
            return Zapytaj("plan_wziete", pola);
        });

    mcp.AddTool("self.tiki_plan.mark_not_taken",
        "Undo 'taken' for a dose when the user says they did NOT take it yet or it was marked by mistake. "
        "time: morning, noon, evening, night, or last (the one marked most recently).",
        PropertyList({Property("time", kPropertyTypeString, std::string("last"))}),
        [](const PropertyList& p) -> ReturnValue {
            char pola[40];
            snprintf(pola, sizeof(pola), "\"pora\":%d", Pora(p["time"].value<std::string>()));
            return Zapytaj("plan_niewziete", pola);
        });
}

bool Polecenie(const char* json) {
    if (!strstr(json, "\"plan") && !strstr(json, "\"przypomnij\"") && !strstr(json, "\"sluchaj\"")) return false;
    cJSON* j = cJSON_Parse(json);
    if (!j) return false;
    bool moje = false;
    const cJSON* t = cJSON_GetObjectItem(j, "t");
    const cJSON* opis = cJSON_GetObjectItem(j, "opis");
    if (cJSON_IsString(t)) {
        if (!strcmp(t->valuestring, "plan") && cJSON_IsString(opis)) {
            std::lock_guard<std::mutex> l(mutex_);
            opis_ = opis->valuestring;
            opis_kiedy_ = esp_timer_get_time();
            moje = true;
        } else if (!strcmp(t->valuestring, "plan_wynik")) {
            const cJSON* id = cJSON_GetObjectItem(j, "id");
            const cJSON* w = cJSON_GetObjectItem(j, "wynik");
            const std::string wynik = cJSON_IsString(w) ? w->valuestring : "";
            const char* znaczy = wynik == "ok"       ? "done"
                                 : wynik == "juz_jest" ? "it was already there; updated / nothing to change"
                                 : wynik == "pelno"    ? "no free place (max 5 medicines and 5 tasks); ask what to remove"
                                 : wynik == "brak"     ? "not found"
                                                       : "not accepted (invalid or the last medicine)";
            std::lock_guard<std::mutex> l(mutex_);
            if (cJSON_IsString(opis)) {
                opis_ = opis->valuestring;
                opis_kiedy_ = esp_timer_get_time();
            }
            if (cJSON_IsNumber(id) && id->valueint == czekam_na_) {
                wynik_ = std::string("result: ") + znaczy + ". Plan now: " + opis_;
                xSemaphoreGive(odpowiedz_);
            }
            moje = true;
        } else if (!strcmp(t->valuestring, "przypomnij")) {
            const cJSON* tekst = cJSON_GetObjectItem(j, "tekst");
            Przypomnij(cJSON_IsString(tekst) ? tekst->valuestring : "czas na lek");
            moje = true;
        } else if (!strcmp(t->valuestring, "sluchaj")) {
            Application::GetInstance().Schedule([]() {
                auto& app = Application::GetInstance();
                if (app.GetDeviceState() == kDeviceStateIdle) app.ToggleChatState();
            });
            moje = true;
        }
    }
    cJSON_Delete(j);
    return moje;
}

}  // namespace tiki_plan
