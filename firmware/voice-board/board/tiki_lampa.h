// Diody pieska jak w fabrycznym firmware ZZPET:
// - DiodaStanu: pojedyncza WS2812 na GPIO48 (strona z modułem, nad mikrofonem), pokazuje stan rozmowy:
//   czerwona = słucha, niebieska = mówi, zielona = start / łączenie, zgaszona w spoczynku;
// - Lampka: łańcuch WS2812 na GPIO8, sterowany głosem przez narzędzia MCP self.lamp.*
//   (kolor, jasność, efekty). Stan rozmowy jej nie dotyka.
#pragma once

#include "led/led.h"

#include <driver/gpio.h>
#include <esp_timer.h>
#include <led_strip.h>

#include <mutex>
#include <string>

class DiodaStanu : public Led {
public:
    explicit DiodaStanu(gpio_num_t gpio);
    void OnStateChanged() override;

private:
    void Ustaw(uint8_t r, uint8_t g, uint8_t b);   // świeci stale
    void Mrugaj(uint8_t r, uint8_t g, uint8_t b, int okres_ms);
    void Zgas();
    void Takt();

    std::mutex mutex_;
    led_strip_handle_t pasek_ = nullptr;
    esp_timer_handle_t zegar_ = nullptr;
    uint8_t r_ = 0, g_ = 0, b_ = 0;
    bool zapalona_ = false;
};

class Lampka {
public:
    enum class Efekt { stale, oddech, tecza, fala, blysk };

    Lampka(gpio_num_t gpio, int ile);

private:
    void DodajNarzedzia();
    void Odswiez();          // przelicza i wysyła kolory (pod mutexem)
    void UruchomEfekt();     // włącza albo wyłącza zegar efektu
    void Zapisz();
    std::string Stan();
    static Efekt EfektZNazwy(const std::string& n, bool& ok);
    static const char* NazwaEfektu(Efekt e);

    std::mutex mutex_;
    led_strip_handle_t pasek_ = nullptr;
    esp_timer_handle_t zegar_ = nullptr;
    int ile_;
    bool wlaczona_ = false;
    uint8_t r_ = 255, g_ = 140, b_ = 60;   // ciepła biel na start
    int jasnosc_ = 40;                     // 1..100
    Efekt efekt_ = Efekt::stale;
    int szybkosc_ = 5;                     // 1..10
    uint32_t krok_ = 0;
};
