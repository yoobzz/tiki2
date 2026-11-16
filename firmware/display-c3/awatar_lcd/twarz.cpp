// twarz.cpp – silnik: morfing, złożenie pozy, krok czasu. Ruch i sprężyny: twarz_ruch.cpp.
#include "twarz.h"

#include <math.h>
#include <string.h>

namespace twarz {

using stany::KsztaltOka;
using stany::KsztaltUst;
using stany::WyrazId;
namespace G = stany::geometria;

namespace {

// stałe jak w silnik.js
constexpr double PI = 3.14159265358979323846;
constexpr double KROK_MAKS = 1.0 / 60;
constexpr double DT_MAKS = 0.25;
constexpr double SZANSA_PODWOJNEGO = 0.18;
constexpr double RESZTA_MIN = 1e-6;
constexpr double CZAS_MORFU_MIN = 0.01;
constexpr double FALA_TEMPO = 2.4;
constexpr double FALA_AMP = 0.1;
constexpr double CZAS_POBUDKI = 0.7;
constexpr double CZAS_OGR_MAKS = 0.16;
constexpr double MRUG_ZA = 0.6;
constexpr double MRUG_ZA_LOS = 1.4;
constexpr double PODSKOK_ZA = 1.2;
constexpr double BLYSK_ZANIK = 0.25;
constexpr double BLYSK_OGR = 0.4;
constexpr double ZGNIOT_SX = 0.55;
constexpr double OS_ZGNIOTU = 0.1;
constexpr double WSTRZAS_CZAS = 0.8;
constexpr double WSTRZAS_AMP = 0.06;
constexpr double WSTRZAS_TAU = 0.22;
constexpr double WSTRZAS_CZEST = 48;
constexpr double MRUG_SPLASZCZ = 0.88;
constexpr double OKO_GY = 0.8;
constexpr double SLUCH_ROZCIAG = 0.1;
constexpr double ZASIEG_DOTYKU = 0.24;

double lerp(double a, double b, double u) { return a + (b - a) * u; }
double ogranicz(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
double gladko(double u) { return u < 0.5 ? 4 * u * u * u : 1 - pow(-2 * u + 2, 3) / 2; }

void kopiuj(float* cel, const float* zrodlo) { memcpy(cel, zrodlo, sizeof(float) * N * 2); }

void ustawMorf(Morf& f, const stany::Ksztalt& k) {
  kopiuj(f.lok, k.pkt);
  kopiuj(f.cel, k.pkt);
  memset(f.od, 0, sizeof(f.od));
  f.szer = f.szerOd = f.szerCel = k.szer;
  f.wyp = f.wypOd = f.wypCel = k.wyp;
  f.u = 1;
  f.czas = 0.3;
  f.mapa = Mapowanie();
  f.fala = false;
  f.mruga = k.mruga;
}

const stany::Ksztalt& oko(KsztaltOka k) { return stany::OKO[(int)k]; }
const stany::Ksztalt& usta(KsztaltUst k) { return stany::USTA[(int)k]; }

}  // namespace

Silnik::Silnik(const Opcje& o) : ziarno_(o.ziarno), H_(o.proporcje), ogr_(o.ograniczonyRuch), zyw_(o.zywosc) {
  ustawMorf(oczy_[0], oko(KsztaltOka::kapsula));
  ustawMorf(oczy_[1], oko(KsztaltOka::kapsula));
  ustawMorf(usta_, usta(KsztaltUst::krotka));
  memset(&poza_, 0, sizeof(poza_));
  poza_.jasnosc = 1;
  poza_.ukladS = 1;
  poza_.wyraz = klucz_;
}

void Silnik::startMorf(Morf& f, const stany::Ksztalt& probka, double czas, bool fala) {
  kopiuj(f.od, f.lok);
  f.szerOd = f.szer;
  f.wypOd = f.wyp;
  float surowy[N * 2];
  if (fala) falaUst(t_ * FALA_TEMPO, FALA_AMP, surowy);
  else kopiuj(surowy, probka.pkt);
  f.mapa = mapowanie(f.lok, surowy);
  f.fala = fala;
  if (!fala) zastosujMapowanie(surowy, f.mapa, f.cel);
  f.szerCel = probka.szer;
  f.wypCel = probka.wyp;
  f.mruga = probka.mruga;
  f.u = 0;
  f.czas = czas > CZAS_MORFU_MIN ? czas : CZAS_MORFU_MIN;
}

void Silnik::krokMorf(Morf& f, double dt) {
  f.u = f.u + dt / f.czas < 1 ? f.u + dt / f.czas : 1;
  if (f.fala) {
    float surowy[N * 2];
    falaUst(t_ * FALA_TEMPO, FALA_AMP, surowy);
    zastosujMapowanie(surowy, f.mapa, f.cel);
  }
  const double e = gladko(f.u);
  for (int i = 0; i < N * 2; i++) f.lok[i] = (float)lerp(f.od[i], f.cel[i], e);
  f.szer = lerp(f.szerOd, f.szerCel, e);
  f.wyp = lerp(f.wypOd, f.wypCel, e);
}

void Silnik::ustawWyraz(WyrazId nowy) {
  if (nowy == klucz_ || (int)nowy >= stany::LICZBA_WYRAZOW) return;
  const WyrazId poprzedni = klucz_;
  klucz_ = nowy;
  poza_.wyraz = nowy;
  wejscieT_ = t_;
  double czas = w().wejscieCzas;
  stany::TypWejscia typ = w().wejscieTyp;
  if (poprzedni == WyrazId::sen && nowy != WyrazId::sen) {
    czas = CZAS_POBUDKI;
    typ = stany::TypWejscia::pobudka;
  }
  if (ogr_ && czas > CZAS_OGR_MAKS) czas = CZAS_OGR_MAKS;
  startMorf(oczy_[0], oko(w().oczy[0]), czas, false);
  startMorf(oczy_[1], oko(w().oczy[1]), czas, false);
  startMorf(usta_, usta(w().usta), czas, w().usta == KsztaltUst::fala);
  impuls(typ, w().wejscieZgniot);
  dodAlfa_ = Sprezyna{0, 0};
  if (w().mrug <= 0) mrugStart_ = -1;
  else mrugNast_ = t_ + MRUG_ZA + los() * MRUG_ZA_LOS;
  nastPodskok_ = t_ + PODSKOK_ZA;
}

void Silnik::migawka() {
  mrugnijOko(false, -1, true);
  blysk_ = ogr_ ? BLYSK_OGR : 1;
}

// Złożenie: kształt lokalny -> oko/usta -> cała twarz (zgniot, przechył, podskok) -> układ ekranu.
void Silnik::ustawRzut(double bobDod) {
  const double z = zgniot_.x;
  rSx_ = 1 + z * ZGNIOT_SX;
  rSy_ = 1 - z;
  const double kat = (przechyl_.x * PI) / 180;
  rCos_ = cos(kat);
  rSin_ = sin(kat);
  const double f = t_ - wstrzas_;
  rTx_ = f < WSTRZAS_CZAS && !ogr_ ? WSTRZAS_AMP * exp(-f / WSTRZAS_TAU) * sin(f * WSTRZAS_CZEST) : 0;
  rTy_ = bob_.x + bobDod;
  rL_ = ukladS_.x;
  rLY_ = ukladY_.x;
}

void Silnik::rzut(double x, double y, float* out, int i) const {
  const double ax = x * rSx_;
  const double ay = (y - OS_ZGNIOTU) * rSy_ + OS_ZGNIOTU;
  out[i] = (float)((ax * rCos_ - ay * rSin_ + rTx_) * rL_);
  out[i + 1] = (float)((ax * rSin_ + ay * rCos_ + rTy_) * rL_ + rLY_);
}

void Silnik::zlozOko(int i, double mrugniecie, double sluch) {
  const Morf& f = oczy_[i];
  const double cx = (i == 0 ? -G::okoX : G::okoX) + gx_.x * G::ruchOczu;
  const double cy = G::okoY + dy_.x + gy_.x * G::ruchOczu * OKO_GY;
  const double ksx = G::okoSkala * sx_[i].x;
  double ksy = G::okoSkala * sy_[i].x * sluch;
  if (f.mruga) ksy *= 1 - mrugniecie * MRUG_SPLASZCZ;
  Cecha& out = poza_.oczy[i];
  for (int k = 0; k < N * 2; k += 2) rzut(cx + f.lok[k] * ksx, cy + f.lok[k + 1] * ksy, out.pkt, k);
  out.szer = (float)(f.szer * G::okoSkala * ukladS_.x);
  out.wyp = (float)f.wyp;
  out.a = 1;
  out.akcent = false;
}

void Silnik::zlozUsta() {
  const double cx = gx_.x * G::ruchUst;
  const double cy = G::ustaY + gy_.x * G::ruchUst;
  const double k = G::ustaSkala;
  const float* otwarte = usta(KsztaltUst::otwarte).pkt;
  Cecha& out = poza_.usta;
  // wszystkie usta zaczynają się w lewym punkcie i idą górą, więc mieszanie po indeksie jest spójne
  for (int j = 0; j < N * 2; j += 2) {
    const double lx = lerp(usta_.lok[j] * ustaSx_.x, otwarte[j], otwarcie_);
    const double ly = lerp(usta_.lok[j + 1], otwarte[j + 1], otwarcie_);
    rzut(cx + lx * k, cy + ly * k, out.pkt, j);
  }
  out.szer = (float)(usta_.szer * k * ukladS_.x);
  out.wyp = (float)usta_.wyp;
  out.a = 1;
  out.akcent = false;
}

void Silnik::zlozDodatki() {
  const KontekstDodatkow kont{ogr_, poziomAlertu_, lvSzybki_, lvWolny_};
  ElementDodatku lista[MAKS_ELEMENTOW];
  const int ile = generujDodatki(w().dodatki, t_ - wejscieT_, t_, kont, lista);
  // przy karcie twarz jest paskiem u góry: znaczki gasną, bo karta mówi to samo słowami
  const double karta = UKLADY[(int)Uklad::karta][0];
  const double zwiniecie = ogranicz((1 - ukladS_.x) / (1 - karta), 0, 1);
  const double alfa = ogranicz(dodAlfa_.x, 0, 1) * (1 - zwiniecie);
  poza_.liczbaDodatkow = 0;
  for (int n = 0; n < ile && n < MAKS_DODATKOW; n++) {
    const ElementDodatku& d = lista[n];
    const stany::Ksztalt& pr = stany::ZNACZKI[(int)d.k];
    const Punkt p = kotwicaPozioma(w().dodatki, n, d.x, d.y, kotwice_);
    Cecha& out = poza_.dodatki[n];
    const double c = cos(d.r);
    const double sn = sin(d.r);
    for (int j = 0; j < N * 2; j += 2) {
      const double lx = pr.pkt[j] * d.s;
      const double ly = pr.pkt[j + 1] * d.s;
      rzut(p.x + lx * c - ly * sn, p.y + lx * sn + ly * c, out.pkt, j);
    }
    out.szer = (float)((d.maSzer ? d.szer : pr.szer * d.s) * ukladS_.x);
    out.wyp = pr.wyp;
    out.a = (float)(d.a * alfa);
    out.akcent = d.akcent;
    poza_.liczbaDodatkow++;
  }
}

const Poza& Silnik::krok(double dtWe) {
  double reszta = ogranicz(dtWe, 0, DT_MAKS);
  while (reszta > RESZTA_MIN) {
    const double dt = reszta < KROK_MAKS ? reszta : KROK_MAKS;
    reszta -= dt;
    t_ += dt;
    krokZdarzen();
    if (w().mrug > 0 && mrugStart_ < 0 && t_ >= mrugNast_) mrugnijOko(los() < SZANSA_PODWOJNEGO, -1, false);
    krokPoziomow(dt);
    krokSprezyn(dt, cele());
    krokMorf(oczy_[0], dt);
    krokMorf(oczy_[1], dt);
    krokMorf(usta_, dt);
    blysk_ = blysk_ - dt / BLYSK_ZANIK > 0 ? blysk_ - dt / BLYSK_ZANIK : 0;
  }
  const Cele c = cele();
  const double m = wartoscMrug();
  const double mrugniecia[2] = {mrugOko_ == 1 ? 0 : m, mrugOko_ == 0 ? 0 : m};
  const double sluch = w().sluch && !ogr_ ? 1 + lvMikG_ * SLUCH_ROZCIAG : 1;
  ustawRzut(c.bob);
  zlozOko(0, mrugniecia[0], sluch);
  zlozOko(1, mrugniecia[1], sluch);
  zlozUsta();
  zlozDodatki();
  poza_.jasnosc = (float)ogranicz(jasnosc_.x, 0, 1);
  poza_.blysk = (float)blysk_;
  poza_.ukladS = (float)ukladS_.x;
  poza_.ukladY = (float)ukladY_.x;
  return poza_;
}

// dotyk: x, y 0..1 na ekranie. Blisko oka = mrugnięcie tym okiem, dalej = spojrzenie w to miejsce.
Dotyk Silnik::dotknij(double x, double y) {
  const double fx = x * 2 - 1;
  const double fy = (y * 2 - 1) * H_;
  const double L = ukladS_.x;
  for (int i = 0; i < 2; i++) {
    const double ex = (i == 0 ? -G::okoX : G::okoX) * L;
    const double ey = (G::okoY - OS_ZGNIOTU) * L + OS_ZGNIOTU * L + ukladY_.x;
    if (hypot(fx - ex, fy - ey) < ZASIEG_DOTYKU * L) {
      mrugnijOko(false, i, false);
      if (!ogr_) zgniot_.v += 0.8;
      return Dotyk::mrug;
    }
  }
  dotykX_ = ogranicz(fx, -1, 1);
  dotykY_ = ogranicz(fy / H_, -1, 1);
  dotykDo_ = t_ + 1.2;
  if (!ogr_) zgniot_.v += 1.0;
  return Dotyk::spojrzenie;
}

Diagnostyka Silnik::diagnostyka() const {
  const float* p = poza_.oczy[0].pkt;
  double minY = INFINITY, maxY = -INFINITY;
  for (int i = 1; i < N * 2; i += 2) {
    if (p[i] < minY) minY = p[i];
    if (p[i] > maxY) maxY = p[i];
  }
  return Diagnostyka{klucz_, t_, oczy_[0].u, gx_.x, gy_.x, zgniot_.x, bob_.x, maxY - minY, otwarcie_,
                     ukladS_.x, jasnosc_.x, poza_.liczbaDodatkow, ogr_};
}

}  // namespace twarz
