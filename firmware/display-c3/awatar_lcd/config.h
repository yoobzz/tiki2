// config.h – wszystkie stałe sprzętu, czasu i układu ekranu w jednym miejscu.
// Czysty nagłówek (bez Arduino), dołączany też przez test na hoście.
#pragma once
#include <stdint.h>

// ---- przełączniki kompilacji ----
#ifndef STEROWNIK_SH1106
#define STEROWNIK_SH1106 1  // 1 = SH1106 (typowy OLED 1,3"), 0 = SSD1306
#endif
#ifndef MIKROFON
#define MIKROFON 1  // mikrofon PDM z płytki XIAO ESP32S3 Sense
#endif

// czcionki U8g2 z zestawem rozszerzonym (_te = znaki 32..701, są polskie ogonki)
#define CZCIONKA_MALA u8g2_font_tiny5_te
#define CZCIONKA_KARTY u8g2_font_helvR08_te
#define CZCIONKA_TYTULU u8g2_font_helvB08_te

namespace konfig {

// ---- piny (numery GPIO) ----
constexpr uint8_t PIN_SDA = 8;       // D9
constexpr uint8_t PIN_SCL = 9;       // D10
constexpr uint8_t PIN_PTT = 2;       // D1, przycisk do GND (INPUT_PULLUP)
constexpr uint8_t PIN_MIK_CLK = 42;  // PDM CLK na płytce Sense
constexpr uint8_t PIN_MIK_DANE = 41; // PDM DATA na płytce Sense

// ---- magistrale ----
constexpr uint32_t I2C_HZ = 400000;
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t SERIAL_BUFOR_RX = 4096;
constexpr uint32_t SERIAL_LIMIT_TX_MS = 0;  // bez czekania, gdy nikt nie słucha portu
constexpr int LINIA_MAKS = 4096;             // jak protokol.js: dłuższa wiadomość jest odrzucana

// ---- czas ----
constexpr uint32_t KLATKA_MS = 33;           // ok. 30 klatek/s (I2C 400 kHz wyrabia ok. 35)
constexpr uint32_t PTT_DRGANIA_MS = 30;      // eliminacja drgań styków
constexpr uint32_t DEMO_CO_MS = 3000;        // pętla demo przez wszystkie wyrazy
constexpr uint32_t STOS_PETLI = 32 * 1024;   // stos zadania loop (stan maszyny kopiowany przez wartość)
constexpr double LIMIT_DT = 0.25;            // jak silnik.js

// ---- mikrofon ----
constexpr uint32_t MIK_CZESTOTLIWOSC = 16000;
constexpr int MIK_PROBEK = 256;              // jedna paczka = 16 ms
constexpr float MIK_DB_CISZA = -62.0f;       // poziom 0
constexpr float MIK_DB_GLOSNO = -18.0f;      // poziom 1
constexpr uint32_t MIK_STOS = 4096;
constexpr int MIK_PRIORYTET = 2;
constexpr int MIK_RDZEN = 0;

// ---- jasność (setContrast) ----
constexpr uint8_t KONTRAST_MIN = 6;
constexpr uint8_t KONTRAST_MAX = 255;
constexpr int KONTRAST_KROK = 4;             // mniejsze zmiany nie idą na magistralę

// ---- ekran 128x64, twarz ----
constexpr int EKRAN_W = 128;
constexpr int EKRAN_H = 64;
constexpr float TWARZ_K = 54.0f;             // pikseli na jednostkę twarzy
constexpr float TWARZ_CX = 64.0f;
constexpr float TWARZ_CY = 27.0f;
constexpr float MIN_GRUBOSC = 1.6f;          // najcieńsza kreska w pikselach
constexpr float PROG_PELNY = 110.0f / 255.0f; // jak próg 110 w podglądzie OLED w rysuj.js
constexpr float PROG_SLABY = 0.1f;           // poniżej: znaczek niewidoczny; między progami: kropkowany
constexpr float KROK_KROPEK = 2.0f;          // odstęp kropek słabego znaczka (px)
constexpr float PROG_BLYSKU = 0.4f;          // migawka: odwrócenie ekranu powyżej tego progu

// ---- karta: twarz maleje i ucieka w lewo (jak tryb oled w rysuj.js) ----
constexpr float KARTA_ZMNIEJSZ = 0.42f;
constexpr float KARTA_PRZESUN = 35.0f;       // px w lewo przy pełnej karcie
constexpr float KARTA_TEMPO = 9.0f;
constexpr float KARTA_TEMPO_OGR = 30.0f;
constexpr float KARTA_PROG_TEKSTU = 0.5f;
constexpr int KARTA_X = 58;
constexpr int KARTA_Y = 10;
constexpr int KARTA_WIERSZ = 12;
constexpr int KARTA_WIERSZY = 4;

// ---- wskaźniki ----
constexpr int STATUS_Y = 1;
constexpr int STATUS_MARGINES = 3;
constexpr int REC_KROPKA = 4;                // kwadrat 4x4 jak w podglądzie OLED
constexpr float REC_MIGANIE = 4.0f;          // rad/s
constexpr float REC_PROG_MIGANIA = -0.3f;

}  // namespace konfig
