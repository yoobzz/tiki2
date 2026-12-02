#include "tiki_lampa.h"

#include "application.h"
#include "mcp_server.h"
#include "settings.h"
#include "tiki_pasek.h"
#include "tiki_robot.h"

#include <esp_log.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#define TAG "TikiLampa"

namespace {

led_strip_handle_t NowyPasek(gpio_num_t gpio, int ile) {
    led_strip_config_t cfg = {};
    cfg.strip_gpio_num = gpio;
    cfg.max_leds = ile;
    cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
    cfg.led_model = LED_MODEL_WS2812;
    led_strip_rmt_config_t rmt = {};
    rmt.resolution_hz = 10 * 1000 * 1000;
    led_strip_handle_t pasek = nullptr;
    esp_err_t e = led_strip_new_rmt_device(&cfg, &rmt, &pasek);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "GPIO%d: brak paska WS2812 (%s)", gpio, esp_err_to_name(e));
        return nullptr;
    }
    led_strip_clear(pasek);
    return pasek;
}

esp_timer_handle_t NowyZegar(void (*f)(void*), void* arg, const char* nazwa) {
    esp_timer_create_args_t a = {};
    a.callback = f;
    a.arg = arg;
    a.dispatch_method = ESP_TIMER_TASK;
    a.name = nazwa;
    esp_timer_handle_t z = nullptr;
    ESP_ERROR_CHECK(esp_timer_create(&a, &z));
    return z;
}

// h 0..359 -> pełne nasycenie
void Barwa(int h, uint8_t& r, uint8_t& g, uint8_t& b) {
    h %= 360;
    const int x = (h % 60) * 255 / 60;
    switch (h / 60) {
        case 0: r = 255; g = x; b = 0; break;
        case 1: r = 255 - x; g = 255; b = 0; break;
        case 2: r = 0; g = 255; b = x; break;
        case 3: r = 0; g = 255 - x; b = 255; break;
        case 4: r = x; g = 0; b = 255; break;
        default: r = 255; g = 0; b = 255 - x; break;
    }
}

}  // namespace

// ---------------- dioda stanu ----------------

// jasności jak w SingleLed z Xiaozhi, trochę mocniej, bo dioda jest pod obudową
#define STAN_JASNO 24
#define STAN_CICHO 6

DiodaStanu::DiodaStanu(gpio_num_t gpio) {
    pasek_ = NowyPasek(gpio, 1);
    zegar_ = NowyZegar([](void* a) { static_cast<DiodaStanu*>(a)->Takt(); }, this, "dioda_stanu");
}

void DiodaStanu::Ustaw(uint8_t r, uint8_t g, uint8_t b) {
    if (!pasek_) return;
    std::lock_guard<std::mutex> l(mutex_);
    esp_timer_stop(zegar_);
    r_ = r; g_ = g; b_ = b;
    led_strip_set_pixel(pasek_, 0, r, g, b);
    led_strip_refresh(pasek_);
    zapalona_ = true;
}

void DiodaStanu::Mrugaj(uint8_t r, uint8_t g, uint8_t b, int okres_ms) {
    if (!pasek_) return;
    std::lock_guard<std::mutex> l(mutex_);
    esp_timer_stop(zegar_);
    r_ = r; g_ = g; b_ = b;
    esp_timer_start_periodic(zegar_, okres_ms * 1000);
}

void DiodaStanu::Zgas() {
    if (!pasek_) return;
    std::lock_guard<std::mutex> l(mutex_);
    esp_timer_stop(zegar_);
    led_strip_clear(pasek_);
    zapalona_ = false;
}

void DiodaStanu::Takt() {
    std::lock_guard<std::mutex> l(mutex_);
    zapalona_ = !zapalona_;
    if (zapalona_) {
        led_strip_set_pixel(pasek_, 0, r_, g_, b_);
        led_strip_refresh(pasek_);
    } else {
        led_strip_clear(pasek_);
    }
}

void DiodaStanu::OnStateChanged() {
    auto& app = Application::GetInstance();
    tiki_pasek::StanUrzadzenia(app.GetDeviceState(), app.IsVoiceDetected());   // świecąca linia (gdy jest)
    tiki_robot::StanUrzadzenia(app.GetDeviceState());                          // światła robota (gdy jest)
    switch (app.GetDeviceState()) {
        case kDeviceStateStarting:
            Mrugaj(0, STAN_CICHO, 0, 100);
            break;
        case kDeviceStateWifiConfiguring:
            Mrugaj(0, STAN_JASNO, 0, 500);
            break;
        case kDeviceStateConnecting:
            Ustaw(0, STAN_CICHO, 0);
            break;
        case kDeviceStateListening:
        case kDeviceStateAudioTesting:
            if (app.IsVoiceDetected()) {
                Ustaw(STAN_JASNO, 0, 0);
            } else {
                Ustaw(STAN_CICHO, 0, 0);
            }
            break;
        case kDeviceStateSpeaking:
        case kDeviceStateNotifying:
            Ustaw(0, 0, STAN_JASNO);
            break;
        case kDeviceStateUpgrading:
            Mrugaj(0, STAN_JASNO, 0, 100);
            break;
        case kDeviceStateActivating:
            Mrugaj(0, STAN_JASNO, 0, 500);
            break;
        case kDeviceStateIdle:
        default:
            Zgas();
            break;
    }
}

// ---------------- lampka ----------------

#define LAMPA_TAKT_MS 30

Lampka::Lampka(gpio_num_t gpio, int ile) : ile_(ile) {
    pasek_ = NowyPasek(gpio, ile);
    if (!pasek_) return;
    zegar_ = NowyZegar([](void* a) {
        auto* l = static_cast<Lampka*>(a);
        std::lock_guard<std::mutex> g(l->mutex_);
        l->krok_++;
        l->Odswiez();
    }, this, "lampka");

    // ostatni kolor, jasność i efekt zostają po restarcie; lampka startuje zgaszona
    Settings s("lampka");
    r_ = std::clamp<int>(s.GetInt("r", r_), 0, 255);
    g_ = std::clamp<int>(s.GetInt("g", g_), 0, 255);
    b_ = std::clamp<int>(s.GetInt("b", b_), 0, 255);
    jasnosc_ = std::clamp<int>(s.GetInt("jasnosc", jasnosc_), 1, 100);
    szybkosc_ = std::clamp<int>(s.GetInt("szybkosc", szybkosc_), 1, 10);
    const int e = s.GetInt("efekt", 0);
    efekt_ = (e >= 0 && e <= 4) ? static_cast<Efekt>(e) : Efekt::stale;

    DodajNarzedzia();
    ESP_LOGI(TAG, "lampka GPIO%d x%d gotowa", gpio, ile);
}

void Lampka::Zapisz() {
    Settings s("lampka", true);
    s.SetInt("r", r_);
    s.SetInt("g", g_);
    s.SetInt("b", b_);
    s.SetInt("jasnosc", jasnosc_);
    s.SetInt("szybkosc", szybkosc_);
    s.SetInt("efekt", static_cast<int>(efekt_));
}

void Lampka::Odswiez() {
    if (!pasek_) return;
    if (!wlaczona_) {
        led_strip_clear(pasek_);
        return;
    }
    const float jas = jasnosc_ / 100.0f;
    const float t = krok_ * LAMPA_TAKT_MS / 1000.0f;   // sekundy
    const float tempo = 0.25f + szybkosc_ * 0.25f;      // 0,5..2,75 cyklu na sekundę
    for (int i = 0; i < ile_; i++) {
        float k = 1.0f;
        uint8_t r = r_, g = g_, b = b_;
        switch (efekt_) {
            case Efekt::stale:
                break;
            case Efekt::oddech: {
                const float s = 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(M_PI) * t * tempo * 0.5f);
                k = 0.05f + 0.95f * s;
                break;
            }
            case Efekt::tecza:
                Barwa(static_cast<int>(t * tempo * 120.0f) + i * 360 / std::max(ile_, 1), r, g, b);
                break;
            case Efekt::fala: {
                const float poz = std::fmod(t * tempo * ile_, static_cast<float>(ile_));
                float d = std::fabs(i - poz);
                d = std::min(d, ile_ - d);
                k = std::max(0.05f, 1.0f - d * 0.6f);
                break;
            }
            case Efekt::blysk:
                k = std::fmod(t * tempo, 1.0f) < 0.5f ? 1.0f : 0.0f;
                break;
        }
        led_strip_set_pixel(pasek_, i, static_cast<uint8_t>(r * jas * k), static_cast<uint8_t>(g * jas * k),
                            static_cast<uint8_t>(b * jas * k));
    }
    led_strip_refresh(pasek_);
}

void Lampka::UruchomEfekt() {
    if (!zegar_) return;
    esp_timer_stop(zegar_);
    if (wlaczona_ && efekt_ != Efekt::stale) {
        esp_timer_start_periodic(zegar_, LAMPA_TAKT_MS * 1000);
    }
}

Lampka::Efekt Lampka::EfektZNazwy(const std::string& n, bool& ok) {
    ok = true;
    if (n == "solid") return Efekt::stale;
    if (n == "breathe") return Efekt::oddech;
    if (n == "rainbow") return Efekt::tecza;
    if (n == "flow") return Efekt::fala;
    if (n == "flash") return Efekt::blysk;
    ok = false;
    return Efekt::stale;
}

const char* Lampka::NazwaEfektu(Efekt e) {
    switch (e) {
        case Efekt::oddech: return "breathe";
        case Efekt::tecza: return "rainbow";
        case Efekt::fala: return "flow";
        case Efekt::blysk: return "flash";
        default: return "solid";
    }
}

std::string Lampka::Stan() {
    char buf[160];
    snprintf(buf, sizeof(buf),
             "{\"power\":%s,\"r\":%d,\"g\":%d,\"b\":%d,\"brightness\":%d,\"effect\":\"%s\",\"speed\":%d}",
             wlaczona_ ? "true" : "false", r_, g_, b_, jasnosc_, NazwaEfektu(efekt_), szybkosc_);
    return buf;
}

void Lampka::DodajNarzedzia() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool("self.lamp.get_state",
        "Get the state of the lamp (the RGB light on the device): power, color r/g/b, brightness 1-100, effect, speed.",
        PropertyList(), [this](const PropertyList&) -> ReturnValue {
            std::lock_guard<std::mutex> l(mutex_);
            return Stan();
        });

    mcp.AddTool("self.lamp.turn_on",
        "Turn the lamp on with its last color, brightness and effect.",
        PropertyList(), [this](const PropertyList&) -> ReturnValue {
            std::lock_guard<std::mutex> l(mutex_);
            wlaczona_ = true;
            Odswiez();
            UruchomEfekt();
            return true;
        });

    mcp.AddTool("self.lamp.turn_off", "Turn the lamp off.",
        PropertyList(), [this](const PropertyList&) -> ReturnValue {
            std::lock_guard<std::mutex> l(mutex_);
            wlaczona_ = false;
            UruchomEfekt();
            Odswiez();
            return true;
        });

    mcp.AddTool("self.lamp.set_color",
        "Set the lamp color as RGB 0-255 and turn the lamp on. Examples: red 255,0,0; purple 160,0,255; "
        "pink 255,40,120; warm white 255,140,60; cold white 255,255,255. Switches the effect to solid "
        "unless the current effect is breathe, flow or flash.",
        PropertyList({Property("r", kPropertyTypeInteger, 0, 255),
                      Property("g", kPropertyTypeInteger, 0, 255),
                      Property("b", kPropertyTypeInteger, 0, 255)}),
        [this](const PropertyList& p) -> ReturnValue {
            std::lock_guard<std::mutex> l(mutex_);
            r_ = p["r"].value<int>();
            g_ = p["g"].value<int>();
            b_ = p["b"].value<int>();
            if (efekt_ == Efekt::tecza) efekt_ = Efekt::stale;   // tęcza ignoruje kolor
            wlaczona_ = true;
            Odswiez();
            UruchomEfekt();
            Zapisz();
            return true;
        });

    mcp.AddTool("self.lamp.set_brightness",
        "Set the lamp brightness 1-100 (percent) and turn the lamp on. 'Dimmer' means lower by about 20, "
        "'brighter' higher by about 20.",
        PropertyList({Property("brightness", kPropertyTypeInteger, 1, 100)}),
        [this](const PropertyList& p) -> ReturnValue {
            std::lock_guard<std::mutex> l(mutex_);
            jasnosc_ = p["brightness"].value<int>();
            wlaczona_ = true;
            Odswiez();
            UruchomEfekt();
            Zapisz();
            return true;
        });

    mcp.AddTool("self.lamp.set_effect",
        "Set the lamp light effect and turn the lamp on. effect: solid (steady light), breathe (slow pulsing), "
        "rainbow (changing colors), flow (light running around), flash (blinking). speed: 1 slow .. 10 fast.",
        PropertyList({Property("effect", kPropertyTypeString),
                      Property("speed", kPropertyTypeInteger, 5, 1, 10)}),
        [this](const PropertyList& p) -> ReturnValue {
            bool ok = false;
            const Efekt e = EfektZNazwy(p["effect"].value<std::string>(), ok);
            if (!ok) {
                return std::string("{\"error\":\"effect must be solid, breathe, rainbow, flow or flash\"}");
            }
            std::lock_guard<std::mutex> l(mutex_);
            efekt_ = e;
            szybkosc_ = p["speed"].value<int>();
            krok_ = 0;
            wlaczona_ = true;
            Odswiez();
            UruchomEfekt();
            Zapisz();
            return true;
        });
}
