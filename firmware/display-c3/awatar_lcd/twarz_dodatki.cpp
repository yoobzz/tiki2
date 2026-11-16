// twarz_dodatki.cpp – generatory 1:1 z dodatki.js (te same liczby) + przesunięcie pod ekran poziomy.
#include "twarz_dodatki.h"

#include <math.h>

namespace twarz {

using stany::Dodatek;
using stany::KsztaltZnaczka;

namespace {

constexpr double PI = 3.14159265358979323846;

double cykl(double t, double okres) { return fmod(t, okres) / okres; }
double zwolnij(double u) { return 1 - pow(1 - u, 3); }
double przyspiesz(double u) { return u * u * u; }
double odbicie(double u) {
  const double c = 1.70158;
  return 1 + (c + 1) * pow(u - 1, 3) + c * pow(u - 1, 2);
}
double minD(double a, double b) { return a < b ? a : b; }
double maxD(double a, double b) { return a > b ? a : b; }

ElementDodatku el(KsztaltZnaczka k, double x, double y, double s, double r, double a) {
  return ElementDodatku{k, x, y, s, r, a, true, false, 0};
}

ElementDodatku zSzer(ElementDodatku e, double szer) {
  e.maSzer = true;
  e.szer = szer;
  return e;
}

int kropki(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  // trzy kropki pisane jedna po drugiej, nad prawym okiem
  const double u = c.ograniczony ? 1 : cykl(tau, 1.5);
  for (int i = 0; i < 3; i++) {
    w[i] = el(KsztaltZnaczka::kropka, 0.58 + i * 0.15, -0.64 - i * 0.06, 0.15, 0, u > i * 0.25 ? 1 : 0.12);
  }
  return 3;
}

int plusSpada(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  // "+" spada do kreski ust: zapis do pamięci
  if (c.ograniczony) {
    w[0] = el(KsztaltZnaczka::plus, 0, -0.72, 0.16, 0, 1);
    return 1;
  }
  const double u = cykl(tau, 1.3);
  const double lot = minD(1, u / 0.75);
  const double y = -0.98 + (0.44 + 0.98) * przyspiesz(lot);
  w[0] = el(KsztaltZnaczka::plus, 0, y, 0.2 - 0.1 * lot, lot * 1.2, u < 0.8 ? 1 : 0);
  return 1;
}

double pop(double tau, double opozn, bool ogr) {
  return ogr ? 1 : odbicie(minD(1, maxD(0, tau - opozn) / 0.28));
}

int iskra(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  const bool o = c.ograniczony;
  const double gasnie = o ? 1 : maxD(0, 1 - maxD(0, tau - 1.0) / 0.5);
  w[0] = el(KsztaltZnaczka::gwiazdka, 0.7, -0.66, 0.24 * pop(tau, 0, o), o ? 0 : tau * 1.6, gasnie);
  w[1] = el(KsztaltZnaczka::plus, -0.74, -0.52, 0.15 * pop(tau, 0.15, o), 0, gasnie);
  return 2;
}

int tylda(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  if (c.ograniczony) {
    w[0] = el(KsztaltZnaczka::tylda, 0.62, -0.6, 0.16, 0, 0.7);
    return 1;
  }
  const double u = cykl(tau, 2.8);
  w[0] = el(KsztaltZnaczka::tylda, 0.56 + 0.24 * u, -0.46 - 0.5 * u, 0.14 + 0.06 * u, 0, sin(PI * u));
  return 1;
}

int wykrzyknik(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  const double skok = c.ograniczony ? 0 : -fabs(sin(tau * PI / 1.1)) * 0.05;
  w[0] = el(KsztaltZnaczka::pionowa, 0.74, -0.74 + skok, 0.24, 0, 1);
  w[1] = el(KsztaltZnaczka::kropka, 0.74, -0.53 + skok, 0.13, 0, 1);
  return 2;
}

int krzyz(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  // krzyżyk leku i strzałka w dół, do komór pod ekranem
  const double szybko = c.poziom > 1 ? 2 : 1;
  const double puls = c.ograniczony ? 1 : 1 + 0.12 * sin(tau * 5 * szybko);
  const double dol = c.ograniczony ? 0 : 0.05 * fabs(sin(tau * 3 * szybko));
  w[0] = el(KsztaltZnaczka::plus, 0, -0.74, 0.24 * puls, 0, 1);
  w[1] = el(KsztaltZnaczka::strzalka, 0, 0.78 + dol, 0.2, 0, 0.85);
  return 2;
}

int fale(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  const double u = cykl(tau, 1.2);
  for (int i = 0; i < 2; i++) {
    const double st = i == 0 ? -1 : 1;
    w[i] = c.ograniczony ? el(KsztaltZnaczka::tylda, st * 0.8, -0.12, 0.14, 0, 0.8)
                         : el(KsztaltZnaczka::tylda, st * (0.74 + 0.22 * u), -0.12, 0.14, 0, 1 - u);
  }
  return 2;
}

int skaner(double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  const double u = c.ograniczony ? 0.5 : zwolnij(cykl(tau, 1.6));
  w[0] = zSzer(el(KsztaltZnaczka::kreska, 0, -0.6 + 1.2 * u, 1.3, 0, 0.32), 0.018);
  return 1;
}

int mierniki(const KontekstDodatkow& c, ElementDodatku* w) {
  // || po obu stronach: poziom mikrofonu (szybki w środku, wolny na zewnątrz)
  int n = 0;
  for (int i = 0; i < 2; i++) {
    const double st = i == 0 ? -1 : 1;
    w[n++] = zSzer(el(KsztaltZnaczka::pionowa, st * 0.8, -0.12, 0.08 + c.lvSzybki * 0.5, 0, 1), 0.04);
    w[n++] = zSzer(el(KsztaltZnaczka::pionowa, st * 0.9, -0.12, 0.05 + c.lvWolny * 0.36, 0, 0.6), 0.04);
  }
  return n;
}

// Przesunięcie kotwic pod ekran 128x64: x' = x + dx + rozsun*znak(x), y' = y*ky + dy.
// Widoczny pas przy pełnej twarzy to ok. y -0.5..0.68, x -1.18..1.18, więc to, co w JS
// stoi nad i pod twarzą, schodzi na boki. Elementy liczone od 0; -1 = wszystkie.
struct Kotwica {
  Dodatek rodzaj;
  int indeks;
  double dx, rozsun, dy, ky;
};

constexpr Kotwica KOTWICE[] = {
    {Dodatek::kropki, -1, 0, 0.2, 0.40, 1},
    {Dodatek::plus_spada, -1, 0, 0, 0.1425, 0.676},  // start przy górnej krawędzi, koniec na ustach
    {Dodatek::iskra, -1, 0, 0.18, 0.32, 1},
    {Dodatek::tylda, -1, 0, 0.16, -0.14, 0.4},
    {Dodatek::wykrzyknik, -1, 0, 0.18, 0.38, 1},
    {Dodatek::krzyz, 0, -0.9, 0, 0.62, 1},    // krzyżyk: na lewo od twarzy
    {Dodatek::krzyz, 1, 0.9, 0, -0.46, 1},    // strzałka w dół: na prawo, niżej
    {Dodatek::skaner, -1, 0, 0, 0, 0.8},
};

int wybierz(Dodatek rodzaj, double tau, const KontekstDodatkow& c, ElementDodatku* w) {
  switch (rodzaj) {
    case Dodatek::kropki: return kropki(tau, c, w);
    case Dodatek::plus_spada: return plusSpada(tau, c, w);
    case Dodatek::iskra: return iskra(tau, c, w);
    case Dodatek::tylda: return tylda(tau, c, w);
    case Dodatek::wykrzyknik: return wykrzyknik(tau, c, w);
    case Dodatek::krzyz: return krzyz(tau, c, w);
    case Dodatek::fale: return fale(tau, c, w);
    case Dodatek::skaner: return skaner(tau, c, w);
    case Dodatek::mierniki: return mierniki(c, w);
    default: return 0;
  }
}

}  // namespace

int generujDodatki(Dodatek rodzaj, double tau, double t, const KontekstDodatkow& c, ElementDodatku* wyj) {
  (void)t;  // w dodatki.js generatory dostają t, ale żaden go nie używa
  return wybierz(rodzaj, tau, c, wyj);
}

Punkt kotwicaPozioma(Dodatek rodzaj, int indeks, double x, double y, double waga) {
  if (waga <= 0) return Punkt{x, y};
  for (const Kotwica& k : KOTWICE) {
    if (k.rodzaj != rodzaj || (k.indeks >= 0 && k.indeks != indeks)) continue;
    const double znak = x > 0 ? 1 : x < 0 ? -1 : 0;
    const double nx = x + k.dx + k.rozsun * znak;
    const double ny = y * k.ky + k.dy;
    return Punkt{x + (nx - x) * waga, y + (ny - y) * waga};
  }
  return Punkt{x, y};
}

}  // namespace twarz
