// ekran_rgb.h – kolorowy ekran urządzenia (np. ST7789 240×320) jak tryb "ekran" w src/web/rysuj.js:
// twarz z wygładzaniem (wypełnienie z kryciem, kreska z zaokrąglonymi łączeniami), dodatki w kolorze
// akcentu, jasność jako krycie, migawka jako biała nakładka, wskaźniki niezależne od mimiki
// (nagrywanie: ramka, kropka, "nagrywam mm:ss"; po prawej: czeka / błąd / bez sieci / bateria).
// Czysty C++ (bez Arduino): ten sam kod rysuje na płytce i w teście na hoście.
//
// Klatka w dwóch krokach: przygotuj() liczy geometrię i zwraca prostokąt do odświeżenia
// (suma bieżącej i poprzedniej klatki), rysuj() wypełnia dowolny fragment klatki (np. pas 240×40)
// pikselami RGB565, więc pełna klatka nie musi leżeć w pamięci.
#pragma once
#include <stdint.h>

#include "maszyna.h"
#include "twarz.h"
#include "warstwa.h"

namespace ekran_rgb {

struct Rgb {
  float r, g, b;  // 0..255, mieszanie w sRGB jak canvas
};

struct Motyw {
  Rgb tlo, tusz, akcent, nagr;
  float cichy;  // krycie tuszu dla cichych napisów
};

extern const Motyw CIEMNY;  // MOTYWY.ciemny w rysuj.js
extern const Motyw JASNY;   // MOTYWY.jasny

// [x0, x1) × [y0, y1)
struct Prostokat {
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  bool pusty() const { return x1 <= x0 || y1 <= y0; }
};

struct Ustawienia {
  int w = 240;
  int h = 320;
  bool zamienBajty = true;   // ST7789 po SPI chce RGB565 starszym bajtem najpierw
  bool pelnaKlatka = false;  // true = zawsze cały ekran (do porównania na płytce)
};

constexpr int MAKS_KSZTALTOW = 3 + twarz::MAKS_DODATKOW;
constexpr int MAKS_NAPISOW = 5;
constexpr int NAPIS_MAKS_W = 128;  // szerokość bufora czcionki U8g2
constexpr int NAPIS_MAKS_H = 16;
constexpr int NAPIS_DL = 32;

struct Ksztalt {
  float x[twarz::N], y[twarz::N];
  float pol;         // połowa grubości kreski w px
  float aKreski;     // krycie kreski
  float aWypel;      // krycie wypełnienia (0 = bez)
  Rgb kolor;
  Prostokat ramka;   // obrys z zapasem na kreskę i wygładzanie
  // to samo w 1/16 px na liczbach całkowitych (liczone raz na klatkę w przygotuj())
  int32_t qx[twarz::N], qy[twarz::N];
  int32_t zasiegQ;   // (pol + 1) w 1/16 px
  int32_t polQ;
};

struct Napis {
  char tekst[NAPIS_DL];
  int x, y, w, h;    // lewy górny róg bitmapy
  Rgb kolor;
  float alfa;
  uint8_t bity[NAPIS_MAKS_H][NAPIS_MAKS_W / 8];
};

struct Wskazniki {
  bool nagrywanie = false;
  float alfaKropki = 1;
  int liczbaNapisow = 0;
  Napis napisy[MAKS_NAPISOW];
};

class Ekran {
 public:
  explicit Ekran(const Ustawienia& u, const Motyw& m = CIEMNY);

  // Liczy geometrię klatki; zwraca prostokąt do odświeżenia (pusty = nic się nie zmieniło).
  Prostokat przygotuj(const twarz::Poza& poza, const maszyna::Widok& w, double czas, bool ograniczony);

  // Rysuje fragment klatki r do bufora RGB565: (r.x1 - r.x0) × (r.y1 - r.y0) pikseli, wiersz po wierszu.
  void rysuj(uint16_t* bufor, const Prostokat& r) const;

  void ustawMotyw(const Motyw& m);
  // położenie i wielkość twarzy (k = promień skali twarzy w px); domyślnie środek ekranu, k = W/2 * 0,94
  void ustawTwarz(float cx, float cy, float k);
  // elementy interfejsu pod twarzą; kopiowane, gdy zmieni się wersja
  void ustawWarstwe(const warstwa::Warstwa& w);
  int szerokosc() const { return u_.w; }
  int wysokosc() const { return u_.h; }

 private:
  void przygotujKsztalty(const twarz::Poza& poza);
  void przygotujWskazniki(const maszyna::Widok& w, double czas, bool ograniczony);
  Prostokat ramkaWskaznikow(const Wskazniki& wk) const;
  void rysujWiersz(Rgb* wiersz, int y, int x0, int x1) const;
  void wskaznikiWWierszu(Rgb* wiersz, int y, int x0, int x1) const;
  void warstwaWWierszu(Rgb* wiersz, int y, int x0, int x1) const;
  Prostokat ramkaWarstwy() const;

  Ustawienia u_;
  Motyw m_;
  Ksztalt ksztalty_[MAKS_KSZTALTOW];
  int liczba_ = 0;
  Prostokat poprzednie_[MAKS_KSZTALTOW];
  int liczbaPoprzednich_ = 0;
  Wskazniki wsk_;
  Wskazniki wskPoprz_;
  float blysk_ = 0;
  float blyskPoprz_ = 0;
  bool wszystko_ = true;  // następna klatka rysuje cały ekran (start, zmiana motywu)
  float twCx_ = -1, twCy_ = -1, twK_ = -1;  // -1 = domyślnie
  // wskaźnik zamiast kopii (oszczędza ~5 kB RAM na C3): warstwa żyje w ui::Tiki i nie zmienia się między
  // ustawWarstwe a rysowaniem; wersja i liczba zapamiętane osobno, bo ui przebudowuje ją co klatkę
  const warstwa::Warstwa* warstwa_ = nullptr;
  int warstwaIle_ = 0;
  uint32_t warstwaWersja_ = 0;
  // napisy warstwy mają osobne miejsca (bufor czcionki jest duży); element -> miejsce w slotNapisu_
  static constexpr int MAKS_NAPISOW_WARSTWY = 14;
  Napis napisyWarstwy_[MAKS_NAPISOW_WARSTWY];
  int8_t slotNapisu_[warstwa::MAKS];
  Prostokat ramkiWarstwy_[warstwa::MAKS];
  Prostokat brudnaWarstwa_;  // obszar do przerysowania po zmianie warstwy (stara + nowa)
};

}  // namespace ekran_rgb
