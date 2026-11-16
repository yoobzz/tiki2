// config_lcd.h – stałe kolorowego ekranu (ESP32-S3 + ST7789 2,0" 240×320) w jednym miejscu.
// Piny z konfiguracji Xiaozhi "bread-compact-wifi-s3cam" (na niej opiera się hardware/schemat.html).
// DO POTWIERDZENIA na kupionym module: piny, odwrócenie kolorów, przesunięcie obrazu, tryb SPI.
// Typowe objawy: negatyw = zmień ODWROC_KOLORY; zamienione czerwony i niebieski = KOLEJNOSC_BGR;
// obraz przesunięty o kilka pikseli = PRZESUNIECIE_X/Y; śmieci kolorowe = ZAMIEN_BAJTY.
#pragma once
#include <sdkconfig.h>
#include <stdint.h>

namespace lcd {

#if CONFIG_IDF_TARGET_ESP32C3
// ---- płytka 2,4" ESP32-C3FH4 z ekranem T240B7-C10-25 (ST7789 240x320 IPS) i dotykiem CST836U/816 (0x15) ----
// Piny: https://gist.github.com/rena2019/bd8c6d5ca7b3fbb5dd576376494b9d65
// dotyk: SDA 4, SCL 5, INT 3, RST 2; dioda LED na GPIO1 (aktywna niskim); MÓW = BOOT (GPIO9)
constexpr int PIN_MOSI = 7;
constexpr int PIN_SCLK = 6;
constexpr int PIN_CS = -1;             // ekran nie ma linii CS
constexpr int PIN_DC = 10;
constexpr int PIN_RST = 8;
constexpr int PIN_PODSWIETLENIE = 0;
constexpr int PIN_MOW = 9;
constexpr bool GC9A01 = false;         // wersja okrągła ESP32-2424S012: true, H = 240 i piny z jej opisu
constexpr int W = 240;
constexpr int H = 320;
constexpr uint32_t SPI_HZ = 40 * 1000 * 1000;
constexpr int SPI_TRYB = 3;            // bez CS ST7789 wymaga trybu 3
constexpr bool ODWROC_KOLORY = true;   // IPS
constexpr bool KOLEJNOSC_BGR = false;
constexpr int DOTYK_SDA = 4, DOTYK_SCL = 5, DOTYK_RST = 2;  // CST816/836 pod 0x15
constexpr bool AUTO_DEMO = false;      // pętla min tylko na życzenie (komenda D); miny mają pokazywać emocje
constexpr int SKALA = 1;               // 2 = rysuje 120x160 i powiększa ×2 (szybciej, ale rozpikselowane)
constexpr int XIAOZHI_RX = 20;         // RX0 na złączu: log płytki z Xiaozhi (jej TX, GPIO43) -> stany rozmowy
constexpr uint32_t XIAOZHI_BAUD = 115200;
constexpr bool WIFI_MOST = true;
constexpr int PTT_PIESEK = 21;         // TX0 na złączu -> przycisk BOOT pieska (otwarty dren, wciśnięcie = stan niski)
constexpr uint32_t PTT_IMPULS_MS = 150;       // stany rozmowy przez Wi-Fi (UDP 4210, nazwa tiki.local); dane sieci w sekrety.h
#else
// ---- ESP32-S3 UNO R3 N16R8 + moduł 2,4" ST7789 z pokrętłem, na złączu UNO (6.11) ----
// Plan docelowy dla ESP32-S3-CAM: hardware/schemat.html, sekcja 04 (MOSI 20, SCLK 19, CS 45, DC 47, podświetlenie 46).
constexpr int PIN_MOSI = 11;
constexpr int PIN_SCLK = 12;
constexpr int PIN_CS = 10;
constexpr int PIN_DC = 18;
constexpr int PIN_RST = 17;
constexpr int PIN_PODSWIETLENIE = 13;  // MISO złącza UNO, ekran go nie używa
constexpr int PIN_MOW = 0;             // MÓW = przycisk BOOT
constexpr bool GC9A01 = false;
constexpr int W = 240;
constexpr int H = 320;
constexpr uint32_t SPI_HZ = 10 * 1000 * 1000;  // 10 MHz na przewodach; w urządzeniu 40 MHz
constexpr int SPI_TRYB = 3;
constexpr bool ODWROC_KOLORY = false;  // moduł 2,4" (TN): bez odwracania; IPS zwykle true
constexpr bool KOLEJNOSC_BGR = false;
constexpr int DOTYK_SDA = -1, DOTYK_SCL = -1, DOTYK_RST = -1;  // moduł 2,4" z pokrętłem nie ma dotyku
constexpr bool AUTO_DEMO = false;
constexpr int SKALA = 1;
constexpr int XIAOZHI_RX = -1;
constexpr uint32_t XIAOZHI_BAUD = 115200;
constexpr bool WIFI_MOST = false;
constexpr int PTT_PIESEK = -1;
constexpr uint32_t PTT_IMPULS_MS = 150;
#endif
constexpr uint16_t MOST_PORT = 4210;

// ---- panel ----
constexpr bool LUSTRO_X = false;
constexpr bool LUSTRO_Y = false;
constexpr int PRZESUNIECIE_X = 0;
constexpr int PRZESUNIECIE_Y = 0;
constexpr bool ZAMIEN_BAJTY = true;    // RGB565 starszym bajtem najpierw (SPI wysyła bajty po kolei)

// ---- rysowanie ----
constexpr uint32_t TEST_KOLOROW_MS = 300;  // test przy starcie: czerwony, zielony, niebieski, czarny
constexpr int PASEK = 40;              // wierszy w jednym buforze DMA (2 bufory po 240×40×2 = 19,2 kB w wewnętrznym RAM)
constexpr bool PELNA_KLATKA = false;   // true = zawsze cały ekran (porównanie z odświeżaniem fragmentu)
constexpr uint32_t KLATKA_MS = 33;     // ok. 30 kl/s
constexpr uint8_t PODSWIETLENIE = 200; // 0..255 (PWM)
constexpr uint32_t PODSWIETLENIE_HZ = 20000;
constexpr uint8_t PODSWIETLENIE_BITY = 8;

// ---- port szeregowy i pomiar ----
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t SERIAL_BUFOR_RX = 4096;
constexpr uint32_t POMIAR_CO_MS = 5000;  // co tyle linia {"t":"pomiar",...}
constexpr uint32_t PTT_DRGANIA_MS = 30;
constexpr uint32_t PODWOJNY_MS = 400;     // dwa stuknięcia w tym czasie = „podwojny” (radość)
constexpr uint32_t DOTYK_CO_MS = 30;
#if CONFIG_IDF_TARGET_ESP32C3
constexpr uint32_t STOS_PETLI = 72 * 1024;  // C3 (RISC-V, double programowo): 40 kB przepełniało się o ok. 18 kB
#else
constexpr uint32_t STOS_PETLI = 40 * 1024;  // stan maszyny przez wartość + wiersz RGB w rysowaniu
#endif

}  // namespace lcd
