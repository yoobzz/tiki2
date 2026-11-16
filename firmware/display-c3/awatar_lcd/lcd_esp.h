// lcd_esp.h – ST7789 przez esp_lcd (SPI + DMA) i wysyłanie klatki pasami z dwoma buforami:
// gdy jeden pas leci po SPI, drugi jest rysowany. Tylko na płytce (ESP-IDF w rdzeniu Arduino 3.x).
#pragma once
#include <stdint.h>

#include "ekran_rgb.h"

namespace lcd {

struct CzasyKlatki {
  uint32_t rysowanieUs;  // liczenie pikseli we wszystkich pasach
  uint32_t wysylkaUs;    // czekanie na DMA (wysyłka, której nie przykryło rysowanie)
  uint32_t piksele;      // ile pikseli poszło na ekran
};

// Inicjuje magistralę, panel i podświetlenie; false = błąd (opis w bladLcd()).
bool start();
const char* bladLcd();

// Rysuje prostokąt r klatki ekranu e pasami i wysyła; wraca, gdy cała wysyłka się skończy.
CzasyKlatki wyslij(const ekran_rgb::Ekran& e, const ekran_rgb::Prostokat& r);

}  // namespace lcd
