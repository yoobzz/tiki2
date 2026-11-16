#include "tiki_pasek.h"

#include "device_state.h"
#include "mcp_server.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <led_strip.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>

#define TAG "TikiPasek"

namespace tiki_pasek {
namespace {

constexpr int MAKS = 16;
constexpr int TAKT_MS = 40;
constexpr int64_t LEK_MAKS_US = 30LL * 60 * 1000 * 1000;   // komora świeci najdłużej 30 min
// diody nad komorami kapsuły (komory x = -21,9 / -7,3 / 7,3 / 21,9 mm, diody co 10,4 mm od środka)
constexpr int DIODA_KOMORY[4] = {0, 1, 3, 4};

enum class Efekt { stale, oddech, fala, blysk };

std::mutex mutex_;
led_strip_handle_t pasek_ = nullptr;
esp_timer_handle_t zegar_ = nullptr;
int ile_ = 0;
uint32_t krok_ = 0;

int stan_ = kDeviceStateUnknown;
bool glos_ = false;
int komora_ = 0;                 // 0 = brak
int64_t komora_od_ = 0;
struct Sygnal { uint8_t r, g, b; Efekt e; int64_t do_us; } sygnal_ = {0, 0, 0, Efekt::stale, 0};

float Puls(float t, float hz) { return 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(M_PI) * t * hz); }

void Ustaw(int i, float r, float g, float b) {
    led_strip_set_pixel(pasek_, i, static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
                        static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)), static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)));
}

// fala: jasny punkt przebiega od lewej do prawej
float Fala(int i, float t, float hz) {
    const float poz = std::fmod(t * hz * (ile_ + 2), static_cast<float>(ile_ + 2)) - 1.0f;
    return std::max(0.0f, 1.0f - std::fabs(i - poz) * 0.7f);
}

// czy coś się rusza (potrzebny zegar)
bool Animuje(int64_t teraz) {
    if (komora_ > 0) return true;
    if (sygnal_.do_us > teraz) return sygnal_.e != Efekt::stale;
    switch (stan_) {
        case kDeviceStateStarting: case kDeviceStateConnecting: case kDeviceStateSpeaking:
        case kDeviceStateWifiConfiguring: case kDeviceStateUpgrading: case kDeviceStateActivating:
            return true;
        default:
            return false;
    }
}

void Rysuj() {
    if (!pasek_) return;
    const int64_t teraz = esp_timer_get_time();
    const float t = krok_ * TAKT_MS / 1000.0f;
    if (komora_ > 0 && teraz - komora_od_ > LEK_MAKS_US) komora_ = 0;

    led_strip_clear(pasek_);
    if (komora_ > 0) {
        // lek: bursztyn nad komorą, reszta paska ledwo się żarzy, żeby było widać, która to komora
        const int d = std::min(DIODA_KOMORY[komora_ - 1], ile_ - 1);
        const float k = 0.15f + 0.85f * Puls(t, 0.8f);
        for (int i = 0; i < ile_; i++) Ustaw(i, 4, 2, 0);
        Ustaw(d, 255 * k, 110 * k, 0);
    } else if (sygnal_.do_us > teraz) {
        for (int i = 0; i < ile_; i++) {
            float k = 1.0f;
            if (sygnal_.e == Efekt::oddech) k = 0.1f + 0.9f * Puls(t, 0.6f);
            else if (sygnal_.e == Efekt::fala) k = Fala(i, t, 0.8f);
            else if (sygnal_.e == Efekt::blysk) k = std::fmod(t * 2.0f, 1.0f) < 0.5f ? 1.0f : 0.0f;
            Ustaw(i, sygnal_.r * k, sygnal_.g * k, sygnal_.b * k);
        }
    } else {
        const float srodek = (ile_ - 1) / 2.0f;
        switch (stan_) {
            case kDeviceStateStarting:
            case kDeviceStateConnecting:
            case kDeviceStateActivating:
                for (int i = 0; i < ile_; i++) Ustaw(i, 0, 40 * Fala(i, t, 0.7f), 0);
                break;
            case kDeviceStateWifiConfiguring:
                for (int i = 0; i < ile_; i++) Ustaw(i, 0, std::fmod(t, 1.0f) < 0.5f ? 40 : 0, 0);
                break;
            case kDeviceStateUpgrading:
                for (int i = 0; i < ile_; i++) Ustaw(i, 0, std::fmod(t * 4, 1.0f) < 0.5f ? 40 : 0, 0);
                break;
            case kDeviceStateListening:
            case kDeviceStateAudioTesting: {
                // lawenda (#9B8EC9) w środku paska; gdy słyszy głos – jaśniej i szerzej
                const float jas = glos_ ? 1.0f : 0.35f, zasieg = glos_ ? 2.2f : 1.2f;
                for (int i = 0; i < ile_; i++) {
                    const float k = jas * std::max(0.0f, 1.0f - std::fabs(i - srodek) / zasieg);
                    Ustaw(i, 120 * k, 90 * k, 200 * k);
                }
                break;
            }
            case kDeviceStateSpeaking:
            case kDeviceStateNotifying:
                for (int i = 0; i < ile_; i++) {
                    const float k = 0.15f + 0.85f * Fala(i, t, 0.9f);
                    Ustaw(i, 0, 30 * k, 160 * k);
                }
                break;
            default:
                break;   // spoczynek: zgaszona
        }
    }
    led_strip_refresh(pasek_);

    if (zegar_) {
        if (Animuje(teraz)) {
            if (!esp_timer_is_active(zegar_)) esp_timer_start_periodic(zegar_, TAKT_MS * 1000);
        } else if (sygnal_.do_us > teraz) {
            // stały sygnał: jeden takt po jego końcu, żeby zgasić
            if (!esp_timer_is_active(zegar_)) esp_timer_start_once(zegar_, sygnal_.do_us - teraz + 1000);
        } else {
            esp_timer_stop(zegar_);
        }
    }
}

Efekt EfektZNazwy(const std::string& n) {
    if (n == "oddech" || n == "breathe") return Efekt::oddech;
    if (n == "fala" || n == "flow") return Efekt::fala;
    if (n == "blysk" || n == "flash") return Efekt::blysk;
    return Efekt::stale;
}

void Sygnalizuj(int r, int g, int b, Efekt e, int sekundy) {
    std::lock_guard<std::mutex> l(mutex_);
    sygnal_ = {static_cast<uint8_t>(std::clamp(r, 0, 255)), static_cast<uint8_t>(std::clamp(g, 0, 255)),
               static_cast<uint8_t>(std::clamp(b, 0, 255)), e, esp_timer_get_time() + std::clamp(sekundy, 1, 60) * 1000000LL};
    if (zegar_) esp_timer_stop(zegar_);
    Rysuj();
}

void DodajNarzedzia() {
    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.light_line.show_chamber",
        "Light up the LED line above one chamber of today's pill capsule (amber pulsing) so the user knows "
        "which little door to open. Use it when it is time to take medicine. chamber: 1-4 from the left.",
        PropertyList({Property("chamber", kPropertyTypeInteger, 1, 4)}),
        [](const PropertyList& p) -> ReturnValue { Komora(p["chamber"].value<int>()); return true; });
    mcp.AddTool("self.light_line.clear_chamber",
        "Turn off the chamber light, e.g. when the user says they took the medicine.",
        PropertyList(), [](const PropertyList&) -> ReturnValue { Komora(0); return true; });
    mcp.AddTool("self.light_line.signal",
        "Show a short signal on the LED line under the screen: color RGB 0-255, effect solid, breathe, flow or "
        "flash, for 1-60 seconds. Use for confirmations (green), warnings (amber), errors (red). Not for the lamp.",
        PropertyList({Property("r", kPropertyTypeInteger, 0, 255), Property("g", kPropertyTypeInteger, 0, 255),
                      Property("b", kPropertyTypeInteger, 0, 255), Property("effect", kPropertyTypeString),
                      Property("seconds", kPropertyTypeInteger, 5, 1, 60)}),
        [](const PropertyList& p) -> ReturnValue {
            Sygnalizuj(p["r"].value<int>(), p["g"].value<int>(), p["b"].value<int>(),
                       EfektZNazwy(p["effect"].value<std::string>()), p["seconds"].value<int>());
            return true;
        });
}

}  // namespace

void Start(gpio_num_t gpio, int ile) {
    ile_ = std::clamp(ile, 1, MAKS);
    led_strip_config_t cfg = {};
    cfg.strip_gpio_num = gpio;
    cfg.max_leds = ile_;
    cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
    cfg.led_model = LED_MODEL_WS2812;
    led_strip_rmt_config_t rmt = {};
    rmt.resolution_hz = 10 * 1000 * 1000;
    if (led_strip_new_rmt_device(&cfg, &rmt, &pasek_) != ESP_OK) {
        ESP_LOGE(TAG, "GPIO%d: brak paska WS2812", gpio);
        pasek_ = nullptr;
        return;
    }
    led_strip_clear(pasek_);
    esp_timer_create_args_t a = {};
    a.callback = [](void*) { std::lock_guard<std::mutex> l(mutex_); krok_++; Rysuj(); };
    a.dispatch_method = ESP_TIMER_TASK;
    a.name = "pasek_led";
    esp_timer_create(&a, &zegar_);
    DodajNarzedzia();
    ESP_LOGI(TAG, "świecąca linia: GPIO%d x%d", gpio, ile_);
}

void StanUrzadzenia(int stan, bool glos) {
    if (!pasek_) return;
    std::lock_guard<std::mutex> l(mutex_);
    if (stan == stan_ && glos == glos_) return;
    stan_ = stan;
    glos_ = glos;
    Rysuj();
}

void Komora(int n) {
    if (!pasek_) return;
    std::lock_guard<std::mutex> l(mutex_);
    komora_ = (n >= 1 && n <= 4) ? n : 0;
    komora_od_ = esp_timer_get_time();
    ESP_LOGI(TAG, "komora: %d", komora_);
    if (zegar_) esp_timer_stop(zegar_);
    Rysuj();
}

bool Polecenie(const char* json) {
    cJSON* j = cJSON_Parse(json);
    if (!j) return false;
    bool moje = false;
    const cJSON* t = cJSON_GetObjectItem(j, "t");
    if (cJSON_IsString(t)) {
        if (!strcmp(t->valuestring, "komora")) {
            const cJSON* n = cJSON_GetObjectItem(j, "n");
            Komora(cJSON_IsNumber(n) ? n->valueint : 0);
            moje = true;
        } else if (!strcmp(t->valuestring, "pasek")) {
            auto liczba = [&](const char* k, int dom) { const cJSON* v = cJSON_GetObjectItem(j, k); return cJSON_IsNumber(v) ? v->valueint : dom; };
            const cJSON* e = cJSON_GetObjectItem(j, "efekt");
            Sygnalizuj(liczba("r", 0), liczba("g", 0), liczba("b", 0), EfektZNazwy(cJSON_IsString(e) ? e->valuestring : ""), liczba("s", 5));
            moje = true;
        }
    }
    cJSON_Delete(j);
    return moje;
}

}  // namespace tiki_pasek
