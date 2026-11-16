// twarz_ruch.cpp – ruch silnika: losowanie, zaplanowane impulsy, mruganie, sakady, rytmy,
// sprężyny i poziomy dźwięku. Stałe i kolejność losowań jak w silnik.js.
#include <math.h>

#include "twarz.h"

namespace twarz {

using stany::Rytm;
using stany::TypWejscia;

namespace {

constexpr double PI = 3.14159265358979323846;

// mruganie
constexpr double MRUG_ZWYKLE[3] = {0.07, 0.04, 0.13};  // zamykanie, przytrzymanie, otwieranie
constexpr double MRUG_SZYBKIE[3] = {0.04, 0.06, 0.09};
constexpr double MRUG_OGR[3] = {0.12, 0.05, 0.2};
constexpr double MRUG_PRZERWA_PODWOJNEGO = 0.06;

// impulsy
constexpr double ZGNIOT_IMPULSU = 12;
constexpr double PODSKOK_BOB = 1.9;
constexpr double PODSKOK_ZGNIOT = 1.6;

// sakady
constexpr double SZANSA_POWROTU = 0.18;
constexpr double SAKADA_AMP = 0.5;
constexpr double SAKADA_Y = 0.6;
constexpr double SAKADA_ODSTEP = 0.8;
constexpr double SAKADA_ODSTEP_LOS = 3.2;

// sprężyny: k, c (zwykle / ograniczony ruch)
constexpr double K_OCZU = 380, C_OCZU = 36, K_OCZU_OGR = 600, C_OCZU_OGR = 49;
constexpr double K_PRZECHYLU = 120, C_PRZECHYLU = 16;
constexpr double K_ZGNIOTU = 180, C_ZGNIOTU = 11;
constexpr double K_BOB = 90, C_BOB = 9;
constexpr double K_KSZT = 260, C_KSZT = 26, K_KSZT_OGR = 600, C_KSZT_OGR = 49;
constexpr double K_JASNOSCI = 10, C_JASNOSCI = 6.3;
constexpr double K_UKLADU = 140, C_UKLADU = 20, K_UKLADU_OGR = 500, C_UKLADU_OGR = 45;
constexpr double K_DODATKOW = 60, C_DODATKOW = 15;

double ogranicz(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

void sprezyn(Sprezyna& s, double cel, double dt, double k, double c) {
  s.v += (k * (cel - s.x) - c * s.v) * dt;
  s.x += s.v * dt;
}

double sledz(double x, double cel, double dt, double narastanie, double opadanie) {
  const double tau = cel > x ? narastanie : opadanie;
  return x + (cel - x) * (1 - exp(-dt / tau));
}

}  // namespace

// mulberry32, jak losowe() w silnik.js
double Silnik::los() {
  ziarno_ = ziarno_ + 0x6d2b79f5u;
  uint32_t x = ziarno_;
  x = (x ^ (x >> 15)) * (x | 1u);
  x ^= x + (x ^ (x >> 7)) * (x | 61u);
  return (double)(x ^ (x >> 14)) / 4294967296.0;
}

void Silnik::zaplanuj(double za, RodzajZdarzenia r, double wartosc) {
  if (liczbaZdarzen_ >= MAKS_ZDARZEN) return;
  zdarzenia_[liczbaZdarzen_++] = Zaplanowane{t_ + za, r, wartosc};
}

void Silnik::wykonaj(const Zaplanowane& z) {
  switch (z.rodzaj) {
    case RodzajZdarzenia::podskok: podskok(z.wartosc); break;
    case RodzajZdarzenia::zgniot: zgniot_.v += z.wartosc; break;
    case RodzajZdarzenia::mrugnijPodwojnie: mrugnijOko(true, -1, false); break;
  }
}

void Silnik::krokZdarzen() {
  for (int i = liczbaZdarzen_ - 1; i >= 0; i--) {
    if (zdarzenia_[i].kiedy > t_) continue;
    const Zaplanowane z = zdarzenia_[i];
    for (int j = i; j < liczbaZdarzen_ - 1; j++) zdarzenia_[j] = zdarzenia_[j + 1];
    liczbaZdarzen_--;
    wykonaj(z);
  }
}

void Silnik::podskok(double sila) {
  if (ogr_) return;
  bob_.v -= PODSKOK_BOB * sila;
  zgniot_.v -= PODSKOK_ZGNIOT * sila;
}

void Silnik::impuls(TypWejscia typ, double zgniot) {
  if (ogr_) return;
  zgniot_.v += zgniot * ZGNIOT_IMPULSU;
  switch (typ) {
    case TypWejscia::skok: podskok(1); break;
    case TypWejscia::potrzasniecie: wstrzas_ = t_; break;
    case TypWejscia::uwaga:
      podskok(0.7);
      zaplanuj(0.35, RodzajZdarzenia::podskok, 0.6);
      break;
    case TypWejscia::czujnosc:
      zgniot_.v -= 1.2;
      bob_.v -= 0.6;
      break;
    case TypWejscia::pobudka:
      zaplanuj(0.65, RodzajZdarzenia::zgniot, -1.4);
      zaplanuj(0.75, RodzajZdarzenia::mrugnijPodwojnie, 0);
      break;
    default: break;
  }
}

void Silnik::mrugnijOko(bool podwojne, int oko, bool szybko) {
  mrugStart_ = t_;
  mrugPodwojne_ = podwojne && !ogr_;
  mrugOko_ = oko;
  const double* d = szybko ? MRUG_SZYBKIE : ogr_ ? MRUG_OGR : MRUG_ZWYKLE;
  for (int i = 0; i < 3; i++) mrugDlug_[i] = d[i];
}

double Silnik::wartoscMrug() {
  if (mrugStart_ < 0) return 0;
  const double c = mrugDlug_[0], h = mrugDlug_[1], o = mrugDlug_[2];
  const double f = t_ - mrugStart_;
  if (f < 0) return 0;
  if (f < c) return f / c;
  if (f < c + h) return 1;
  if (f < c + h + o) return 1 - (f - c - h) / o;
  if (mrugPodwojne_) {
    mrugPodwojne_ = false;
    mrugStart_ = t_ + MRUG_PRZERWA_PODWOJNEGO;
  } else {
    mrugStart_ = -1;
    planujMrug();
  }
  return 0;
}

void Silnik::planujMrug() {
  if (w().mrug <= 0) return;
  const double czynnik = (ogr_ ? 1.6 : 1) / ogranicz(zyw_, 0.5, 1.5);
  mrugNast_ = t_ + w().mrug * (0.45 + los() * 1.1) * czynnik;
}

Silnik::Cele Silnik::cele() {
  double gx = w().spojrzenieX;
  double gy = w().spojrzenieY;
  double przechyl = w().przechyl;
  double bob = 0;
  const double tau = t_ - wejscieT_;
  if (!ogr_ && w().sakady > 0) {
    if (t_ >= sakadaNast_) {
      const bool wrocDoSrodka = los() < SZANSA_POWROTU;
      const double a = SAKADA_AMP * w().sakady * ogranicz(zyw_, 0.3, 1.6);
      sakadaX_ = wrocDoSrodka ? 0 : (los() - 0.5) * a;
      sakadaY_ = wrocDoSrodka ? 0 : (los() - 0.5) * a * SAKADA_Y;
      sakadaNast_ = t_ + (SAKADA_ODSTEP + los() * SAKADA_ODSTEP_LOS) / ogranicz(zyw_, 0.5, 1.5);
    }
    gx += sakadaX_;
    gy += sakadaY_;
  }
  const Rytm rytm = w().rytm;
  if (rytm == Rytm::w_dol) {
    const double okres = poziomAlertu_ > 1 ? 2 : 3.2;
    const double u = fmod(tau, okres) / okres;
    if (ogr_) gy += 0.45;
    else if (u > 0.45 && u < 0.85) gy += 0.85;
  } else if (!ogr_ && rytm == Rytm::szukaj) {
    gx += 0.32 * sin(tau * 1.6);
    gy += 0.06 * sin(tau * 3.2);
  } else if (!ogr_ && rytm == Rytm::skan) {
    gx = 0.55 * tanh(3 * sin((tau * PI) / 0.9));
  } else if (!ogr_ && rytm == Rytm::kolysanie) {
    przechyl += 4 * sin(tau * 2.4);
    bob += 0.01 * sin(tau * 4.8);
  } else if (!ogr_ && rytm == Rytm::podskok && t_ >= nastPodskok_) {
    podskok(poziomAlertu_ > 1 ? 1 : 0.6);
    nastPodskok_ = t_ + (poziomAlertu_ > 1 ? 1.4 : 2.2);
  }
  if (t_ < dotykDo_) {
    gx = dotykX_;
    gy = dotykY_;
  }
  if (!ogr_) {
    const double okres = w().oddech > 1.5 ? 6 : 4.2;
    bob += 0.012 * w().oddech * ogranicz(zyw_, 0.3, 1.5) * sin((t_ * PI * 2) / okres);
    if (w().mowa) bob -= 0.02 * lvMowa_;
  }
  return Cele{ogranicz(gx, -1, 1), ogranicz(gy, -1, 1), przechyl, bob};
}

void Silnik::krokSprezyn(double dt, const Cele& c) {
  const double kO = ogr_ ? K_OCZU_OGR : K_OCZU;
  const double cO = ogr_ ? C_OCZU_OGR : C_OCZU;
  sprezyn(gx_, c.gx, dt, kO, cO);
  sprezyn(gy_, c.gy, dt, kO, cO);
  sprezyn(przechyl_, ogr_ ? w().przechyl : c.przechyl, dt, K_PRZECHYLU, C_PRZECHYLU);
  sprezyn(zgniot_, 0, dt, K_ZGNIOTU, C_ZGNIOTU);
  sprezyn(bob_, 0, dt, K_BOB, C_BOB);
  const double kT = ogr_ ? K_KSZT_OGR : K_KSZT;
  const double cT = ogr_ ? C_KSZT_OGR : C_KSZT;
  for (int i = 0; i < 2; i++) {
    sprezyn(sx_[i], (double)w().okoSx * w().rozneSx[i], dt, kT, cT);
    sprezyn(sy_[i], (double)w().okoSy * w().rozneSy[i], dt, kT, cT);
  }
  sprezyn(dy_, w().okoDy, dt, kT, cT);
  sprezyn(ustaSx_, w().ustaSx, dt, kT, cT);
  sprezyn(jasnosc_, w().jasnosc, dt, K_JASNOSCI, C_JASNOSCI);
  const double* u = UKLADY[(int)uklad_];
  sprezyn(ukladS_, u[0], dt, ogr_ ? K_UKLADU_OGR : K_UKLADU, ogr_ ? C_UKLADU_OGR : C_UKLADU);
  sprezyn(ukladY_, u[1], dt, ogr_ ? K_UKLADU_OGR : K_UKLADU, ogr_ ? C_UKLADU_OGR : C_UKLADU);
  sprezyn(dodAlfa_, 1, dt, K_DODATKOW, C_DODATKOW);
}

void Silnik::krokPoziomow(double dt) {
  lvMikG_ = sledz(lvMikG_, lvMik_, dt, 0.04, 0.25);
  lvSzybki_ = sledz(lvSzybki_, lvMik_, dt, 0.02, 0.08);
  lvWolny_ = sledz(lvWolny_, lvMik_, dt, 0.1, 0.6);
  lvMowa_ = sledz(lvMowa_, lvGlosnik_, dt, 0.025, 0.09);
  // mówić można w każdym wyrazie (np. "pora na lek"), nie tylko w stanie odpowiedzi
  otwarcie_ = ogranicz((lvMowa_ - 0.03) * 2.4, 0, 1);
}

void Silnik::ustawPoziom(Zrodlo zrodlo, double v) {
  const double w = ogranicz(v, 0, 1);
  if (zrodlo == Zrodlo::glosnik) lvGlosnik_ = w;
  else lvMik_ = w;
}

}  // namespace twarz
