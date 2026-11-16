// ekran_rgb.cpp – zob. ekran_rgb.h. Liczby i kolejność rysowania jak rysujEkran() i wskazniki() w rysuj.js.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")  // rysowanie piksel po pikselu: szybkość ważniejsza niż rozmiar
#endif
#include "ekran_rgb.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ikony.gen.h"
#include "teksty.h"

// U8g2: na płytce z biblioteki Arduino (src/clib), na hoście z katalogu clib w ścieżce kompilatora
#if __has_include("clib/u8g2.h")
#include "clib/u8g2.h"
#else
#include "u8g2.h"
#endif

namespace ekran_rgb {

namespace {

// jak rysuj.js: k = W/2 * 0.94, alfa = 0.28 + 0.72 * jasnosc, minimalna kreska 1 px
constexpr float SKALA_TWARZY = 0.94f;
constexpr float ALFA_MIN = 0.28f;
constexpr float ALFA_JASNOSC = 0.72f;
constexpr float KRESKA_MIN = 1.0f;
constexpr float PROG_KRYCIA = 0.01f;
constexpr float ZAPAS_AA = 1.5f;
constexpr float BLYSK_KRYCIE = 0.8f;
constexpr float DALEKO = 1e9f;
// wskaźniki (ułamki szerokości ekranu W, jak w wskazniki())
constexpr float W_CZCIONKA = 0.045f;
constexpr float W_RAMKA_MARGINES = 0.018f;
constexpr float W_RAMKA_PROMIEN = 0.07f;
constexpr float W_RAMKA_GRUBOSC = 0.008f;
constexpr float RAMKA_GRUBOSC_MIN = 2.0f;
constexpr float W_KROPKA_X = 0.085f, W_KROPKA_Y = 0.09f, W_KROPKA_R = 0.02f;
constexpr float W_NAPIS_X = 0.125f, W_NAPIS_Y = 0.092f, W_PRAWY_MARGINES = 0.07f;
constexpr float ODSTEP_WIERSZY = 1.35f;
constexpr float MIGANIE = 4.0f, MIGANIE_SR = 0.55f, MIGANIE_AMPL = 0.45f;
constexpr float STOPNIE_KROPKI = 64.0f;  // krycie kropki w stopniach: każda zmiana stopnia odświeża kropkę
constexpr int MAKS_SZEROKOSC = 480;
constexpr int MAKS_PRZECIEC = 2 * twarz::N;

constexpr Rgb hex(uint32_t v) { return Rgb{float((v >> 16) & 255), float((v >> 8) & 255), float(v & 255)}; }
constexpr Rgb BIALY = hex(0xffffff);

inline float ogranicz(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

inline void mieszaj(Rgb& c, const Rgb& k, float a) {
  c.r += (k.r - c.r) * a;
  c.g += (k.g - c.g) * a;
  c.b += (k.b - c.b) * a;
}

inline uint16_t rgb565(const Rgb& c, bool zamien) {
  const int r = (int)(ogranicz(c.r, 0, 255) * (31.0f / 255.0f) + 0.5f);
  const int g = (int)(ogranicz(c.g, 0, 255) * (63.0f / 255.0f) + 0.5f);
  const int b = (int)(ogranicz(c.b, 0, 255) * (31.0f / 255.0f) + 0.5f);
  const uint16_t v = (uint16_t)((r << 11) | (g << 5) | b);
  return zamien ? (uint16_t)((v >> 8) | (v << 8)) : v;
}

Prostokat suma(const Prostokat& a, const Prostokat& b) {
  if (a.pusty()) return b;
  if (b.pusty()) return a;
  return {a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
}

Prostokat przytnij(const Prostokat& r, int w, int h) {
  Prostokat p{r.x0 < 0 ? 0 : r.x0, r.y0 < 0 ? 0 : r.y0, r.x1 > w ? w : r.x1, r.y1 > h ? h : r.y1};
  return p.pusty() ? Prostokat{} : p;
}


// --- tekst: glify U8g2 (te same czcionki co OLED, z polskimi znakami) ---
u8g2_t& tekstowa() {
  static u8g2_t u8;
  static bool gotowa = false;
  if (!gotowa) {
    u8g2_Setup_ssd1306_128x64_noname_f(&u8, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb);
    u8g2_InitDisplay(&u8);
    u8g2_SetFontMode(&u8, 1);
    gotowa = true;
  }
  return u8;
}

void zlozNapis(Napis& n, const char* tekst, float x, float ySrodek, bool doPrawej, const Rgb& kolor, float alfa, int rozmiar = 0) {
  u8g2_t& u8 = tekstowa();
  u8g2_SetFont(&u8, rozmiar == 2 ? u8g2_font_helvR12_te : rozmiar == 1 ? u8g2_font_helvR10_te : u8g2_font_helvR08_te);
  u8g2_SetFontPosTop(&u8);
  snprintf(n.tekst, sizeof(n.tekst), "%s", tekst);
  int w = u8g2_GetUTF8Width(&u8, n.tekst);
  w = w > NAPIS_MAKS_W ? NAPIS_MAKS_W : w;
  int h = u8g2_GetAscent(&u8) - u8g2_GetDescent(&u8) + 1;
  h = h > NAPIS_MAKS_H ? NAPIS_MAKS_H : h;
  u8g2_ClearBuffer(&u8);
  u8g2_DrawUTF8(&u8, 0, 0, n.tekst);
  const uint8_t* b = u8g2_GetBufferPtr(&u8);
  memset(n.bity, 0, sizeof(n.bity));
  for (int y = 0; y < h; y++)
    for (int px = 0; px < w; px++)
      if ((b[(y / 8) * 128 + px] >> (y % 8)) & 1) n.bity[y][px / 8] |= (uint8_t)(1u << (px % 8));
  n.w = w;
  n.h = h;
  n.x = (int)lroundf(doPrawej ? x - w : x);
  n.y = (int)lroundf(ySrodek - h / 2.0f);
  n.kolor = kolor;
  n.alfa = alfa;
}

bool takieSame(const Wskazniki& a, const Wskazniki& b) {
  if (a.nagrywanie != b.nagrywanie || a.liczbaNapisow != b.liczbaNapisow) return false;
  if (a.nagrywanie && a.alfaKropki != b.alfaKropki) return false;
  for (int i = 0; i < a.liczbaNapisow; i++) {
    const Napis& p = a.napisy[i];
    const Napis& q = b.napisy[i];
    if (strcmp(p.tekst, q.tekst) != 0 || p.x != q.x || p.y != q.y || p.alfa != q.alfa || p.kolor.r != q.kolor.r) return false;
  }
  return true;
}


}  // namespace

const Motyw CIEMNY{hex(0x080808), hex(0xf0ede8), hex(0xb8a0d6), hex(0xff5a4e), 0.55f};
const Motyw JASNY{hex(0xffffff), hex(0x1a1a1a), hex(0x7b5ea7), hex(0xe5372b), 0.5f};

Ekran::Ekran(const Ustawienia& u, const Motyw& m) : u_(u), m_(m) {
  if (u_.w > MAKS_SZEROKOSC) u_.w = MAKS_SZEROKOSC;
}

void Ekran::ustawMotyw(const Motyw& m) {
  m_ = m;
  wszystko_ = true;
}

void Ekran::ustawTwarz(float cx, float cy, float k) {
  twCx_ = cx;
  twCy_ = cy;
  twK_ = k;
}

Prostokat Ekran::ramkaWarstwy() const {
  Prostokat r;
  for (int i = 0; i < warstwaIle_; i++) r = suma(r, ramkiWarstwy_[i]);
  return r;
}

void Ekran::ustawWarstwe(const warstwa::Warstwa& w) {
  if (warstwa_ == &w && w.wersja == warstwaWersja_ && w.ile == warstwaIle_) return;
  const Prostokat stara = ramkaWarstwy();
  warstwa_ = &w;
  warstwaIle_ = w.ile;
  warstwaWersja_ = w.wersja;
  int napisow = 0;
  for (int i = 0; i < warstwaIle_; i++) {
    slotNapisu_[i] = -1;
    const warstwa::Element& e = w.e[i];
    Prostokat r;
    switch (e.rodzaj) {
      case warstwa::Rodzaj::kolo:
      case warstwa::Rodzaj::luk: {
        const float z = e.promien + e.grubosc / 2 + 1.5f;
        r = {(int)floorf(e.x - z), (int)floorf(e.y - z), (int)ceilf(e.x + z) + 1, (int)ceilf(e.y + z) + 1};
        break;
      }
      case warstwa::Rodzaj::ikona: {
        const int x = (int)lroundf(e.x), y = (int)lroundf(e.y);
        r = {x, y, x + ikony::ROZMIAR, y + ikony::ROZMIAR};
        break;
      }
      case warstwa::Rodzaj::napis: {
        if (napisow >= MAKS_NAPISOW_WARSTWY) { r = {0, 0, 0, 0}; break; }
        slotNapisu_[i] = (int8_t)napisow;
        Napis& n = napisyWarstwy_[napisow++];
        zlozNapis(n, e.tekst, e.x, e.y, false, BIALY, e.alfa, e.duzy ? 2 : 1);
        n.x -= n.w / 2;  // wyśrodkowany
        r = {n.x, n.y, n.x + n.w, n.y + n.h};
        break;
      }
    }
    ramkiWarstwy_[i] = przytnij(r, u_.w, u_.h);
  }
  brudnaWarstwa_ = suma(brudnaWarstwa_, suma(stara, ramkaWarstwy()));
}

void Ekran::przygotujKsztalty(const twarz::Poza& poza) {
  const float k = twK_ > 0 ? twK_ : u_.w / 2.0f * SKALA_TWARZY;
  const float cx = twCx_ >= 0 ? twCx_ : u_.w / 2.0f, cy = twCy_ >= 0 ? twCy_ : u_.h / 2.0f;
  const float alfa = ALFA_MIN + ALFA_JASNOSC * poza.jasnosc;
  liczba_ = 0;
  auto dodaj = [&](const twarz::Cecha& c, const Rgb& kolor, float a) {
    if (a <= PROG_KRYCIA || liczba_ >= MAKS_KSZTALTOW) return;
    Ksztalt& s = ksztalty_[liczba_++];
    float x0 = DALEKO, y0 = DALEKO, x1 = -DALEKO, y1 = -DALEKO;
    for (int i = 0; i < twarz::N; i++) {
      s.x[i] = cx + c.pkt[i * 2] * k;
      s.y[i] = cy + c.pkt[i * 2 + 1] * k;
      x0 = fminf(x0, s.x[i]); x1 = fmaxf(x1, s.x[i]);
      y0 = fminf(y0, s.y[i]); y1 = fmaxf(y1, s.y[i]);
    }
    const float kreska = c.szer * k;
    s.pol = (kreska > KRESKA_MIN ? kreska : KRESKA_MIN) / 2;
    s.aKreski = a;
    s.aWypel = c.wyp > PROG_KRYCIA ? a * (c.wyp < 1 ? c.wyp : 1) : 0;
    s.kolor = kolor;
    const float z = s.pol + ZAPAS_AA;
    s.ramka = przytnij({(int)floorf(x0 - z), (int)floorf(y0 - z), (int)ceilf(x1 + z) + 1, (int)ceilf(y1 + z) + 1}, u_.w, u_.h);
    for (int i = 0; i < twarz::N; i++) {
      s.qx[i] = (int32_t)lroundf(s.x[i] * 16);
      s.qy[i] = (int32_t)lroundf(s.y[i] * 16);
    }
    s.zasiegQ = (int32_t)ceilf((s.pol + 1.0f) * 16);
    s.polQ = (int32_t)lroundf(s.pol * 16);
  };
  dodaj(poza.oczy[0], m_.tusz, alfa);
  dodaj(poza.oczy[1], m_.tusz, alfa);
  dodaj(poza.usta, m_.tusz, alfa);
  for (int i = 0; i < poza.liczbaDodatkow; i++) {
    const twarz::Cecha& d = poza.dodatki[i];
    dodaj(d, d.akcent ? m_.akcent : m_.tusz, alfa * d.a);
  }
}

void Ekran::przygotujWskazniki(const maszyna::Widok& w, double czas, bool ograniczony) {
  const maszyna::Status& s = w.status;
  const float W = (float)u_.w;
  const float f = roundf(W * W_CZCIONKA);
  Wskazniki& wk = wsk_;
  wk.nagrywanie = s.nagrywanie;
  wk.liczbaNapisow = 0;
  char t[NAPIS_DL];
  if (s.nagrywanie) {
    const float a = ograniczony ? 1.0f : MIGANIE_SR + MIGANIE_AMPL * sinf((float)czas * MIGANIE);
    wk.alfaKropki = roundf(a * STOPNIE_KROPKI) / STOPNIE_KROPKI;
    char czasTxt[16];
    teksty::czasNagrania(s.sekundyNagrania, czasTxt, sizeof(czasTxt));
    snprintf(t, sizeof(t), "nagrywam %s", czasTxt);
    zlozNapis(wk.napisy[wk.liczbaNapisow++], t, W * W_NAPIS_X, W * W_NAPIS_Y, false, m_.nagr, 1);
  }
  const float xp = W - W * W_PRAWY_MARGINES;
  int i = 0;
  auto prawy = [&](const char* tekst, const Rgb& kolor, float alfa) {
    if (wk.liczbaNapisow >= MAKS_NAPISOW) return;
    zlozNapis(wk.napisy[wk.liczbaNapisow++], tekst, xp, W * W_NAPIS_Y + i * f * ODSTEP_WIERSZY, true, kolor, alfa);
    i++;
  };
  if (s.czeka > 0) {
    snprintf(t, sizeof(t), "czeka %d", s.czeka);
    prawy(t, m_.akcent, 1);
  }
  if (s.blad && w.wyraz != stany::WyrazId::blad) {
    snprintf(t, sizeof(t), "! %s", s.kodBledu);
    prawy(t, m_.tusz, 1);
  }
  if (s.offline && w.wyraz != stany::WyrazId::offline) prawy("bez sieci", m_.tusz, m_.cichy);
  if (s.ladowanie) {
    snprintf(t, sizeof(t), "ładuje %d%%", s.bateria);
    prawy(t, m_.tusz, m_.cichy);
  } else if (s.slabaBateria) {
    snprintf(t, sizeof(t), "%d%%", s.bateria);
    prawy(t, m_.tusz, m_.cichy);
  }
}

Prostokat Ekran::ramkaWskaznikow(const Wskazniki& wk) const {
  Prostokat r;
  const float W = (float)u_.w;
  if (wk.nagrywanie) {
    const float rk = W * W_KROPKA_R + ZAPAS_AA;
    r = suma(r, {(int)floorf(W * W_KROPKA_X - rk), (int)floorf(W * W_KROPKA_Y - rk), (int)ceilf(W * W_KROPKA_X + rk) + 1,
                 (int)ceilf(W * W_KROPKA_Y + rk) + 1});
  }
  for (int i = 0; i < wk.liczbaNapisow; i++) {
    const Napis& n = wk.napisy[i];
    r = suma(r, {n.x, n.y, n.x + n.w, n.y + n.h});
  }
  return r;
}

Prostokat Ekran::przygotuj(const twarz::Poza& poza, const maszyna::Widok& w, double czas, bool ograniczony) {
  liczbaPoprzednich_ = liczba_;
  for (int i = 0; i < liczba_; i++) poprzednie_[i] = ksztalty_[i].ramka;
  wskPoprz_ = wsk_;
  blyskPoprz_ = blysk_;
  przygotujKsztalty(poza);
  przygotujWskazniki(w, czas, ograniczony);
  blysk_ = poza.blysk > PROG_KRYCIA ? poza.blysk * BLYSK_KRYCIE : 0;
  const Prostokat calosc{0, 0, u_.w, u_.h};
  if (u_.pelnaKlatka || wszystko_ || blysk_ > 0 || blyskPoprz_ > 0 || wsk_.nagrywanie != wskPoprz_.nagrywanie) {
    wszystko_ = false;
    brudnaWarstwa_ = Prostokat{};
    return calosc;
  }
  Prostokat r;
  for (int i = 0; i < liczba_; i++) r = suma(r, ksztalty_[i].ramka);
  for (int i = 0; i < liczbaPoprzednich_; i++) r = suma(r, poprzednie_[i]);
  if (!takieSame(wsk_, wskPoprz_)) r = suma(r, suma(ramkaWskaznikow(wsk_), ramkaWskaznikow(wskPoprz_)));
  r = suma(r, brudnaWarstwa_);
  brudnaWarstwa_ = Prostokat{};
  return przytnij(r, u_.w, u_.h);
}

// Jeden wiersz kształtów: przecięcia linii skanowania (wypełnienie nonzero jak canvas) i odległość
// od łamanej (kreska z zaokrąglonymi łączeniami). Liczone są tylko odcinki blisko wiersza.
// Odległość liczona na liczbach całkowitych w 1/16 px (ESP32-C3 nie ma FPU; S3 też zyskuje),
// ułamki zostają tylko w mieszaniu kolorów na brzegach.
namespace {
constexpr int FP = 16;  // 1/16 piksela

inline uint32_t isqrt(uint32_t v) {
  uint32_t r = 0, bit = 1u << 30;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
    else r >>= 1;
    bit >>= 2;
  }
  return r;
}
}  // namespace

void Ekran::rysujWiersz(Rgb* wiersz, int y, int x0, int x1) const {
  const int32_t pyq = y * FP + FP / 2;
  for (int si = 0; si < liczba_; si++) {
    const Ksztalt& s = ksztalty_[si];
    if (y < s.ramka.y0 || y >= s.ramka.y1) continue;
    const int a0 = x0 > s.ramka.x0 ? x0 : s.ramka.x0;
    const int a1 = x1 < s.ramka.x1 ? x1 : s.ramka.x1;
    if (a0 >= a1) continue;
    const int32_t zasiegQ = s.zasiegQ;
    int bx0[twarz::N], bx1[twarz::N];
    int32_t ax[twarz::N], ay[twarz::N], dx[twarz::N], dy[twarz::N];
    int64_t den[twarz::N];
    int ileBlisko = 0;
    int32_t pcq[MAKS_PRZECIEC];
    int8_t pck[MAKS_PRZECIEC];
    int ilePc = 0;
    for (int i = 0; i < twarz::N; i++) {
      const int j = (i + 1) % twarz::N;
      const int32_t ya = s.qy[i], yb = s.qy[j], xa = s.qx[i], xb = s.qx[j];
      const int32_t ymin = ya < yb ? ya : yb, ymax = ya < yb ? yb : ya;
      if (pyq >= ymin - zasiegQ && pyq <= ymax + zasiegQ) {
        const int b = ileBlisko++;
        const int32_t xmin = xa < xb ? xa : xb, xmax = xa < xb ? xb : xa;
        bx0[b] = ((xmin - zasiegQ - FP / 2) >> 4) - 1;
        bx1[b] = ((xmax + zasiegQ - FP / 2) >> 4) + 1;
        ax[b] = xa;
        ay[b] = ya;
        dx[b] = xb - xa;
        dy[b] = yb - ya;
        den[b] = (int64_t)dx[b] * dx[b] + (int64_t)dy[b] * dy[b];
      }
      if ((ya <= pyq && yb > pyq) || (yb <= pyq && ya > pyq)) {
        const int32_t px = xa + (int32_t)((int64_t)(pyq - ya) * (xb - xa) / (yb - ya));
        const int8_t kier = yb > ya ? 1 : -1;
        int k = ilePc++;
        while (k > 0 && pcq[k - 1] > px) { pcq[k] = pcq[k - 1]; pck[k] = pck[k - 1]; k--; }
        pcq[k] = px;
        pck[k] = kier;
      }
    }
    const int64_t lim2 = (int64_t)zasiegQ * zasiegQ;
    const int32_t polQ = s.polQ;
    // wnętrze wypełnienia na czystym tle: kolor liczony raz na wiersz
    Rgb wnetrze = m_.tlo;
    if (s.aWypel > 0) mieszaj(wnetrze, s.kolor, s.aWypel);
    int nawiniecie = 0, ci = 0;
    for (int x = a0; x < a1; x++) {
      const int32_t pxq = x * FP + FP / 2;
      while (ci < ilePc && pcq[ci] < pxq) nawiniecie += pck[ci++];
      int64_t d2 = INT64_MAX;
      for (int b = 0; b < ileBlisko; b++) {
        if (x < bx0[b] || x > bx1[b]) continue;
        const int32_t ux = pxq - ax[b], uy = pyq - ay[b];
        const int64_t num = (int64_t)ux * dx[b] + (int64_t)uy * dy[b];
        int64_t q;
        if (num <= 0 || den[b] == 0) {
          q = (int64_t)ux * ux + (int64_t)uy * uy;
        } else if (num >= den[b]) {
          const int32_t vx = ux - dx[b], vy = uy - dy[b];
          q = (int64_t)vx * vx + (int64_t)vy * vy;
        } else {
          const int64_t cr = (int64_t)ux * dy[b] - (int64_t)uy * dx[b];
          const int64_t cr2 = cr * cr;
          if (cr2 > lim2 * den[b]) continue;  // za daleko: bez dzielenia
          q = cr2 / den[b];
        }
        if (q < d2) d2 = q;
      }
      Rgb& c = wiersz[x - x0];
      if (d2 > lim2) {  // daleko od obrysu: tylko wnętrze wypełnienia
        if (s.aWypel > 0 && nawiniecie != 0) {
          if (memcmp(&c, &m_.tlo, sizeof(Rgb)) == 0) c = wnetrze;
          else mieszaj(c, s.kolor, s.aWypel);
        }
        continue;
      }
      const int32_t d = (int32_t)isqrt((uint32_t)d2);  // w 1/16 px
      if (s.aWypel > 0) {
        int32_t pok = nawiniecie != 0 ? FP / 2 + d : FP / 2 - d;
        pok = pok < 0 ? 0 : pok > FP ? FP : pok;
        if (pok > 0) mieszaj(c, s.kolor, s.aWypel * (pok * (1.0f / FP)));
      }
      int32_t kr = polQ + FP / 2 - d;
      kr = kr < 0 ? 0 : kr > FP ? FP : kr;
      if (kr > 0) mieszaj(c, s.kolor, s.aKreski * (kr * (1.0f / FP)));
    }
  }
}

// Elementy interfejsu w jednym wierszu: koła i łuki z wygładzaniem (odległość w 1/16 px), ikony z masek, napisy.
void Ekran::warstwaWWierszu(Rgb* wiersz, int y, int x0, int x1) const {
  const int32_t pyq = y * FP + FP / 2;
  for (int i = 0; i < warstwaIle_; i++) {
    const warstwa::Element& e = warstwa_->e[i];
    const Prostokat& rm = ramkiWarstwy_[i];
    if (y < rm.y0 || y >= rm.y1) continue;
    const int a0 = x0 > rm.x0 ? x0 : rm.x0, a1 = x1 < rm.x1 ? x1 : rm.x1;
    if (a0 >= a1) continue;
    static const Rgb PIASEK = {216, 198, 156};
    const Rgb& kolor = e.kolor == warstwa::Kolor::akcent ? m_.akcent : e.kolor == warstwa::Kolor::tlo ? m_.tlo
                     : e.kolor == warstwa::Kolor::nagr ? m_.nagr : e.kolor == warstwa::Kolor::piasek ? PIASEK : m_.tusz;
    switch (e.rodzaj) {
      case warstwa::Rodzaj::kolo:
      case warstwa::Rodzaj::luk: {
        const int32_t cxq = (int32_t)lroundf(e.x * FP), cyq = (int32_t)lroundf(e.y * FP);
        const int32_t rq = (int32_t)lroundf(e.promien * FP), polq = (int32_t)lroundf(e.grubosc * FP / 2);
        const int32_t dyq = pyq - cyq;
        const bool pelne = e.rodzaj == warstwa::Rodzaj::kolo && e.grubosc <= 0;
        // pierścień: piksele wyraźnie wewnątrz albo na zewnątrz odrzucane bez pierwiastka
        const int32_t wew = pelne ? 0 : rq - polq - FP, zew = (pelne ? rq : rq + polq) + FP;
        const int32_t wew2 = wew > 0 ? wew * wew : 0, zew2 = zew * zew;
        const int32_t pelne2 = pelne && rq > FP ? (rq - FP) * (rq - FP) : -1;
        for (int x = a0; x < a1; x++) {
          const int32_t dxq = x * FP + FP / 2 - cxq;
          const int32_t d2 = dxq * dxq + dyq * dyq;
          if (d2 > zew2 || d2 < wew2) continue;
          if (d2 < pelne2) { mieszaj(wiersz[x - x0], kolor, e.alfa); continue; }
          const int32_t d = (int32_t)isqrt((uint32_t)d2);
          int32_t pok;
          if (pelne) {
            pok = rq + FP / 2 - d;
          } else {
            const int32_t od = d > rq ? d - rq : rq - d;
            pok = polq + FP / 2 - od;
          }
          if (pok <= 0) continue;
          if (pok > FP) pok = FP;
          if (e.rodzaj == warstwa::Rodzaj::luk) {
            float kat = atan2f((float)dxq, (float)-dyq);
            if (kat < 0) kat += 6.2831853f;
            if (kat < e.kat0) kat += 6.2831853f;  // łuk może przechodzić przez górę (kat1 > 2π)
            if (kat > e.kat1) continue;
          }
          mieszaj(wiersz[x - x0], kolor, e.alfa * (pok * (1.0f / FP)));
        }
        break;
      }
      case warstwa::Rodzaj::ikona: {
        if (!e.maska) break;
        const int ix = (int)lroundf(e.x), iy = (int)lroundf(e.y);
        const uint8_t* m = e.maska + (y - iy) * ikony::ROZMIAR;
        for (int x = a0; x < a1; x++) {
          const uint8_t v = m[x - ix];
          if (v) mieszaj(wiersz[x - x0], kolor, e.alfa * (v * (1.0f / 255)));
        }
        break;
      }
      case warstwa::Rodzaj::napis: {
        if (slotNapisu_[i] < 0) break;
        const Napis& n = napisyWarstwy_[slotNapisu_[i]];
        const int ry = y - n.y;
        if (ry < 0 || ry >= n.h) break;
        for (int x = a0; x < a1; x++) {
          const int bx = x - n.x;
          if (bx >= 0 && bx < n.w && ((n.bity[ry][bx / 8] >> (bx % 8)) & 1)) mieszaj(wiersz[x - x0], kolor, e.alfa);
        }
        break;
      }
    }
  }
}

void Ekran::wskaznikiWWierszu(Rgb* wiersz, int y, int x0, int x1) const {
  const float W = (float)u_.w, H = (float)u_.h;
  const float py = y + 0.5f;
  if (wsk_.nagrywanie) {
    // ramka: zaokrąglony prostokąt (odległość ze znakiem), kreska grubości lw
    const float m = W * W_RAMKA_MARGINES, r = W * W_RAMKA_PROMIEN;
    const float lw = fmaxf(RAMKA_GRUBOSC_MIN, W * W_RAMKA_GRUBOSC), pol = lw / 2 + 0.5f;
    const float cx = W / 2, cy = H / 2, hx = W / 2 - m - r, hy = H / 2 - m - r;
    const float kx = W * W_KROPKA_X, ky = W * W_KROPKA_Y, kr = W * W_KROPKA_R;
    for (int x = x0; x < x1; x++) {
      const float px = x + 0.5f;
      const float qx = fabsf(px - cx) - hx, qy = fabsf(py - cy) - hy;
      const float zew = sqrtf(fmaxf(qx, 0) * fmaxf(qx, 0) + fmaxf(qy, 0) * fmaxf(qy, 0));
      const float d = fabsf(zew + fminf(fmaxf(qx, qy), 0) - r);
      if (d < pol) mieszaj(wiersz[x - x0], m_.nagr, ogranicz(pol - d, 0, 1));
      const float dk = sqrtf((px - kx) * (px - kx) + (py - ky) * (py - ky));
      if (dk < kr + 0.5f) mieszaj(wiersz[x - x0], m_.nagr, wsk_.alfaKropki * ogranicz(kr + 0.5f - dk, 0, 1));
    }
  }
  for (int i = 0; i < wsk_.liczbaNapisow; i++) {
    const Napis& n = wsk_.napisy[i];
    if (y < n.y || y >= n.y + n.h) continue;
    const int ry = y - n.y;
    for (int x = (x0 > n.x ? x0 : n.x); x < x1 && x < n.x + n.w; x++) {
      const int bx = x - n.x;
      if ((n.bity[ry][bx / 8] >> (bx % 8)) & 1) mieszaj(wiersz[x - x0], n.kolor, n.alfa);
    }
  }
}

void Ekran::rysuj(uint16_t* bufor, const Prostokat& r) const {
  Rgb wiersz[MAKS_SZEROKOSC];
  const int szer = r.x1 - r.x0;
  if (szer <= 0 || szer > MAKS_SZEROKOSC) return;
  const uint16_t tlo565 = rgb565(m_.tlo, u_.zamienBajty);
  for (int y = r.y0; y < r.y1; y++) {
    for (int x = 0; x < szer; x++) wiersz[x] = m_.tlo;
    if (warstwaIle_) warstwaWWierszu(wiersz, y, r.x0, r.x1);
    rysujWiersz(wiersz, y, r.x0, r.x1);
    wskaznikiWWierszu(wiersz, y, r.x0, r.x1);
    if (blysk_ > 0)
      for (int x = 0; x < szer; x++) mieszaj(wiersz[x], BIALY, blysk_);
    uint16_t* wy = bufor + (size_t)(y - r.y0) * szer;
    // tło i powtarzający się kolor (wnętrze oczu): gotowa wartość, porównanie bajtów zamiast przeliczania ułamków
    Rgb ostatni = m_.tlo;
    uint16_t ostatni565 = tlo565;
    for (int x = 0; x < szer; x++) {
      if (memcmp(&wiersz[x], &m_.tlo, sizeof(Rgb)) == 0) { wy[x] = tlo565; continue; }
      if (memcmp(&wiersz[x], &ostatni, sizeof(Rgb)) != 0) {
        ostatni = wiersz[x];
        ostatni565 = rgb565(ostatni, u_.zamienBajty);
      }
      wy[x] = ostatni565;
    }
  }
}

}  // namespace ekran_rgb
