// Tiki: piesek ZZPET (ESP32-S3) jako głos i słuch Tiki. Bez serw (bez ruchów psa) i bez ekranu.
// - przycisk MÓW na dowolnym złączu serwa: przytrzymaj = słucha, puść = koniec (do GND);
// - BOOT działa tak samo (do testów bez lutowania); dotyk: stuknięcie = zacznij / skończ rozmowę;
// - dioda stanu (GPIO48): czerwona słucha, niebieska mówi; lampka (GPIO8) sterowana głosem, patrz tiki_lampa.cc;
// - świecąca linia (pasek LED w złączu serwa 4, GPIO17): stan rozmowy i komora z lekiem, patrz tiki_pasek.cc;
// - stany i napisy idą przez Wi-Fi do ekranu Tiki (tiki.local:4210), patrz tiki_most.cc;
// - plan dnia głosem (leki, zadania, przypomnienia z ekranu), patrz tiki_plan.cc;
// - muzyka ze Spotify przez Maca (UDP 4212, Opus), patrz tiki_muzyka.cc.

#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/display.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "tiki_lampa.h"
#include "tiki_serwa.h"
#include "tiki_most.h"
#include "tiki_pasek.h"
#include "tiki_plan.h"
#include "tiki_robot.h"
#include "tiki_muzyka.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include <driver/gpio.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "TikiZzpet"

namespace {

// Kodek fabryczny (I2S simplex) z pomiarem głośności tego, co idzie do głośnika.
class TikiCodec : public NoAudioCodecSimplex {
public:
    using NoAudioCodecSimplex::NoAudioCodecSimplex;

private:
    // Usta Tiki: głośność w oknach 20 ms, względem ostatniego szczytu (mowa ma ok. 20 dB rozpiętości),
    // więc usta domykają się między sylabami, zamiast stać otwarte przy każdym głośnym zdaniu.
    // Wynik 0..0,55, bo ekran otwiera usta do końca już przy ok. 0,45.
    void PoziomyUst(const int16_t* data, int samples) {
        constexpr int OKNO = AUDIO_OUTPUT_SAMPLE_RATE / 50;   // 20 ms
        constexpr int MAKS_OKIEN = 8;
        float v[MAKS_OKIEN];
        int ile = 0;
        for (int start = 0; start + OKNO / 2 <= samples && ile < MAKS_OKIEN; start += OKNO) {
            const int n = std::min(OKNO, samples - start);
            double suma = 0;
            for (int i = start; i < start + n; i++) {
                suma += static_cast<double>(data[i]) * data[i];
            }
            const double db = 20.0 * std::log10(std::sqrt(suma / n) / 32768.0 + 1e-9);
            szczyt_db_ = std::max(db, std::max(szczyt_db_ - 0.12, -40.0));   // opada 6 dB/s
            double u = (db - (szczyt_db_ - 20.0)) / 20.0;
            u = db < -50.0 ? 0 : std::clamp(u, 0.0, 1.0);
            v[ile++] = static_cast<float>(0.55 * std::pow(u, 1.3));
        }
        // 40 ms: część bufora DMA (60 ms) minus droga pakietu Wi-Fi
        tiki_most::PoziomyGlosnika(v, ile, 20, 40);
    }
    double szczyt_db_ = -40.0;

protected:
    int Write(const int16_t* data, int samples) override {
        // słyszalne próbki: znacznik dla filtra echa słowa budzącego. Przy muzyce ze Spotify nie: inaczej
        // „tiki” nie zadziałałoby przez całą piosenkę (ryzyko: słowo budzące z tekstu piosenki).
        for (int i = 0; i < samples && !tiki_muzyka::Gra(); i += 8) {
            if (data[i] > 600 || data[i] < -600) {
                tiki_most::NotujDzwiek();
                break;
            }
        }
#if TIKI_POZIOM
        PoziomyUst(data, samples);
#endif
        return NoAudioCodecSimplex::Write(data, samples);
    }
};

}  // namespace

class TikiZzpetBoard : public WifiBoard {
private:
    Button boot_button_;
    Button touch_button_;
    std::vector<std::unique_ptr<Button>> mow_;

    static void Slucha() {
        ESP_LOGI(TAG, "MÓW wciśnięty");
        Application::GetInstance().StartListening();
    }

    static void Puszcza() {
        ESP_LOGI(TAG, "MÓW puszczony");
        Application::GetInstance().StopListening();
    }

    void InitializeButtons() {
        // BOOT: przy starcie klik = konfiguracja Wi-Fi; potem przytrzymanie = mówienie
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
            }
        });
        boot_button_.OnPressDown([]() {
            if (Application::GetInstance().GetDeviceState() != kDeviceStateStarting) {
                Slucha();
            }
        });
        boot_button_.OnPressUp([]() {
            if (Application::GetInstance().GetDeviceState() != kDeviceStateStarting) {
                Puszcza();
            }
        });

        touch_button_.OnClick([]() {
            Application::GetInstance().ToggleChatState();
        });

#if !TIKI_SERWA
        // Złącza serw: przycisk do GND. Pin, który przy starcie jest nisko (np. wpięte serwo
        // ściąga linię), pomijamy, żeby nie udawał wciśniętego przycisku.
        const gpio_num_t piny[] = SERVO_PINS;
        for (gpio_num_t pin : piny) {
            gpio_config_t io = {};
            io.pin_bit_mask = 1ULL << pin;
            io.mode = GPIO_MODE_INPUT;
            io.pull_up_en = GPIO_PULLUP_ENABLE;
            gpio_config(&io);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
        for (gpio_num_t pin : piny) {
            if (gpio_get_level(pin) == 0) {
                ESP_LOGW(TAG, "GPIO%d nisko przy starcie (serwo?), nie będzie przyciskiem MÓW", pin);
                continue;
            }
            auto przycisk = std::make_unique<Button>(pin, false);
            przycisk->OnPressDown([pin]() {
                ESP_LOGI(TAG, "GPIO%d: poziom %d", pin, gpio_get_level(pin));
                Slucha();
            });
            przycisk->OnPressUp([pin]() {
                ESP_LOGI(TAG, "GPIO%d: poziom %d", pin, gpio_get_level(pin));
                Puszcza();
            });
            ESP_LOGI(TAG, "przycisk MÓW na GPIO%d", pin);
            mow_.push_back(std::move(przycisk));
        }
#endif
    }

    static int Glosnosc() {
        return Board::GetInstance().GetAudioCodec()->output_volume();
    }

    // polecenia z sieci (UDP 4211): głośność z pokrętła ekranu Tiki, serwa
    static void Polecenie(const char* linia) {
        int v = -1;
        if (strstr(linia, "\"glosnosc\"") && sscanf(strstr(linia, "\"v\":") ? strstr(linia, "\"v\":") : "", "\"v\":%d", &v) == 1) {
            v = v < 0 ? 0 : (v > 100 ? 100 : v);
            Board::GetInstance().GetAudioCodec()->SetOutputVolume(v);
            ESP_LOGI(TAG, "głośność z ekranu: %d", v);
            return;
        }
        if (!tiki_plan::Polecenie(linia) && !tiki_serwa::Polecenie(linia) && !tiki_pasek::Polecenie(linia) &&
            !tiki_robot::Polecenie(linia)) {
            ESP_LOGW(TAG, "nieznane polecenie: %.60s", linia);
        }
    }

public:
    TikiZzpetBoard() : boot_button_(BOOT_BUTTON_GPIO), touch_button_(TOUCH_GPIO, true) {
        tiki_most::Start(TIKI_HOST, TIKI_PORT);
        InitializeButtons();
        static Lampka lampka(LED_STRIP_GPIO, LED_STRIP_COUNT);
#if TIKI_SERWA
        // serwa na wszystkich złączach poza tym, w którym siedzi pasek LED, i poza przewodem do robota
        const gpio_num_t wszystkie[] = SERVO_PINS;
        gpio_num_t serwa[sizeof(wszystkie) / sizeof(wszystkie[0])];
        int ile_serw = 0;
        for (gpio_num_t p : wszystkie) {
            if (TIKI_PASEK && p == PASEK_GPIO) continue;
            if (TIKI_ROBOT && p == ROBOT_TX_GPIO) continue;
            serwa[ile_serw++] = p;
        }
        tiki_serwa::Start(serwa, ile_serw);
        tiki_serwa::DodajNarzedzia();
#endif
#if TIKI_PASEK
        tiki_pasek::Start(PASEK_GPIO, PASEK_ILE);
#endif
#if TIKI_ROBOT
        tiki_robot::Start(ROBOT_TX_GPIO, ROBOT_BAUD);
        tiki_robot::DodajNarzedzia();
#endif
        tiki_plan::DodajNarzedzia();
        tiki_muzyka::DodajNarzedzia();
        tiki_muzyka::Start(TIKI_MUZYKA_PORT);
        tiki_most::SluchajPolecen(TIKI_POLECENIA_PORT, Polecenie);
        tiki_most::Jestem(2000, Glosnosc);
    }

    Led* GetLed() override {
        static DiodaStanu led(STATUS_LED_GPIO);
        return &led;
    }

    AudioCodec* GetAudioCodec() override {
        static TikiCodec audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    // Piesek nie ma ekranu: „ekran” Tiki wysyła emocję z serwera (llm emotion) przez Wi-Fi do prawdziwego ekranu.
    class TikiDisplay : public NoDisplay {
    public:
        bool SetEmotion(const char* emotion) override {
            if (!emotion || !*emotion) {
                return false;
            }
            char linia[96];
            snprintf(linia, sizeof(linia), "xz I (%lu) Application: emotion: %s", (unsigned long)esp_log_timestamp(), emotion);
            tiki_most::Wyslij(linia);
            tiki_robot::Emocja(emotion);   // robot reaguje kolorem i ruchem (gdy jest)
            return true;
        }
    };

    Display* GetDisplay() override {
        static TikiDisplay display;
        return &display;
    }
};

DECLARE_BOARD(TikiZzpetBoard);
