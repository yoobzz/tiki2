#include "tiki_most.h"

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>

#define TAG "TikiMost"

namespace tiki_most {
namespace {

constexpr int DLUGOSC = 600;          // linia logu z tekstem (ekran tnie i tak do ok. 600 B)
constexpr int KOLEJKA = 24;
constexpr uint32_t ODSWIEZ_MS = 60 * 1000;   // ponowne rozwiązanie tiki.local
constexpr uint32_t PONOW_MS = 10 * 1000;     // gdy się nie udało

QueueHandle_t kolejka_ = nullptr;
vprintf_like_t poprzedni_ = nullptr;
const char* host_ = nullptr;
int port_ = 0;

// Z gotowej linii logu bierze to, co po znaczniku, i ucina kolor ANSI oraz koniec linii.
void Utnij(char* s) {
    for (char* c = s; *c; c++) {
        if (*c == '\033' || *c == '\r' || *c == '\n') {
            *c = 0;
            break;
        }
    }
}

void Wstaw(char* linia) {
    if (!kolejka_ || xQueueSend(kolejka_, &linia, 0) != pdTRUE) {
        free(linia);
    }
}

// Hook logu: nie loguje i nie dotyka sieci, tylko formatuje i wkłada do kolejki.
int Hook(const char* fmt, va_list args) {
    const bool stan = strstr(fmt, "State: %s -> %s") != nullptr;
    const bool slyszy = !stan && strstr(fmt, ">> %s") != nullptr;
    const bool mowi = !stan && !slyszy && strstr(fmt, "<< %s") != nullptr;
    if (stan || slyszy || mowi) {
        va_list kopia;
        va_copy(kopia, args);
        char* wiersz = static_cast<char*>(malloc(DLUGOSC));
        char* wyjscie = static_cast<char*>(malloc(DLUGOSC + 48));
        if (wiersz && wyjscie) {
            vsnprintf(wiersz, DLUGOSC, fmt, kopia);
            const unsigned long t = esp_log_timestamp();
            bool gotowe = false;
            if (stan) {
                char* nowy = strstr(wiersz, "-> ");
                if (nowy) {
                    nowy += 3;
                    Utnij(nowy);
                    snprintf(wyjscie, DLUGOSC + 48, "xz I (%lu) Application: STATE: %s", t, nowy);
                    gotowe = true;
                }
            } else {
                char* tekst = strstr(wiersz, slyszy ? ">> " : "<< ");
                if (tekst) {
                    tekst += 3;
                    Utnij(tekst);
                    snprintf(wyjscie, DLUGOSC + 48, "xz I (%lu) Application: %s %s", t, slyszy ? ">>" : "<<", tekst);
                    gotowe = true;
                }
            }
            if (gotowe) {
                Wstaw(wyjscie);
                wyjscie = nullptr;
            }
        }
        free(wiersz);
        free(wyjscie);
        va_end(kopia);
    }
    return poprzedni_ ? poprzedni_(fmt, args) : vprintf(fmt, args);
}

bool MaAdres() {
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip = {};
    return netif && esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

// Adres ekranu w sieci (0 = nieznany). Zmienia go tylko zadanie Adres, czyta zadanie Wysylka,
// więc wysyłanie nigdy nie czeka na rozwiązywanie tiki.local (zapytanie mDNS potrafi trwać sekundy).
std::atomic<uint32_t> adres_{0};
TaskHandle_t adres_zadanie_ = nullptr;

uint32_t Rozwiaz() {
    addrinfo wskazowki = {};
    wskazowki.ai_family = AF_INET;
    wskazowki.ai_socktype = SOCK_DGRAM;
    addrinfo* wynik = nullptr;
    if (getaddrinfo(host_, nullptr, &wskazowki, &wynik) != 0 || !wynik) {
        return 0;
    }
    const uint32_t a = reinterpret_cast<sockaddr_in*>(wynik->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(wynik);
    return a;
}

void Adres(void*) {
    while (true) {
        uint32_t nowy = 0;
        if (MaAdres()) {
            nowy = Rozwiaz();
        }
        const uint32_t byl = adres_.exchange(nowy);
        if (nowy != byl) {
            if (nowy) {
                in_addr a = {};
                a.s_addr = nowy;
                ESP_LOGI(TAG, "ekran %s = %s", host_, inet_ntoa(a));
            } else if (byl) {
                ESP_LOGW(TAG, "nie znam adresu %s, wysyłam rozgłoszeniowo", host_);
            }
        }
        // znany: odśwież co minutę; nieznany: próbuj co 10 s; błąd wysyłki budzi wcześniej
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(nowy ? ODSWIEZ_MS : PONOW_MS));
    }
}

void Wysylka(void*) {
    int gniazdo = -1;
    char* linia = nullptr;
    while (true) {
        if (xQueueReceive(kolejka_, &linia, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (!MaAdres()) {
            free(linia);
            continue;
        }
        if (gniazdo < 0) {
            gniazdo = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            int tak = 1;
            setsockopt(gniazdo, SOL_SOCKET, SO_BROADCAST, &tak, sizeof(tak));
        }
        const uint32_t a = adres_.load();
        sockaddr_in dokad = {};
        dokad.sin_family = AF_INET;
        dokad.sin_port = htons(port_);
        dokad.sin_addr.s_addr = a ? a : htonl(INADDR_BROADCAST);
        const size_t n = strlen(linia);
        linia[n] = '\n';   // bufor ma zapas na znak końca linii
        if (gniazdo >= 0 &&
            sendto(gniazdo, linia, n + 1, 0, reinterpret_cast<sockaddr*>(&dokad), sizeof(dokad)) < 0 &&
            adres_zadanie_) {
            xTaskNotifyGive(adres_zadanie_);   // np. ekran zmienił adres: rozwiąż od nowa
        }
        free(linia);
    }
}

}  // namespace

void Start(const char* host, int port) {
    if (kolejka_) {
        return;
    }
    host_ = host;
    port_ = port;
    kolejka_ = xQueueCreate(KOLEJKA, sizeof(char*));
    xTaskCreate(Wysylka, "tiki_most", 3072, nullptr, 3, nullptr);
    xTaskCreate(Adres, "tiki_adres", 4096, nullptr, 2, &adres_zadanie_);
    poprzedni_ = esp_log_set_vprintf(Hook);
    ESP_LOGI(TAG, "stany i napisy idą na %s:%d", host, port);
}

void Wyslij(const char* tekst) {
    const size_t n = strlen(tekst);
    char* linia = static_cast<char*>(malloc(n + 2));
    if (!linia) {
        return;
    }
    memcpy(linia, tekst, n + 1);
    Wstaw(linia);
}

// ---- usta: poziom głośnika w rytmie sylab ----
// Kodek dostaje dźwięk paczkami po 60 ms. Każda paczka daje kilka poziomów (okna 20 ms), a każdy z nich
// wychodzi do ekranu dopiero wtedy, gdy ten kawałek dźwięku naprawdę gra (DMA I2S trzyma ok. 60 ms).
namespace {
struct Probka { int64_t kiedy; float v; };
constexpr int PROBEK = 48;
Probka probki_[PROBEK];
int glowa_ = 0, ogon_ = 0;
portMUX_TYPE probki_mux_ = portMUX_INITIALIZER_UNLOCKED;
esp_timer_handle_t usta_zegar_ = nullptr;
int64_t ostatnia_probka_ = 0;

void TaktUst(void*) {
    const int64_t teraz = esp_timer_get_time();
    bool jest = false;
    float v = 0;
    portENTER_CRITICAL(&probki_mux_);
    while (ogon_ != glowa_ && probki_[ogon_].kiedy <= teraz) {
        v = probki_[ogon_].v;
        jest = true;
        ogon_ = (ogon_ + 1) % PROBEK;
    }
    portEXIT_CRITICAL(&probki_mux_);
    static bool cisza = false;   // zera wysyłamy raz, nie 50 razy na sekundę
    if (!jest || (v < 0.005f && cisza)) {
        return;
    }
    cisza = v < 0.005f;
    char json[64];
    snprintf(json, sizeof(json), "{\"t\":\"poziom\",\"zrodlo\":\"glosnik\",\"v\":%.2f}", v);
    Wyslij(json);
}
}  // namespace

void PoziomyGlosnika(const float* v, int ile, int okno_ms, int opoznienie_ms) {
    if (!usta_zegar_) {
        esp_timer_create_args_t a = {};
        a.callback = TaktUst;
        a.dispatch_method = ESP_TIMER_TASK;
        a.name = "tiki_usta";
        if (esp_timer_create(&a, &usta_zegar_) != ESP_OK) {
            return;
        }
        esp_timer_start_periodic(usta_zegar_, 20 * 1000);
    }
    int64_t start = esp_timer_get_time() + opoznienie_ms * 1000LL;
    if (start < ostatnia_probka_) {
        start = ostatnia_probka_;   // kolejna paczka gra po poprzedniej, nie razem z nią
    }
    portENTER_CRITICAL(&probki_mux_);
    for (int i = 0; i < ile; i++) {
        const int nast = (glowa_ + 1) % PROBEK;
        if (nast == ogon_) {
            ogon_ = (ogon_ + 1) % PROBEK;   // pełno: gubimy najstarszą
        }
        probki_[glowa_] = {start + i * okno_ms * 1000LL, v[i]};
        glowa_ = nast;
    }
    portEXIT_CRITICAL(&probki_mux_);
    ostatnia_probka_ = start + ile * okno_ms * 1000LL;
}

// ---- polecenia z sieci (port 4211) ----
namespace {
void (*obsluga_)(const char*) = nullptr;

void Polecenia(void* arg) {
    const int port = reinterpret_cast<intptr_t>(arg);
    int gniazdo = -1;
    char bufor[512];
    while (true) {
        if (gniazdo < 0) {
            if (!MaAdres()) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            gniazdo = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            sockaddr_in tu = {};
            tu.sin_family = AF_INET;
            tu.sin_port = htons(port);
            tu.sin_addr.s_addr = htonl(INADDR_ANY);
            if (gniazdo < 0 || bind(gniazdo, reinterpret_cast<sockaddr*>(&tu), sizeof(tu)) < 0) {
                ESP_LOGW(TAG, "port poleceń %d niedostępny", port);
                if (gniazdo >= 0) close(gniazdo);
                gniazdo = -1;
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
            ESP_LOGI(TAG, "polecenia na UDP %d", port);
        }
        const int n = recv(gniazdo, bufor, sizeof(bufor) - 1, 0);
        if (n <= 0) {
            close(gniazdo);
            gniazdo = -1;
            continue;
        }
        bufor[n] = 0;
        char* zapas = nullptr;
        for (char* l = strtok_r(bufor, "\n", &zapas); l; l = strtok_r(nullptr, "\n", &zapas)) {
            if (obsluga_) obsluga_(l);
        }
    }
}

int (*glosnosc_)() = nullptr;

void Jestem(void*) {
    char linia[80];
    snprintf(linia, sizeof(linia), "xz I (%lu) TikiMost: jestem glosnosc=%d", (unsigned long)esp_log_timestamp(),
             glosnosc_ ? glosnosc_() : -1);
    Wyslij(linia);
}
}  // namespace

void SluchajPolecen(int port, void (*obsluga)(const char*)) {
    obsluga_ = obsluga;
    xTaskCreate(Polecenia, "tiki_polecenia", 6144, reinterpret_cast<void*>(static_cast<intptr_t>(port)), 3, nullptr);
}

void Jestem(int okres_ms, int (*glosnosc)()) {
    glosnosc_ = glosnosc;
    esp_timer_create_args_t a = {};
    a.callback = Jestem;
    a.dispatch_method = ESP_TIMER_TASK;
    a.name = "tiki_jestem";
    esp_timer_handle_t z = nullptr;
    if (esp_timer_create(&a, &z) == ESP_OK) {
        esp_timer_start_periodic(z, okres_ms * 1000LL);
    }
}

namespace {
std::atomic<int64_t> ostatni_dzwiek_{0};
}  // namespace

int64_t OstatniDzwiekUs() { return ostatni_dzwiek_.load(); }
void NotujDzwiek() { ostatni_dzwiek_.store(esp_timer_get_time()); }

}  // namespace tiki_most
