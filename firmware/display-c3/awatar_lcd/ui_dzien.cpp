// ui_dzien.cpp – sceny dnia Tiki na płytce (13.11): port ekran-figma/aplikacja/src/sceny-dzien.js.
// Dzień = pierścień doby wokół stworka (0–24, południe na górze): pory leków jako tabletki, zadania jako ikony,
// punkt „teraz”; stuknięcie = skupienie (komora, godzina, ✓ / później / pomiń), „+” = zadanie głosem albo ikoną
// i godziną. Tydzień 7 × 4 kropki + 7 kapsuł, apteczka (tabletki, pory ikonami), napełnianie komora po komorze.
// Komora świeci na pasku LED pieska (Polecenia.komora -> UDP {"t":"komora","n":N}).
// Rysuje tylko koła, łuki, ikony i napisy warstwy (ekran_rgb); tabletki to nakładające się kółka.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ikony.gen.h"
#include "ui_tiki.h"

namespace ui {

namespace {

constexpr float PI2 = 6.2831853f;
constexpr float CX = 120, CY = 150, R = 86, DOL = 292, R_PRZ = 22;
constexpr float KRESKA = 1.5f, A_LINII = 0.22f, A_CICHY = 0.55f;
constexpr int TRYB_ZWYKLY = 0, TRYB_SKUPIENIE = 1, TRYB_DODAJ = 2, TRYB_CZAS = 3;
constexpr int NOWE = 99;
constexpr uint32_t GLOS_SLUCHA_MS = 1500, WPADA_MS = 700;
constexpr uint32_t GLOS_CZEKA_MS = 25000;  // tyle czekamy na wynik z pieska (narzędzie planu), potem cisza
constexpr int ODLOZ_MIN = 30;              // „później”: ponowne przypomnienie po pół godzinie

const char* const DNI[7] = {"poniedziałek", "wtorek", "środa", "czwartek", "piątek", "sobota", "niedziela"};
const char* const DNI_LIT[7] = {"p", "w", "ś", "c", "p", "s", "n"};
const char* const DNI_KR[7] = {"pn", "wt", "śr", "cz", "pt", "sb", "nd"};
struct PoraD { int min; int komora; const char* ik; const char* slowo; };
constexpr PoraD PORY[4] = {{480, 1, "wschod", "rano"}, {720, 2, "slonce", "południe"}, {1080, 3, "zachod", "wieczór"}, {1320, 4, "ksiezyc", "noc"}};
const char* const TYPY[3][2] = {{"telefon", "telefon"}, {"lista", "zakupy"}, {"kalendarz", "spotkanie"}};
constexpr int GODZINY[3] = {540, 810, 1200};
// wygląd leku dodanego głosem: pierwszy niezajęty z tej listy (żeby tabletki się różniły)
constexpr Ksztalt KSZTALTY[3] = {Ksztalt::kapsulka, Ksztalt::okragla, Ksztalt::podluzna};
constexpr KolorLeku KOLORY[4] = {KolorLeku::piasek, KolorLeku::lawenda, KolorLeku::bialy, KolorLeku::szary};

// kopia tekstu UTF-8 przycięta do n-1 bajtów na granicy znaku; bez cudzysłowów i ukośników (idzie potem w JSON)
void kopiujUtf8(char* d, int n, const char* z) {
  int k = 0;
  for (int i = 0; z[i] && k < n - 1;) {
    const unsigned char c = (unsigned char)z[i];
    const int dl = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    if (k + dl > n - 1) break;
    if (c == '"' || c == '\\' || c < 0x20) { i++; continue; }
    for (int j = 0; j < dl && z[i]; j++) d[k++] = z[i++];
  }
  while (k > 0 && d[k - 1] == ' ') k--;  // przycięte w pół zdania: bez spacji na końcu
  d[k] = 0;
}
// porównanie nazw bez wielkości liter ASCII (polskie znaki muszą się zgadzać dokładnie)
bool taSama(const char* a, const char* b) {
  for (; *a && *b; a++, b++) {
    char x = *a, y = *b;
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y) return false;
  }
  return !*a && !*b;
}

float ogr(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
float wyj(float t) { t = ogr(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
float odl(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
float rzad(int i, int n) { return 120 + (i - (n - 1) / 2.0f) * 50; }
float uMin(int min) { return ogr(min / 1440.0f, 0, 1); }
float katE(float u) { return (135 + u * 270) * PI2 / 360; }       // ekranowy (0 = prawo)
float katW(float u) { return (135 + u * 270 + 90) * PI2 / 360; }  // warstwy (0 = góra)
void pkt(int min, float r, float& x, float& y) { const float a = katE(uMin(min)); x = CX + r * cosf(a); y = CY + r * sinf(a); }
void godz(int min, char* b, int n) { snprintf(b, n, "%d:%02d", min / 60, min % 60); }
bool ma(const Lek& l, int j) { return (l.pory >> j) & 1; }

}  // namespace

int Tiki::godzinaPory(int j) const { return PORY[j].min; }

void Tiki::ustawCzas(int minuty, uint32_t ms, int dzienTygodnia, int dzienDaty) {
  (void)ms;
  if (minuty < 0 || minuty >= 1440) return;
  teraz_ = minuty;
  if (dzienTygodnia >= 0 && dzienTygodnia < 7) {
    if (dzienDaty >= 0 && dzienDaty_ >= 0 && dzienDaty != dzienDaty_) {
      nowyDzien(dzienDaty, dzienTygodnia);
    } else if (dzienTygodnia != dzis_ && !zPamieci_ && dzienDaty_ < 0) {
      // pierwsze uruchomienie bez zapisanego planu: pokazowy tydzień względem prawdziwego dnia
      dzis_ = dzienTygodnia;
      for (int d = 0; d < 7; d++)
        for (int j = 0; j < 4; j++)
          tydz_[d][j] = d < dzis_ ? (d == dzis_ - 1 && j == 3 ? Kom::pominiete : Kom::ok) : d <= dzis_ + 2 ? Kom::pelna : Kom::pusta;
    }
    dzis_ = dzienTygodnia;
    if (dzienDaty >= 0) dzienDaty_ = dzienDaty;
  }
  czasZSieci_ = true;
}

// Nowy dzień: dzisiejsze dawki przechodzą do tygodnia (wzięte = ✓, reszta = pominięte), dawki od zera,
// zrobione zadania znikają. Nowy tydzień (poniedziałek albo przerwa ≥ 7 dni) = wszystkie kapsuły do napełnienia.
void Tiki::nowyDzien(int dzienDaty, int dzienTygodnia) {
  const int roznica = dzienDaty - dzienDaty_;
  for (int j = 0; j < 4; j++) {
    bool jest = false;
    for (int i = 0; i < ileLekow_; i++) jest |= ma(leki_[i], j);
    if (jest) tydz_[dzis_][j] = dawki_[j] == Dawka::przyjete ? Kom::ok : Kom::pominiete;
  }
  if (roznica >= 7 || roznica < 0 || dzienTygodnia < dzis_) {
    for (int d = 0; d < 7; d++)
      for (int j = 0; j < 4; j++) tydz_[d][j] = Kom::pusta;
  } else {
    for (int d = dzis_ + 1; d < dzienTygodnia; d++)  // dni, w których Tiki był wyłączony
      for (int j = 0; j < 4; j++) {
        bool jest = false;
        for (int i = 0; i < ileLekow_; i++) jest |= ma(leki_[i], j);
        if (jest) tydz_[d][j] = Kom::pominiete;
      }
  }
  for (int j = 0; j < 4; j++) { dawki_[j] = Dawka::pozniej; odlozone_[j] = -1; }
  int k = 0;
  for (int i = 0; i < ileZad_; i++) if (!zad_[i].zrobione) zad_[k++] = zad_[i];
  ileZad_ = k;
  dzis_ = dzienTygodnia;
  dzienDaty_ = dzienDaty;
  ostatniaMinuta_ = -1;
}

void Tiki::zapiszPlan(PlanZapis& z) const {
  memset(&z, 0, sizeof(z));  // także dziury między polami: skrót zapisu ma się zmieniać tylko z treścią
  z.wersja = WERSJA_PLANU;
  z.rozmiar = sizeof(PlanZapis);
  z.dzien = dzienDaty_;
  memcpy(z.leki, leki_, sizeof(z.leki));
  z.ileLekow = (uint8_t)ileLekow_;
  memcpy(z.zad, zad_, sizeof(z.zad));
  z.ileZad = (uint8_t)ileZad_;
  memcpy(z.dawki, dawki_, sizeof(z.dawki));
  memcpy(z.tydz, tydz_, sizeof(z.tydz));
  memcpy(z.odlozone, odlozone_, sizeof(z.odlozone));
  z.dzis = (int8_t)dzis_;
}

bool Tiki::wczytajPlan(const PlanZapis& z) {
  if (z.wersja != WERSJA_PLANU || z.rozmiar != sizeof(PlanZapis) || z.ileLekow < 1 || z.ileLekow > MAKS_LEKOW ||
      z.ileZad > MAKS_ZADAN || z.dzis < 0 || z.dzis > 6)
    return false;
  memcpy(leki_, z.leki, sizeof(leki_));
  ileLekow_ = z.ileLekow;
  memcpy(zad_, z.zad, sizeof(zad_));
  ileZad_ = z.ileZad;
  for (int i = 0; i < MAKS_LEKOW; i++) leki_[i].nazwa[sizeof(leki_[i].nazwa) - 1] = 0;
  for (int i = 0; i < MAKS_ZADAN; i++) { zad_[i].nazwa[sizeof(zad_[i].nazwa) - 1] = 0; zad_[i].ik[sizeof(zad_[i].ik) - 1] = 0; }
  memcpy(dawki_, z.dawki, sizeof(dawki_));
  memcpy(tydz_, z.tydz, sizeof(tydz_));
  memcpy(odlozone_, z.odlozone, sizeof(odlozone_));
  dzis_ = z.dzis;
  dzienDaty_ = z.dzien;
  if (lekWybrany_ >= ileLekow_) lekWybrany_ = 0;
  zPamieci_ = true;
  wersjaTresci_++;
  return true;
}

bool Tiki::poraMaLek(int j) const {
  for (int i = 0; i < ileLekow_; i++) if (ma(leki_[i], j)) return true;
  return false;
}

WynikPlanu Tiki::dodajLek(const char* nazwa, int pory, int ile, uint32_t ms) {
  pory &= 0xF;
  if (!nazwa || !nazwa[0] || !pory) return WynikPlanu::zle;
  // pora, która dotąd była pusta, zaczyna od „jeszcze nie” (nie dziedziczy starego „wzięte”)
  for (int j = 0; j < 4; j++) if ((pory >> j & 1) && !poraMaLek(j)) { dawki_[j] = Dawka::pozniej; odlozone_[j] = -1; }
  char n[16];
  kopiujUtf8(n, sizeof(n), nazwa);
  for (int i = 0; i < ileLekow_; i++)
    if (taSama(leki_[i].nazwa, n)) {  // ten sam lek: nowe pory i ilość
      leki_[i].pory = (uint8_t)pory;
      if (ile == 1 || ile == 2) leki_[i].ile = (uint8_t)ile;
      lekWybrany_ = i; wpada_ = 100 + i; wpadaOd_ = ms; glosCo_ = 0;
      slowo(leki_[i].nazwa, ms);
      return WynikPlanu::juzJest;
    }
  if (ileLekow_ >= MAKS_LEKOW) { glosCo_ = 0; slowo("pełna apteczka", ms); return WynikPlanu::pelno; }
  Lek& l = leki_[ileLekow_];
  kopiujUtf8(l.nazwa, sizeof(l.nazwa), n);
  l.ile = (uint8_t)(ile == 2 ? 2 : 1);
  l.pory = (uint8_t)pory;
  l.ksztalt = Ksztalt::kapsulka; l.kolor = KolorLeku::piasek;
  for (int c = 0; c < 12; c++) {  // pierwszy wygląd, którego nikt nie ma
    const Ksztalt k = KSZTALTY[c % 3]; const KolorLeku kol = KOLORY[c / 3];
    bool zajety = false;
    for (int i = 0; i < ileLekow_; i++) zajety |= leki_[i].ksztalt == k && leki_[i].kolor == kol;
    if (!zajety) { l.ksztalt = k; l.kolor = kol; break; }
  }
  lekWybrany_ = ileLekow_; wpada_ = 100 + ileLekow_; wpadaOd_ = ms; ileLekow_++; glosCo_ = 0;
  slowo(l.nazwa, ms);
  for (int j = 0; j < 4; j++) if (ma(l, j)) { zapalKomore(PORY[j].komora); break; }
  return WynikPlanu::ok;
}

WynikPlanu Tiki::dodajZadanie(const char* nazwa, int min, const char* ik, uint32_t ms) {
  if (!nazwa || !nazwa[0] || min < 0 || min >= 1440) return WynikPlanu::zle;
  char n[16];
  kopiujUtf8(n, sizeof(n), nazwa);
  int k = -1;
  for (int i = 0; i < ileZad_; i++) if (taSama(zad_[i].nazwa, n)) k = i;
  const bool bylo = k >= 0;
  if (k < 0) {
    if (ileZad_ >= MAKS_ZADAN) { glosCo_ = 0; slowo("pełny dzień", ms); return WynikPlanu::pelno; }
    k = ileZad_++;
  }
  Zadanie& z = zad_[k];
  kopiujUtf8(z.nazwa, sizeof(z.nazwa), n);
  kopiujUtf8(z.ik, sizeof(z.ik), ik && ikony::znajdz(ik) ? ik : "kalendarz");
  z.min = (int16_t)min; z.zrobione = false;
  wpada_ = 10 + k; wpadaOd_ = ms; glosCo_ = 0;
  char g[8];
  godz(min, g, sizeof(g));
  slowo(g, ms);
  return bylo ? WynikPlanu::juzJest : WynikPlanu::ok;
}

WynikPlanu Tiki::usun(const char* nazwa, uint32_t ms) {
  if (!nazwa || !nazwa[0]) return WynikPlanu::zle;
  char n[16];
  kopiujUtf8(n, sizeof(n), nazwa);
  for (int i = 0; i < ileZad_; i++)
    if (taSama(zad_[i].nazwa, n)) {
      for (int k = i; k < ileZad_ - 1; k++) zad_[k] = zad_[k + 1];
      ileZad_--; wybrany_ = -1; trybDnia_ = TRYB_ZWYKLY;
      slowo("usunięte", ms);
      return WynikPlanu::ok;
    }
  for (int i = 0; i < ileLekow_; i++)
    if (taSama(leki_[i].nazwa, n)) {
      if (ileLekow_ <= 1) { slowo("zostaw jeden", ms); return WynikPlanu::zle; }
      for (int k = i; k < ileLekow_ - 1; k++) leki_[k] = leki_[k + 1];
      ileLekow_--;
      if (lekWybrany_ >= ileLekow_) lekWybrany_ = ileLekow_ - 1;
      for (int j = 0; j < 4; j++) if (!poraMaLek(j)) { dawki_[j] = Dawka::pozniej; odlozone_[j] = -1; }
      slowo("usunięty", ms);
      return WynikPlanu::ok;
    }
  return WynikPlanu::brak;
}

WynikPlanu Tiki::przyjete(int pora, uint32_t ms) {
  if (pora < 0) {  // ta, która czeka; inaczej ostatnia miniona, jeszcze niewzięta
    for (int j = 0; j < 4; j++) if (dawki_[j] == Dawka::czeka) pora = j;
    if (pora < 0)
      for (int j = 0; j < 4; j++) {
        bool jest = false;
        for (int i = 0; i < ileLekow_; i++) jest |= ma(leki_[i], j);
        if (jest && PORY[j].min <= teraz_ + 30 && dawki_[j] != Dawka::przyjete) pora = j;
      }
  }
  if (pora < 0 || pora > 3) return WynikPlanu::brak;
  if (dawki_[pora] == Dawka::przyjete) return WynikPlanu::juzJest;
  dawki_[pora] = Dawka::przyjete; odlozone_[pora] = -1;
  zapalKomore(0);
  slowo("wzięte", ms);
  if (scena_ == Scena::leki && trybDnia_ == TRYB_SKUPIENIE && wybrany_ == pora) { trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1; }
  return WynikPlanu::ok;
}

WynikPlanu Tiki::nieprzyjete(int pora, uint32_t ms) {
  if (pora < 0) {  // ostatnio zaznaczona jako wzięta
    for (int j = 0; j < 4; j++) if (dawki_[j] == Dawka::przyjete && PORY[j].min <= teraz_ + 30) pora = j;
  }
  if (pora < 0 || pora > 3 || !poraMaLek(pora)) return WynikPlanu::brak;
  if (dawki_[pora] == Dawka::pozniej || dawki_[pora] == Dawka::czeka) return WynikPlanu::juzJest;
  // minęła już pora: dawka czeka (przypomnienie dopiero przy „później”), inaczej wraca do „jeszcze nie”
  dawki_[pora] = PORY[pora].min <= teraz_ ? Dawka::czeka : Dawka::pozniej;
  odlozone_[pora] = -1;
  slowo("jeszcze nie", ms);
  return WynikPlanu::ok;
}

void Tiki::opisPlanu(char* b, int n) const {
  static const char* const STAN[4] = {"jeszcze nie", "czeka teraz", "wzięte", "pominięte"};
  int k = snprintf(b, n, "%s %d:%02d. Leki:", DNI[dzis_], teraz_ / 60, teraz_ % 60);
  for (int j = 0; j < 4 && k > 0 && k < n; j++) {
    bool pierwszy = true;
    for (int i = 0; i < ileLekow_ && k < n; i++) {
      if (!ma(leki_[i], j)) continue;
      if (pierwszy) k += snprintf(b + k, n - k, " %s %d:%02d komora %d (%s):", PORY[j].slowo, PORY[j].min / 60,
                                   PORY[j].min % 60, PORY[j].komora, STAN[(int)dawki_[j]]);
      if (k < n) k += snprintf(b + k, n - k, "%s %s x%d", pierwszy ? "" : ",", leki_[i].nazwa, leki_[i].ile);
      pierwszy = false;
    }
    if (!pierwszy && k < n) k += snprintf(b + k, n - k, ";");
  }
  if (k < n) k += snprintf(b + k, n - k, " Zadania:");
  if (!ileZad_ && k < n) k += snprintf(b + k, n - k, " brak");
  for (int i = 0; i < ileZad_ && k < n; i++)
    k += snprintf(b + k, n - k, " %s %d:%02d%s;", zad_[i].nazwa, zad_[i].min / 60, zad_[i].min % 60,
                  zad_[i].zrobione ? " (zrobione)" : "");
  if (n > 0) b[n - 1] = 0;
}

// tabletka z kółek: okrągła = jedno, podłużna i kapsułka = rząd kółek pod kątem (kapsułka dwukolorowa)
void Tiki::tabletka(const Lek& l, float cx, float cy, float s, float a) {
  using K = warstwa::Kolor;
  const K k = l.kolor == KolorLeku::lawenda ? K::akcent : l.kolor == KolorLeku::piasek ? K::piasek : K::tusz;
  const float ak = l.kolor == KolorLeku::szary ? 0.55f * a : a;
  if (l.ksztalt == Ksztalt::okragla) { kolo(cx, cy, 6.5f * s, 0, k, ak); return; }
  const float kat = -32 * PI2 / 360, dx = cosf(kat), dy = sinf(kat);
  for (int i = 0; i < 5; i++) {
    const float t = (i - 2) * 2.6f * s;
    const bool druga = l.ksztalt == Ksztalt::kapsulka && i >= 3;
    kolo(cx + dx * t, cy + dy * t, 3.5f * s, 0, druga ? K::tusz : k, druga ? a : ak);
  }
}

// kółko elementu na pierścieniu: tło (zasłania pierścień), obwódka; stan 1 = czeka (akcent), 2 = załatwione (blado)
void Tiki::elementDnia(float x, float y, float r, bool wybrany, bool wTle, int stan, float a) {
  using K = warstwa::Kolor;
  const float aa = wTle ? 0.14f * a : a;
  const float rr = wybrany ? r * 1.3f : r;
  kolo(x, y, rr, 0, K::tlo, 1);
  if (stan == 2) return;
  kolo(x, y, rr - KRESKA / 2, KRESKA, wybrany || stan == 1 ? K::akcent : K::tusz, wybrany || stan == 1 ? aa : A_LINII * aa);
}

void Tiki::zbudujDzien(uint32_t ms, float a) {
  using K = warstwa::Kolor;
  char b[16];
  auto glowny = [&](const char* ik, float x, float y, float al) {
    kolo(x, y, R_PRZ - KRESKA / 2, KRESKA, K::akcent, al);
    ikona(ik, x, y, K::akcent, al);
  };
  if (scena_ == Scena::leki) {
    const float t = wyj((ms - zmiana_) / 900.0f);
    const float ra = (wiecejDnia_ ? 0.08f : trybDnia_ == TRYB_SKUPIENIE || trybDnia_ == TRYB_CZAS ? 0.45f : 1) * a;
    luk(CX, CY, R, 2, katW(0), katW(t), K::tusz, A_LINII * ra);
    const float uT = uMin(teraz_);
    if (uT > 0.002f) luk(CX, CY, R, 3.2f, katW(0), katW(uT * t), K::akcent, 0.9f * ra);
    float x, y;
    for (int h = 3; h <= 21; h += 3) { pkt(h * 60, R + 9, x, y); kolo(x, y, 1.4f, 0, K::tusz, A_CICHY * ra); }
    pkt(0, R + 16, x, y); ikona("ksiezyc", x, y, K::tusz, 0.4f * ra);
    pkt(1440, R + 16, x, y); ikona("ksiezyc", x, y, K::tusz, 0.4f * ra);
    pkt(720, R + 17, x, y); ikona("slonce", x, y, K::tusz, 0.4f * ra);
    pkt(teraz_, R, x, y);
    kolo(x, y, 7, 0, K::akcent, 0.3f * ra);
    kolo(x, y, 3.6f, 0, K::tusz, ra);
    if (!wiecejDnia_) {
      const bool wyb = trybDnia_ == TRYB_SKUPIENIE || trybDnia_ == TRYB_CZAS;
      const bool dodaj = trybDnia_ == TRYB_DODAJ;
      // pory leków
      for (int j = 0; j < 4; j++) {
        const Lek* lp[2] = {nullptr, nullptr};
        int n = 0;
        for (int i = 0; i < ileLekow_ && n < 2; i++) if (ma(leki_[i], j)) lp[n++] = &leki_[i];
        if (!n) continue;
        pkt(PORY[j].min, R, x, y);
        const bool ten = wyb && wybrany_ == j;
        const bool wTle = (wyb && !ten) || dodaj;
        const int stan = dawki_[j] == Dawka::czeka ? 1 : dawki_[j] == Dawka::przyjete || dawki_[j] == Dawka::pominiete ? 2 : 0;
        const float e = wpada_ == j ? wyj((ms - wpadaOd_) / (float)WPADA_MS) : 1;
        elementDnia(x, y, 19, ten, wTle, stan, a * e);
        const float ta = (wTle ? 0.14f : stan == 2 ? 0.34f : 1) * a * e;
        const float s = ten ? 1.3f : 1;
        if (n == 1) tabletka(*lp[0], x, y, s, ta);
        else { tabletka(*lp[0], x - 4 * s, y + 2 * s, s * 0.85f, ta); tabletka(*lp[1], x + 4 * s, y - 2 * s, s * 0.85f, ta); }
      }
      // zadania
      for (int i = 0; i < ileZad_; i++) {
        const Zadanie& z = zad_[i];
        pkt(z.min, R, x, y);
        const bool ten = wyb && wybrany_ == 10 + i;
        const bool wTle = (wyb && !ten) || dodaj;
        const float e = wpada_ == 10 + i ? wyj((ms - wpadaOd_) / (float)WPADA_MS) : 1;
        const float yy = y - (1 - e) * 40;
        const int stan = z.zrobione ? 2 : 0;
        elementDnia(x, yy, 15, ten, wTle, stan, a * e);
        ikona(z.ik, x, yy, ten ? K::akcent : K::tusz, (wTle ? 0.14f : z.zrobione ? 0.34f : 1) * a * e);
      }
      // nowe zadanie i godziny do wyboru
      if (trybDnia_ == TRYB_CZAS) {
        for (int g : GODZINY) {
          if (g == noweMin_) continue;
          pkt(g, R, x, y);
          kolo(x, y, 4.5f, KRESKA, K::akcent, a);
        }
        pkt(noweMin_, R, x, y);
        elementDnia(x, y, 15, true, false, 0, a);
        ikona(TYPY[noweIk_][0], x, y, K::akcent, a);
      }
    }
    // skupienie: komora i godzina (pora) albo ikona i godzina (zadanie)
    if (!wiecejDnia_ && (trybDnia_ == TRYB_SKUPIENIE || trybDnia_ == TRYB_CZAS) && wybrany_ >= 0) {
      const float s = wyj((ms - wpadaOd_) / 320.0f) * a;
      int min = noweMin_;
      if (wybrany_ < 4) {
        min = PORY[wybrany_].min;
        kolo(80, 232, 13, 2, K::akcent, s);
        snprintf(b, sizeof(b), "%d", PORY[wybrany_].komora);
        napis(b, 80, 232, false, K::akcent, s);
      } else if (wybrany_ >= 10 && wybrany_ < 10 + ileZad_) {
        min = zad_[wybrany_ - 10].min;
        ikona(zad_[wybrany_ - 10].ik, 82, 232, K::akcent, s);
      } else {
        ikona(TYPY[noweIk_][0], 82, 232, K::akcent, s);
      }
      godz(min, b, sizeof(b));
      napis(b, 136, 232, true, K::tusz, s);
    }
    // rząd przycisków
    if (trybDnia_ == TRYB_ZWYKLY) {
      glowny("plus", rzad(0, 4), DOL, a);
      przycisk("kalendarz", rzad(1, 4), DOL, false, a);
      przycisk("kapsula", rzad(2, 4), DOL, false, a);
      przycisk("wiecej", rzad(3, 4), DOL, wiecejDnia_, a);
      if (wiecejDnia_) {
        static const char* const IK[4] = {"dzwonek", "slonce", "zegar", "ksiezyc"};
        for (int i = 0; i < 4; i++) przycisk(IK[i], rzad(i, 4), 236, przelaczniki_[2][i], a);
      }
    } else if (trybDnia_ == TRYB_SKUPIENIE) {
      const bool zalatwione = wybrany_ < 4 && (dawki_[wybrany_] == Dawka::przyjete || dawki_[wybrany_] == Dawka::pominiete);
      const float al = zalatwione ? 0.25f * a : a;
      glowny("ptaszek", rzad(0, 3), DOL, al);
      przycisk("zegar", rzad(1, 3), DOL, false, al);
      przycisk("krzyzyk", rzad(2, 3), DOL, false, al);
    } else if (trybDnia_ == TRYB_DODAJ) {
      glowny("mikrofon", rzad(0, 4), DOL, a);
      for (int i = 0; i < 3; i++) przycisk(TYPY[i][0], rzad(i + 1, 4), DOL, false, a);
    } else {
      glowny("ptaszek", 92, DOL, a);
      przycisk("krzyzyk", 148, DOL, false, a);
    }
  } else if (scena_ == Scena::tydzien) {
    const float X0 = 42, DX = 26;
    for (int i = 0; i < 7; i++) napis(DNI_LIT[i], X0 + i * DX, 117, false, K::tusz, A_CICHY * a);
    for (int j = 0; j < 4; j++) ikona(PORY[j].ik, 17, 132 + j * 23, K::tusz, A_CICHY * a);
    for (int i = 0; i < 7; i++) {
      bool pusta = false, pelna = false, cala = true;
      for (int j = 0; j < 4; j++) {
        bool jest = false;
        for (int l = 0; l < ileLekow_; l++) jest |= ma(leki_[l], j);
        if (!jest) continue;
        Kom s = tydz_[i][j];
        if (i == dzis_) s = dawki_[j] == Dawka::przyjete ? Kom::ok : dawki_[j] == Dawka::pominiete ? Kom::pominiete : dawki_[j] == Dawka::czeka ? Kom::czeka : Kom::pelna;
        const float x = X0 + i * DX, y = 132 + j * 23;
        const float e = wyj((ms - zmiana_ - i * 40 - j * 25) / 420.0f) * a;
        if (s == Kom::ok) kolo(x, y, 7, 0, K::tusz, e);
        else if (s == Kom::pominiete) kolo(x, y, 6.25f, KRESKA, K::nagr, e);
        else if (s == Kom::czeka) kolo(x, y, 6.25f, 2, K::akcent, e);
        else if (s == Kom::pelna) { kolo(x, y, 6.25f, KRESKA, K::akcent, e); kolo(x, y, 2, 0, K::akcent, e); }
        else kolo(x, y, 6.25f, KRESKA, K::tusz, A_LINII * e);
        pusta |= s == Kom::pusta;
        pelna |= s == Kom::pelna || s == Kom::czeka;
        cala &= s == Kom::ok || s == Kom::pominiete;
      }
      const float x = X0 + i * DX;
      if (pusta) kolo(x, 238, 7.25f, KRESKA, K::tusz, A_LINII * a);
      else if (pelna) kolo(x, 238, 8, 0, K::akcent, a);
      else if (cala) kolo(x, 238, 8, 0, K::tusz, A_LINII * a);
      if (i == dzis_) kolo(x, 253, 2, 0, K::tusz, a);
    }
    kolo(120, DOL, R_PRZ - KRESKA / 2, KRESKA, K::akcent, a);
    ikona("napelnij", 120, DOL, K::akcent, a);
  } else if (scena_ == Scena::apteczka) {
    for (int i = 0; i < ileLekow_; i++) {
      const float x = rzad(i, ileLekow_);
      const bool ten = i == lekWybrany_;
      const float e = wpada_ == 100 + i ? wyj((ms - wpadaOd_) / (float)WPADA_MS) : 1;
      tabletka(leki_[i], x, 154 - (1 - e) * 40, ten ? 2.1f : 1.6f, (ten ? 1 : 0.5f) * a * e);
      if (leki_[i].ile > 1) tabletka(leki_[i], x + 12, 166, 1.0f, (ten ? 1 : 0.5f) * a * e);
      if (ten) kolo(x, 180, 2, 0, K::akcent, a);
    }
    const Lek& l = leki_[lekWybrany_];
    for (int j = 0; j < 4; j++) przycisk(PORY[j].ik, rzad(j, 4), 220, ma(l, j), a);
    glowny("mikrofon", rzad(0, 3), DOL, a);
    przycisk("tabletki", rzad(1, 3), DOL, false, a);
    snprintf(b, sizeof(b), "×%d", l.ile);
    napis(b, rzad(1, 3) + 20, DOL + 18, false, K::tusz, A_CICHY * a);
    przycisk("kosz", rzad(2, 3), DOL, false, ileLekow_ > 1 ? a : 0.25f * a);
  } else if (scena_ == Scena::napelnij) {
    for (int i = 0; i < 7; i++) {
      int k = -1;
      for (int d = 0; d < napIle_; d++) if (napDni_[d] == i) k = d;
      const float x = 42 + i * 26, y = 118;
      if (k < 0) kolo(x, y, 4, 0, i <= dzis_ ? K::tusz : K::akcent, i <= dzis_ ? A_LINII * a : a);
      else if (k < napI_ || napFaza_ == 2) kolo(x, y, 4, 0, K::akcent, a);
      else if (k == napI_) kolo(x, y, 5.5f, KRESKA, K::akcent, a);
      else kolo(x, y, 3.25f, KRESKA, K::tusz, A_LINII * a);
    }
    if (napFaza_ == 2) {
      kolo(120, 180, 30, 0, K::akcent, a);
      ikona("ptaszek", 120, 180, K::tlo, a);
    } else {
      const float e = wyj((ms - napZmiana_) / 420.0f);
      for (int n = 1; n <= 4; n++) {
        bool pusta = true;
        for (int i = 0; i < ileLekow_; i++) pusta &= !ma(leki_[i], n - 1);
        const float x = rzad(n - 1, 4), y = 176;
        const bool ok = napFaza_ == 1 || n < napKomora_;
        if (pusta) kolo(x, y, 16.25f, KRESKA, K::tusz, 0.15f * a);
        else if (ok) { kolo(x, y, 17, 0, K::akcent, a); ikona("ptaszek", x, y, K::tlo, a); }
        else if (n == napKomora_) { kolo(x, y, 17, 0, K::akcent, 0.22f * a * e); kolo(x, y, 16, 2, K::akcent, a); }
        else kolo(x, y, 16.25f, KRESKA, K::tusz, A_LINII * a);
      }
      napis(DNI_KR[napDni_[napI_]], 120, 212, false, K::tusz, A_CICHY * a);
      if (napFaza_ == 0) {
        float x = 120 - 0;
        int ile = 0;
        for (int i = 0; i < ileLekow_; i++) if (ma(leki_[i], napKomora_ - 1)) ile += leki_[i].ile;
        x = 120 - (ile - 1) * 15;
        for (int i = 0; i < ileLekow_; i++)
          if (ma(leki_[i], napKomora_ - 1))
            for (int k = 0; k < leki_[i].ile; k++) { tabletka(leki_[i], x, 246, 1.2f, a * e); x += 30; }
        if (!ile) ikona("krzyzyk", 120, 246, K::tusz, A_CICHY * a);
      } else {
        ikona("kapsula", 96, 246, K::akcent, a);
        ikona("strzalka", 120, 246, K::akcent, a);
        ikona("kapsula", 144, 246, K::akcent, a);
      }
    }
    if (napFaza_ == 2) { kolo(120, DOL, R_PRZ, 0, K::akcent, a); ikona("dalej", 120, DOL, K::tlo, a); }
    else glowny("dalej", 120, DOL, a);
  }
}

// ---------- dotyk ----------
bool Tiki::puscDzien(int x, int y, uint32_t ms) {
  auto naPrz = [&](float px, float py) { return odl(x, y, px, py) < R_PRZ + 6; };
  if (scena_ == Scena::leki) {
    if (trybDnia_ == TRYB_ZWYKLY) {
      if (naPrz(rzad(0, 4), DOL)) { trybDnia_ = TRYB_DODAJ; wiecejDnia_ = false; slowo("co?", ms, 5000); return true; }
      if (naPrz(rzad(1, 4), DOL)) { otworzScene(Scena::tydzien, ms); return true; }
      if (naPrz(rzad(2, 4), DOL)) { if (lekWybrany_ >= ileLekow_) lekWybrany_ = 0; otworzScene(Scena::apteczka, ms); return true; }
      if (naPrz(rzad(3, 4), DOL)) { wiecejDnia_ = !wiecejDnia_; slowo(wiecejDnia_ ? "więcej" : "mniej", ms); return true; }
      if (wiecejDnia_) {
        static const char* const N[4] = {"przypominaj", "światło komory", "mocniej po", "drzemka"};
        for (int i = 0; i < 4; i++)
          if (naPrz(rzad(i, 4), 236)) { przelaczniki_[2][i] = !przelaczniki_[2][i]; slowo(N[i], ms); if (i == 1 && przelaczniki_[2][1]) zapalKomore(2); return true; }
        return true;
      }
    }
    if (trybDnia_ == TRYB_ZWYKLY || trybDnia_ == TRYB_SKUPIENIE) {
      // element pod palcem
      float px, py;
      for (int j = 0; j < 4; j++) {
        bool jest = false;
        for (int i = 0; i < ileLekow_; i++) jest |= ma(leki_[i], j);
        if (!jest) continue;
        pkt(PORY[j].min, R, px, py);
        if (odl(x, y, px, py) < 24) {
          trybDnia_ = TRYB_SKUPIENIE; wybrany_ = j; wpadaOd_ = ms;
          for (int i = 0; i < ileLekow_; i++) if (ma(leki_[i], j)) { slowo(leki_[i].nazwa, ms); break; }
          zapalKomore(PORY[j].komora);
          return true;
        }
      }
      for (int i = 0; i < ileZad_; i++) {
        pkt(zad_[i].min, R, px, py);
        if (odl(x, y, px, py) < 20) { trybDnia_ = TRYB_SKUPIENIE; wybrany_ = 10 + i; wpadaOd_ = ms; slowo(zad_[i].nazwa, ms); return true; }
      }
    }
    if (trybDnia_ == TRYB_SKUPIENIE) {
      const int i = wybrany_ - 10;
      if (naPrz(rzad(0, 3), DOL)) {  // zrobione
        if (wybrany_ < 4) { if (dawki_[wybrany_] == Dawka::przyjete || dawki_[wybrany_] == Dawka::pominiete) return true; dawki_[wybrany_] = Dawka::przyjete; zapalKomore(0); }
        else if (i >= 0 && i < ileZad_) zad_[i].zrobione = true;
        slowo("zrobione", ms);
        trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1;
        return true;
      }
      if (naPrz(rzad(1, 3), DOL)) {  // później
        if (wybrany_ < 4) {
          if (dawki_[wybrany_] != Dawka::przyjete && dawki_[wybrany_] != Dawka::pominiete) {
            dawki_[wybrany_] = Dawka::pozniej; zapalKomore(0); slowo("+30 min", ms);
            if (teraz_ + ODLOZ_MIN < 1440) odlozone_[wybrany_] = (int16_t)(teraz_ + ODLOZ_MIN);
          }
        }
        else if (i >= 0 && i < ileZad_ && zad_[i].min < 1410) { zad_[i].min += 60; zad_[i].zrobione = false; slowo("+1 h", ms); }
        return true;
      }
      if (naPrz(rzad(2, 3), DOL)) {  // pomiń / usuń zadanie
        if (wybrany_ < 4) { if (dawki_[wybrany_] == Dawka::przyjete) return true; dawki_[wybrany_] = Dawka::pominiete; zapalKomore(0); slowo("pominięte", ms); }
        else if (i >= 0 && i < ileZad_) { for (int k = i; k < ileZad_ - 1; k++) zad_[k] = zad_[k + 1]; ileZad_--; slowo("usunięte", ms); }
        trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1;
        return true;
      }
      return true;
    }
    if (trybDnia_ == TRYB_DODAJ) {
      if (naPrz(rzad(0, 4), DOL)) {  // głosem: impuls PTT do pieska + zdanie z prototypu
        trybDnia_ = TRYB_ZWYKLY;
        glosCo_ = 1; glosOd_ = ms; mow_ = true;
        slowo("słucham", ms, GLOS_SLUCHA_MS);
        return true;
      }
      for (int k = 0; k < 3; k++)
        if (naPrz(rzad(k + 1, 4), DOL)) {
          noweIk_ = k;
          noweMin_ = GODZINY[2];
          for (int g : GODZINY) if (g >= teraz_ + 60) { noweMin_ = g; break; }
          trybDnia_ = TRYB_CZAS; wybrany_ = NOWE; wpadaOd_ = ms;
          slowo("kiedy?", ms);
          return true;
        }
      return true;
    }
    if (trybDnia_ == TRYB_CZAS) {
      float px, py;
      for (int g : GODZINY) { pkt(g, R, px, py); if (odl(x, y, px, py) < 18) { noweMin_ = g; return true; } }
      if (naPrz(92, DOL)) {  // zapisz (jedno miejsce na zadanie dodane palcem)
        int k = -1;
        for (int i = 0; i < ileZad_; i++) if (!strcmp(zad_[i].nazwa, TYPY[noweIk_][1])) k = i;
        if (k < 0 && ileZad_ < 5) k = ileZad_++;
        if (k >= 0) {
          snprintf(zad_[k].ik, sizeof(zad_[k].ik), "%s", TYPY[noweIk_][0]);
          snprintf(zad_[k].nazwa, sizeof(zad_[k].nazwa), "%s", TYPY[noweIk_][1]);
          zad_[k].min = noweMin_; zad_[k].zrobione = false;
          wpada_ = 10 + k; wpadaOd_ = ms;
        }
        slowo("zapisane", ms);
        trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1;
        return true;
      }
      if (naPrz(148, DOL)) { trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1; return true; }
      return true;
    }
    return true;
  }
  if (scena_ == Scena::tydzien) {
    if (naPrz(120, DOL)) {  // napełnij: dni po dzisiejszym z pustą kapsułą
      napIle_ = 0;
      for (int d = dzis_ + 1; d < 7; d++) {
        bool pusta = false;
        for (int j = 0; j < 4; j++) pusta |= tydz_[d][j] == Kom::pusta;
        if (pusta) napDni_[napIle_++] = d;
      }
      if (!napIle_) { slowo("pełne", ms); return true; }
      napI_ = 0; napKomora_ = 1; napFaza_ = 0; napZmiana_ = ms;
      zapalKomore(1);
      otworzScene(Scena::napelnij, ms);
      return true;
    }
    for (int i = 0; i < 7; i++) if (fabsf(x - (42.0f + i * 26)) < 12 && y > 96 && y < 256) { slowo(DNI[i], ms); return true; }
    return true;
  }
  if (scena_ == Scena::apteczka) {
    for (int i = 0; i < ileLekow_; i++) if (odl(x, y, rzad(i, ileLekow_), 154) < 24) { lekWybrany_ = i; slowo(leki_[i].nazwa, ms); for (int j = 0; j < 4; j++) if (ma(leki_[i], j)) { zapalKomore(PORY[j].komora); break; } return true; }
    Lek& l = leki_[lekWybrany_];
    for (int j = 0; j < 4; j++)
      if (naPrz(rzad(j, 4), 220)) {
        if (ma(l, j) && __builtin_popcount(l.pory) == 1) { slowo("zostaw jedną", ms); return true; }
        l.pory ^= 1 << j;
        slowo(PORY[j].slowo, ms);
        zapalKomore(PORY[j].komora);
        return true;
      }
    if (naPrz(rzad(0, 3), DOL)) { glosCo_ = 2; glosOd_ = ms; mow_ = true; slowo("słucham", ms, GLOS_SLUCHA_MS); return true; }
    if (naPrz(rzad(1, 3), DOL)) { l.ile = l.ile == 1 ? 2 : 1; slowo(l.ile == 1 ? "×1" : "×2", ms); return true; }
    if (naPrz(rzad(2, 3), DOL)) {
      if (ileLekow_ <= 1) { slowo("zostaw jeden", ms); return true; }
      for (int k = lekWybrany_; k < ileLekow_ - 1; k++) leki_[k] = leki_[k + 1];
      ileLekow_--;
      if (lekWybrany_ >= ileLekow_) lekWybrany_ = ileLekow_ - 1;
      slowo("usunięty", ms);
      return true;
    }
    return true;
  }
  if (scena_ == Scena::napelnij) {
    if (!naPrz(120, DOL)) return true;
    if (napFaza_ == 0) {
      if (++napKomora_ > 4) { napFaza_ = 1; zapalKomore(0); slowo("gotowa", ms); }
      else zapalKomore(napKomora_);
    } else if (napFaza_ == 1) {
      const int d = napDni_[napI_];
      for (int j = 0; j < 4; j++) if (tydz_[d][j] == Kom::pusta) tydz_[d][j] = Kom::pelna;
      if (++napI_ < napIle_) { napFaza_ = 0; napKomora_ = 1; zapalKomore(1); slowo(DNI[napDni_[napI_]], ms); }
      else { napI_ = napIle_ - 1; napFaza_ = 2; zapalKomore(0); slowo("tydzień gotowy", ms); }
    } else {
      otworzScene(Scena::tydzien, ms);
    }
    napZmiana_ = ms;
    return true;
  }
  return false;
}

bool Tiki::wsteczDzien(uint32_t ms) {
  (void)ms;
  if (scena_ == Scena::leki && (trybDnia_ != TRYB_ZWYKLY || wiecejDnia_)) {
    trybDnia_ = TRYB_ZWYKLY; wybrany_ = -1; wiecejDnia_ = false;
    return true;
  }
  if (scena_ == Scena::napelnij) zapalKomore(0);
  return false;
}

// polecenie dla pieska: powiedz przypomnienie (na głos, gdy nie rozmawia; zawsze dźwięk i pasek)
void Tiki::przypomnienie(const char* fmt, const char* co) {
  snprintf(przypomnienie_, sizeof(przypomnienie_), fmt, co);
  przypomnij_ = true;
}

// co klatkę: czekanie na wynik głosu (przychodzi z pieska jako dodajLek / dodajZadanie) i przypomnienia o godzinie
void Tiki::klatkaDzien(uint32_t ms) {
  if (glosCo_ && ms - glosOd_ > GLOS_SLUCHA_MS && ms - glosOd_ <= GLOS_CZEKA_MS && strcmp(slowo_, "…")) slowo("…", ms, GLOS_CZEKA_MS);
  if (glosCo_ && ms - glosOd_ > GLOS_CZEKA_MS) { glosCo_ = 0; slowo("", ms); }
  if (!czasZSieci_ || teraz_ == ostatniaMinuta_) return;
  ostatniaMinuta_ = teraz_;
  // pora leku (albo koniec „później”): dawka czeka, komora świeci, scena dnia ze skupieniem na tej porze
  for (int j = 0; j < 4; j++) {
    const Lek* pierwszy = nullptr;
    for (int i = 0; i < ileLekow_; i++) if (ma(leki_[i], j) && !pierwszy) pierwszy = &leki_[i];
    const bool pora = teraz_ == PORY[j].min || teraz_ == odlozone_[j];
    if (pierwszy && pora && dawki_[j] == Dawka::pozniej) {
      dawki_[j] = Dawka::czeka;
      odlozone_[j] = -1;
      otworzScene(Scena::leki, ms);
      trybDnia_ = TRYB_SKUPIENIE; wybrany_ = j; wpadaOd_ = ms;
      zapalKomore(PORY[j].komora);
      slowo("czas na lek", ms, 6000);
      przypomnienie("czas na lek: %s", pierwszy->nazwa);
      return;
    }
  }
  for (int i = 0; i < ileZad_; i++)
    if (!zad_[i].zrobione && teraz_ == zad_[i].min) {
      otworzScene(Scena::leki, ms);
      trybDnia_ = TRYB_SKUPIENIE; wybrany_ = 10 + i; wpadaOd_ = ms;
      slowo(zad_[i].nazwa, ms, 6000);
      przypomnienie("przypomnienie: %s", zad_[i].nazwa);
      return;
    }
}

}  // namespace ui
