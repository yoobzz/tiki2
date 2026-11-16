// ui_tiki.cpp – zob. ui_tiki.h. Liczby (położenia, promienie, czasy) jak w ekran-figma/aplikacja/src:
// ui.js (POZYCJE, R_ORBITY, przytrzymanie 520 ms, przeciągnięcie od góry), sceny-ust.js (ORBITA, SCENY, DOL, RZAD),
// kontrolki.js (pokrętło 270° od 135°), styl.css (koła 44 px, ikony 20 px, kreska 1,5 px).
#include "ui_tiki.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ikony.gen.h"

namespace ui {

namespace {

constexpr float W = 240, H = 320;
constexpr float PI2 = 6.2831853f;
constexpr float R_ORBITY = 96, R_PLANETY = 22, R_PRZYCISKU = 22;
constexpr float KRESKA_KOLA = 1.5f, ALFA_LINII = 0.22f, ALFA_CICHY = 0.55f;
constexpr float DOL = 292;
constexpr float SKALA_TWARZY = 0.94f;  // k = r * 0,94 (jak twarz w kanwie stworka)
constexpr uint32_t PRZYTRZYMAJ_MS = 520, OTWARCIE_MS = 420, WEJSCIE_MS = 300, ZNIKANIE_MS = 220;
constexpr int PRZESUNIECIE = 10;       // px: dalej to już przeciąganie, nie stuknięcie

struct Poz { float x, y, r; };
constexpr Poz GLOS{214, 26, 0};
constexpr Poz DOM{120, 160, 120}, ORBITA_P{120, 160, 46}, SRODEK{120, 150, 40}, GORA{120, 60, 34};

struct Planeta { const char* ik; const char* slowo; Scena scena; };
constexpr Planeta ORBITA[] = {
    {"glosnik", "dźwięk", Scena::dzwiek},     {"slonce", "światło", Scena::swiatlo},
    {"dzien", "dzień", Scena::leki},         {"nagrywanie", "nagrania", Scena::nagrania},
    {"wifi", "łączność", Scena::polaczenia},  {"klodka", "prywatność", Scena::prywatnosc},
    {"tylda", "ja", Scena::ja},               {"ksiezyc", "cisza", Scena::BRAK},  // przełącznik
};
constexpr int PLANET = sizeof(ORBITA) / sizeof(ORBITA[0]);

struct OpisSceny { const char* slowo; Poz poz; const char* przyciski[4]; int ile; };
const OpisSceny SCENY[] = {
    {"dźwięk", SRODEK, {"nuta", "wibracje", "napisy", "wiecej"}, 4},
    {"światło", SRODEK, {"polkole", "zegar", "fala", nullptr}, 3},
    {"dzień", SRODEK, {nullptr}, 0},  // pierścień dnia i jego przyciski: ui_dzien.cpp
    {"nagrania", GORA, {nullptr}, 0},
    {"łączność", GORA, {"wifi", nullptr}, 1},
    {"prywatność", GORA, {nullptr}, 0},
    {"ja", GORA, {nullptr}, 0},
    {"tydzień", GORA, {nullptr}, 0},
    {"apteczka", GORA, {nullptr}, 0},
    {"napełnij", GORA, {nullptr}, 0},
};
// scena-rodzic: stworek cofa do niej (zamiast do orbity)
Scena rodzic(Scena s) { return s == Scena::tydzien || s == Scena::apteczka ? Scena::leki : s == Scena::napelnij ? Scena::tydzien : Scena::BRAK; }
bool scenaDnia(Scena s) { return s == Scena::leki || s == Scena::tydzien || s == Scena::apteczka || s == Scena::napelnij; }

// pokrętło głośności (kontrolki.js): środek 120,150, promień 92, 270° od 135° (kąt ekranowy, zgodnie z zegarem)
constexpr float POK_X = 120, POK_Y = 150, POK_R = 92, POK_GRUB = 7;
constexpr float KAT_START = 135, KAT_ZAKRES = 270;



float rzad(int i, int n) { return 120 + (i - (n - 1) / 2.0f) * 50; }
float ogr(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
float wyjscie(float t) { t = ogr(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }  // ease-out
float odl(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
// kąt ekranowy (0 = prawo, zgodnie z zegarem) -> kąt warstwy (0 = góra, zgodnie z zegarem), radiany
float katWarstwy(float stopnie) { return (stopnie + 90) * PI2 / 360; }

}  // namespace

Tiki::Tiki() {}

void Tiki::ustawSiec(const char* nazwa, int rssi, const char* adres, TrybSieci tryb) {
  snprintf(siecNazwa_, sizeof(siecNazwa_), "%s", nazwa ? nazwa : "");
  snprintf(siecAdres_, sizeof(siecAdres_), "%s", adres ? adres : "");
  siecRssi_ = rssi;
  siecTryb_ = tryb;
}

void Tiki::ustawGlosnosc(int v, uint32_t ms) {
  if (v < 0 || v > 10 || (palec_ && ciagnie_) || ms - glosRecznieMs_ < 3000) return;
  glosnosc_ = v;
}

void Tiki::slowo(const char* t, uint32_t ms, uint32_t naMs) {
  snprintf(slowo_, sizeof(slowo_), "%s", t);
  slowoDo_ = ms + naMs;
}

bool Tiki::naStworku(int x, int y) const { return odl(x, y, tx_, ty_) < tk_ / SKALA_TWARZY; }

int Tiki::planetaPod(int x, int y) const {
  int naj = -1;
  float najD = R_PLANETY + 12;
  for (int i = 0; i < PLANET; i++) {
    const float a = (-90 + i * 360.0f / PLANET) * PI2 / 360;
    const float d = odl(x, y, ORBITA_P.x + R_ORBITY * cosf(a), ORBITA_P.y + R_ORBITY * sinf(a));
    if (d < najD) { najD = d; naj = i; }
  }
  return naj;
}

int Tiki::przyciskPod(int x, int y) const {
  if (tryb_ != Tryb::scena || scena_ == Scena::BRAK) return -1;
  const OpisSceny& o = SCENY[(int)scena_];
  for (int i = 0; i < o.ile; i++)
    if (odl(x, y, rzad(i, o.ile), DOL) < R_PRZYCISKU + 6) return i;
  return -1;
}

void Tiki::otworzOrbite(uint32_t ms) {
  tryb_ = Tryb::orbita;
  scena_ = Scena::BRAK;
  zmiana_ = ms;
  cel_ = -1;
  slowo("wybierz", ms, 1100);
}

void Tiki::zamknij(uint32_t ms) {
  tryb_ = Tryb::dom;
  scena_ = Scena::BRAK;
  zmiana_ = ms;
  slowo_[0] = 0;
}

void Tiki::otworzScene(Scena s, uint32_t ms) {
  tryb_ = Tryb::scena;
  scena_ = s;
  zmiana_ = ms;
  slowo(SCENY[(int)s].slowo, ms);
}

void Tiki::dotyk(bool palec, int x, int y, uint32_t ms) {
  if (palec) { dotknieto_ = true; ostatniDotyk_ = ms; }
  if (palec && !palec_) {  // dotknięcie
    palec_ = true;
    x0_ = x_ = x; y0_ = y_ = y; t0_ = ms;
    ruch_ = zuzyty_ = ciagnie_ = false;
    if (tryb_ == Tryb::orbita) {
      cel_ = planetaPod(x, y);
      if (cel_ >= 0) slowo(ORBITA[cel_].slowo, ms);
    } else if (tryb_ == Tryb::scena && scena_ == Scena::dzwiek) {
      if (fabsf(odl(x, y, POK_X, POK_Y) - POK_R) < 22) ciagnie_ = true;
    } else if (tryb_ == Tryb::scena && scena_ == Scena::swiatlo) {
      if (!naStworku(x, y) && y < DOL - 30) { ciagnie_ = true; jasnoscStart_ = jasnosc_; }
    }
  }
  if (palec) {  // ruch
    x_ = x; y_ = y;
    if (abs(x - x0_) > PRZESUNIECIE || abs(y - y0_) > PRZESUNIECIE) ruch_ = true;
    if (tryb_ == Tryb::dom && !zuzyty_ && y0_ < 50 && y - y0_ > 34) { zuzyty_ = true; otworzOrbite(ms); }
    if (tryb_ == Tryb::orbita) {
      const int c = planetaPod(x, y);
      if (c != cel_) { cel_ = c; if (c >= 0) slowo(ORBITA[c].slowo, ms); }
    }
    if (ciagnie_ && scena_ == Scena::dzwiek) {
      float kat = atan2f(y - POK_Y, x - POK_X) * 360 / PI2;  // ekranowy
      float u = fmodf(kat - KAT_START + 720, 360) / KAT_ZAKRES;
      if (u > 1) u = u > 1 + (360 - KAT_ZAKRES) / KAT_ZAKRES / 2 ? 0 : 1;  // martwa strefa na dole
      const int v = (int)lroundf(u * 10);
      if (v != glosnosc_) {
        glosnosc_ = v;
        zmGlos_ = true;
        glosRecznieMs_ = ms;
        char b[8];
        snprintf(b, sizeof(b), "%d", v);
        slowo(b, ms, 900);
      }
    }
    if (ciagnie_ && scena_ == Scena::swiatlo) {
      const int j = (int)ogr(jasnoscStart_ + lroundf((y0_ - y) / 30.0f), 1, 5);
      if (j != jasnosc_) {
        jasnosc_ = j;
        zmJasn_ = true;
        char b[8];
        snprintf(b, sizeof(b), "%d", j);
        slowo(b, ms, 900);
      }
    }
  }
  if (!palec && palec_) {  // puszczenie
    palec_ = false;
    if (tryb_ == Tryb::dom) {
      if (!zuzyty_ && !ruch_ && ms - t0_ < PRZYTRZYMAJ_MS) { stuk_ = true; stukX_ = x_ / W; stukY_ = y_ / H; }
    } else if (tryb_ == Tryb::orbita && zuzyty_) {
      // ten sam palec otworzył orbitę (przytrzymanie, przeciągnięcie od góry): puszczenie niczego nie wybiera
    } else if (tryb_ == Tryb::orbita) {
      if (cel_ >= 0) {
        if (ORBITA[cel_].scena == Scena::BRAK) {
          cisza_ = !cisza_;
          slowo(cisza_ ? "cisza" : "dźwięki", ms);
          cel_ = -1;
        } else {
          otworzScene(ORBITA[cel_].scena, ms);
        }
      } else if (!ruch_ && naStworku(x_, y_)) {
        zamknij(ms);
      }
    } else if (tryb_ == Tryb::scena && !ciagnie_) {
      puscWScenie(x_, y_, ms);
    }
    ciagnie_ = false;
  }
}

void Tiki::puscWScenie(int x, int y, uint32_t ms) {
  if (ruch_) return;
  if (naStworku(x, y)) {
    if (wsteczDzien(ms)) return;
    const Scena r = rodzic(scena_);
    if (r != Scena::BRAK) otworzScene(r, ms); else otworzOrbite(ms);
    return;
  }
  if (scenaDnia(scena_) && puscDzien(x, y, ms)) return;
  const int b = przyciskPod(x, y);
  if (scena_ == Scena::polaczenia) {
    if (b == 0) { zmienSiec_ = true; slowo("zmień sieć", ms); }
    return;
  }
  if (b >= 0 && b < 4) {
    const OpisSceny& o = SCENY[(int)scena_];
    if (o.przyciski[b] && !strcmp(o.przyciski[b], "wiecej")) { slowo("więcej", ms); return; }
    bool& pr = przelaczniki_[(int)scena_ < 3 ? (int)scena_ : 0][b];
    pr = !pr;
    static const char* NAZWY_DZWIEK[] = {"dźwięki", "wibracje", "napisy"};
    static const char* NAZWY_SWIATLO[] = {"motyw", "przygaszanie", "mniej ruchu"};
    const char* n = scena_ == Scena::dzwiek ? NAZWY_DZWIEK[b] : scena_ == Scena::swiatlo ? NAZWY_SWIATLO[b] : "przypominaj";
    slowo(n, ms);
  }
}

// ---------- klocki warstwy ----------
void Tiki::kolo(float x, float y, float r, float grubosc, warstwa::Kolor k, float a) {
  if (w_.ile >= warstwa::MAKS || a <= 0.01f) return;
  warstwa::Element& e = w_.e[w_.ile++];
  memset(&e, 0, sizeof(e));  // zera także w dopełnieniu (porównanie memcmp między klatkami)
  e.rodzaj = warstwa::Rodzaj::kolo;
  e.x = x; e.y = y; e.promien = r; e.grubosc = grubosc; e.kolor = k; e.alfa = a;
}

void Tiki::luk(float x, float y, float r, float grubosc, float k0, float k1, warstwa::Kolor k, float a) {
  if (w_.ile >= warstwa::MAKS || a <= 0.01f || k1 <= k0) return;
  warstwa::Element& e = w_.e[w_.ile++];
  memset(&e, 0, sizeof(e));  // zera także w dopełnieniu (porównanie memcmp między klatkami)
  e.rodzaj = warstwa::Rodzaj::luk;
  e.x = x; e.y = y; e.promien = r; e.grubosc = grubosc; e.kat0 = k0; e.kat1 = k1; e.kolor = k; e.alfa = a;
}

void Tiki::ikona(const char* nazwa, float cx, float cy, warstwa::Kolor k, float a) {
  if (!strcmp(nazwa, "wiecej")) {  // trzy kropki (ikona tylko w dane.js aplikacji)
    for (int i = -1; i <= 1; i++) kolo(cx + i * 5.5f, cy, 1.5f, 0, k, a);
    return;
  }
  const uint8_t* m = ikony::znajdz(nazwa);
  if (!m || w_.ile >= warstwa::MAKS || a <= 0.01f) return;
  warstwa::Element& e = w_.e[w_.ile++];
  memset(&e, 0, sizeof(e));  // zera także w dopełnieniu (porównanie memcmp między klatkami)
  e.rodzaj = warstwa::Rodzaj::ikona;
  e.x = roundf(cx - ikony::ROZMIAR / 2.0f); e.y = roundf(cy - ikony::ROZMIAR / 2.0f);
  e.maska = m; e.kolor = k; e.alfa = a;
}

void Tiki::napis(const char* t, float cx, float cy, bool duzy, warstwa::Kolor k, float a) {
  if (w_.ile >= warstwa::MAKS || a <= 0.01f || !t[0]) return;
  warstwa::Element& e = w_.e[w_.ile++];
  memset(&e, 0, sizeof(e));  // zera także w dopełnieniu (porównanie memcmp między klatkami)
  e.rodzaj = warstwa::Rodzaj::napis;
  e.x = cx; e.y = cy; e.kolor = k; e.alfa = a; e.duzy = duzy;
  snprintf(e.tekst, sizeof(e.tekst), "%s", t);
}

void Tiki::przycisk(const char* ik, float x, float y, bool wl, float a) {
  if (wl) {
    kolo(x, y, R_PRZYCISKU, 0, warstwa::Kolor::akcent, a);
    ikona(ik, x, y, warstwa::Kolor::tlo, a);
  } else {
    kolo(x, y, R_PRZYCISKU - KRESKA_KOLA / 2, KRESKA_KOLA, warstwa::Kolor::tusz, ALFA_LINII * a);
    ikona(ik, x, y, warstwa::Kolor::tusz, a);
  }
}

// ---------- klatka ----------
void Tiki::zbuduj(uint32_t ms) {
  w_.ile = 0;
  using K = warstwa::Kolor;
  if (tryb_ == Tryb::orbita) {
    const float t = wyjscie((ms - zmiana_) / (float)OTWARCIE_MS);
    for (int i = 0; i < PLANET; i++) {
      const float a = (-90 + i * 360.0f / PLANET) * PI2 / 360;
      const float px = ORBITA_P.x + R_ORBITY * cosf(a) * t, py = ORBITA_P.y + R_ORBITY * sinf(a) * t;
      const bool cel = i == cel_, wl = ORBITA[i].scena == Scena::BRAK && cisza_;
      const float r = R_PLANETY * (0.2f + 0.8f * t) * (cel ? 1.22f : 1);
      if (wl) {
        kolo(px, py, r, 0, K::akcent, t);
        ikona(ORBITA[i].ik, px, py, K::tlo, t);
      } else {
        kolo(px, py, r - KRESKA_KOLA / 2, KRESKA_KOLA, cel ? K::akcent : K::tusz, cel ? t : ALFA_LINII * t);
        ikona(ORBITA[i].ik, px, py, cel ? K::akcent : K::tusz, t);
      }
    }
    napis("72%", 120, 304, false, K::tusz, ALFA_CICHY * wyjscie((ms - zmiana_ - 300) / 300.0f));
  } else if (tryb_ == Tryb::scena) {
    const float a = wyjscie((ms - zmiana_) / (float)WEJSCIE_MS);
    const OpisSceny& o = SCENY[(int)scena_];
    if (scena_ == Scena::dzwiek) {
      const float k0 = katWarstwy(KAT_START), k1 = katWarstwy(KAT_START + KAT_ZAKRES);
      luk(POK_X, POK_Y, POK_R, POK_GRUB, k0, k1, K::tusz, ALFA_LINII * a);
      const float u = glosnosc_ / 10.0f;
      if (u > 0.001f) luk(POK_X, POK_Y, POK_R, POK_GRUB, k0, k0 + (k1 - k0) * u, K::akcent, a);
      for (int i = 0; i <= 10; i++) {
        const float kat = (KAT_START + i * KAT_ZAKRES / 10) * PI2 / 360;
        kolo(POK_X + (POK_R + 12) * cosf(kat), POK_Y + (POK_R + 12) * sinf(kat), 1.6f, 0, K::tusz, ALFA_CICHY * a);
      }
      const float kg = (KAT_START + u * KAT_ZAKRES) * PI2 / 360;
      kolo(POK_X + POK_R * cosf(kg), POK_Y + POK_R * sinf(kg), 9, 0, K::tusz, a);
    } else if (scena_ == Scena::swiatlo) {
      for (int i = 0; i < 5; i++)  // miarka: 5 kresek, zapalone do bieżącej jasności
        kolo(212, 210 - i * 30, 3, 0, i < jasnosc_ ? K::akcent : K::tusz, i < jasnosc_ ? a : ALFA_LINII * a);
    } else if (scenaDnia(scena_)) {
      zbudujDzien(ms, a);
    } else if (scena_ == Scena::polaczenia) {
      if (siecTryb_ == TrybSieci::punktDostepu) {
        napis("połącz telefon", 120, 124, false, K::tusz, ALFA_CICHY * a);  // napis ma najwyżej 128 px szerokości
        napis("z siecią", 120, 142, false, K::tusz, ALFA_CICHY * a);
        napis("Tiki", 120, 166, true, K::akcent, a);
        napis("i otwórz", 120, 192, false, K::tusz, ALFA_CICHY * a);
        napis("192.168.4.1", 120, 210, false, K::tusz, ALFA_CICHY * a);
      } else {
        napis(siecNazwa_[0] ? siecNazwa_ : "brak sieci", 120, 146, true, K::tusz, a);
        const int kreski = siecTryb_ != TrybSieci::polaczona ? 0 : siecRssi_ > -55 ? 4 : siecRssi_ > -65 ? 3 : siecRssi_ > -75 ? 2 : 1;
        for (int i = 0; i < 4; i++)  // siła sygnału: 4 kropki rosnące
          kolo(105 + i * 10, 176, 2 + i * 0.7f, 0, i < kreski ? K::akcent : K::tusz, i < kreski ? a : ALFA_LINII * a);
        const char* st = siecTryb_ == TrybSieci::polaczona ? siecAdres_ : siecTryb_ == TrybSieci::laczy ? "łączę…" : "bez połączenia";
        napis(st, 120, 202, false, K::tusz, ALFA_CICHY * a);
      }
    } else if (scena_ == Scena::ja) {
      napis("tiki", 120, 150, true, K::tusz, a);
    } else {
      ikona(ORBITA[(int)scena_].ik, 120, 160, K::tusz, a);
    }
    for (int i = 0; i < o.ile; i++) {
      const bool wl = (int)scena_ < 3 && o.przyciski[i] && strcmp(o.przyciski[i], "wiecej") && przelaczniki_[(int)scena_][i];
      przycisk(o.przyciski[i], rzad(i, o.ile), DOL, wl, a);
    }
  }
  // głos (płytka z Xiaozhi) tylko w otwartym interfejsie, w prawym górnym rogu: cichy dymek, gdy się odzywa;
  // przekreślony w kolorze akcentu, gdy nie
  if (tryb_ == Tryb::orbita && pies_ != StanPieska::nieznany) {
    const float t = wyjscie((ms - zmiana_) / (float)OTWARCIE_MS);
    if (pies_ == StanPieska::polaczony) ikona("dymek", GLOS.x, GLOS.y, K::tusz, ALFA_CICHY * t);
    else ikona("dymek_brak", GLOS.x, GLOS.y, K::akcent, t);
  }
  // słowo pod stworkiem
  if (slowo_[0]) {
    const float a = ms < slowoDo_ ? 0.9f : 0.9f * (1 - ogr((ms - slowoDo_) / (float)ZNIKANIE_MS, 0, 1));
    if (a <= 0.01f) {
      slowo_[0] = 0;
    } else {
      float y = 274;
      bool duzy = false;
      if (tryb_ == Tryb::orbita) y = 214;
      else if (tryb_ == Tryb::scena) {
        const Poz& p = SCENY[(int)scena_].poz;
        if (p.y == SRODEK.y) { y = 194; duzy = true; } else y = 100;
      }
      napis(slowo_, 120, y, duzy, K::tusz, a);
    }
  }
}

const warstwa::Warstwa& Tiki::klatka(uint32_t ms, Polecenia& p) {
  // przytrzymanie na ekranie głównym otwiera orbitę
  if (palec_ && tryb_ == Tryb::dom && !ruch_ && !zuzyty_ && ms - t0_ > PRZYTRZYMAJ_MS) {
    zuzyty_ = true;
    otworzOrbite(ms);
  }
  // twarz płynnie do położenia trybu
  Poz cel = DOM;
  if (tryb_ == Tryb::orbita) cel = ORBITA_P;
  else if (tryb_ == Tryb::scena) cel = SCENY[(int)scena_].poz;
  const float dt = ostatniaKlatka_ ? (ms - ostatniaKlatka_) / 1000.0f : 0;
  ostatniaKlatka_ = ms;
  const float f = 1 - expf(-dt / 0.09f);
  tx_ += (cel.x - tx_) * f;
  ty_ += (cel.y - ty_) * f;
  tk_ += (cel.r * SKALA_TWARZY - tk_) * f;
  if (fabsf(cel.x - tx_) < 0.05f && fabsf(cel.y - ty_) < 0.05f && fabsf(cel.r * SKALA_TWARZY - tk_) < 0.05f) {
    tx_ = cel.x; ty_ = cel.y; tk_ = cel.r * SKALA_TWARZY;
  }
  klatkaDzien(ms);
  // warstwa: nowa wersja tylko, gdy coś się zmieniło (skrót FNV-1a zamiast pełnej kopii poprzedniej warstwy:
  // na C3 z Wi-Fi każdy kilobajt RAM się liczy)
  static uint32_t poprzSkrot = 0, poprzWersja = 0;
  zbuduj(ms);
  uint32_t skrot = 2166136261u ^ (uint32_t)w_.ile;
  const uint8_t* bajty = reinterpret_cast<const uint8_t*>(w_.e);
  for (size_t i = 0; i < (size_t)w_.ile * sizeof(warstwa::Element); i++) skrot = (skrot ^ bajty[i]) * 16777619u;
  if (skrot != poprzSkrot) { poprzSkrot = skrot; poprzWersja++; }
  w_.wersja = poprzWersja;
  p.twarzX = tx_; p.twarzY = ty_; p.twarzK = tk_;
  p.stuk = stuk_; p.stukX = stukX_; p.stukY = stukY_;
  p.jasnosc = jasnosc_; p.zmianaJasnosci = zmJasn_;
  p.dotknieto = dotknieto_;
  p.zmienSiec = zmienSiec_;
  p.glosnosc = glosnosc_; p.zmianaGlosnosci = zmGlos_;
  p.komora = komora_; p.zmianaKomory = zmKomora_; p.mow = mow_;
  p.przypomnij = przypomnij_;
  if (przypomnij_) memcpy(p.przypomnienie, przypomnienie_, sizeof(p.przypomnienie));
  stuk_ = zmJasn_ = dotknieto_ = zmienSiec_ = zmGlos_ = zmKomora_ = mow_ = przypomnij_ = false;
  return w_;
}

}  // namespace ui
