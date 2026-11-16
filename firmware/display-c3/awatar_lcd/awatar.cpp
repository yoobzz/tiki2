// awatar.cpp – zob. awatar.h.
#include "awatar.h"

#include "config.h"

using maszyna::Efekty;
using maszyna::Fx;
using maszyna::TypZdarzenia;
using maszyna::Zdarzenie;

namespace {

constexpr double CO_TIK = 0.25;           // jak awatar.js
constexpr double DT_KLATKI_MAKS = 0.1;    // jak awatar.js
constexpr double POZIOM_WAZNY = 0.2;      // poziom z protokołu ważny 200 ms
constexpr int MIK = 0, GLOSNIK = 1;

twarz::Opcje opcje(uint32_t ziarno, double proporcje) {
  twarz::Opcje o;
  o.ziarno = ziarno;
  o.proporcje = proporcje;
  return o;
}

void dolacz(Efekty& ef, const Efekty& inne) {
  for (int i = 0; i < inne.ile && ef.ile < maszyna::MAKS_EFEKTOW; i++) ef.e[ef.ile++] = inne.e[i];
}

}  // namespace

Awatar::Awatar(double teraz, uint32_t ziarno, double proporcje)
    : stan_(maszyna::stanPoczatkowy(teraz)), silnik_(opcje(ziarno, proporcje)), ostatniaKlatka_(teraz), ostatniTik_(teraz) {}

void Awatar::lokalne(const Efekty& ef) {
  for (int i = 0; i < ef.ile; i++) {
    const maszyna::Efekt& e = ef.e[i];
    if (e.fx == Fx::migawka) silnik_.migawka();
    else if (e.fx == Fx::dotyk) silnik_.dotknij(e.x, e.y);
    else if (e.fx == Fx::mikrofon) mik_ = e.wl;
  }
}

Efekty Awatar::krokMaszyny(const Zdarzenie& zd, double teraz) {
  const maszyna::Wynik w = maszyna::krok(stan_, zd, teraz);
  stan_ = w.stan;
  lokalne(w.efekty);
  return w.efekty;
}

Efekty Awatar::zdarzenie(const Zdarzenie& zd, double teraz) {
  if (zd.t == TypZdarzenia::poziom) {
    const int i = zd.zrodlo && zd.zrodlo[0] == 'g' ? GLOSNIK : MIK;
    zewn_[i] = zd.v;
    zewnCzas_[i] = teraz;
    return Efekty{{}, 0};
  }
  return krokMaszyny(zd, teraz);
}

Efekty Awatar::wyrazReczny(int indeks, double teraz) {
  Zdarzenie zd;
  zd.t = TypZdarzenia::stan;
  zd.wyraz = indeks;
  return krokMaszyny(zd, teraz);
}

bool Awatar::komenda(char z, double teraz, Efekty& ef) {
  ef.ile = 0;
  int indeks = -1;
  if (z >= '0' && z <= '9') indeks = z - '0';
  else if (z >= 'a' && z <= 'f') indeks = 10 + z - 'a';
  if (indeks >= 0) {
    demo_ = false;
    ef = wyrazReczny(indeks, teraz);
  } else if (z == 'x') {
    demo_ = false;
    ef = wyrazReczny(-1, teraz);
  } else if (z == 'm') {
    silnik_.migawka();
  } else if (z == 'r') {
    silnik_.ustawOgraniczony(!silnik_.ograniczony());
  } else if (z == 'D') {
    demo_ = !demo_;
    demoIndeks_ = 0;
    demoNast_ = teraz;
    if (!demo_) ef = wyrazReczny(-1, teraz);
  } else {
    return false;
  }
  return true;
}

double Awatar::poziomZewnetrzny(int i, double teraz) const {
  return zewnCzas_[i] >= 0 && teraz - zewnCzas_[i] < POZIOM_WAZNY ? zewn_[i] : 0;
}

maszyna::Widok Awatar::przygotuj(double teraz, double& dt, Efekty& ef) {
  dt = teraz - ostatniaKlatka_;
  dt = dt < 0 ? 0 : dt > DT_KLATKI_MAKS ? DT_KLATKI_MAKS : dt;
  ostatniaKlatka_ = teraz;
  ef = Efekty{{}, 0};
  if (teraz - ostatniTik_ > CO_TIK) {
    ostatniTik_ = teraz;
    Zdarzenie tik;
    tik.t = TypZdarzenia::tik;
    ef = krokMaszyny(tik, teraz);
  }
  if (demo_ && teraz >= demoNast_) {
    dolacz(ef, wyrazReczny(demoIndeks_, teraz));
    demoIndeks_ = (demoIndeks_ + 1) % stany::LICZBA_WYRAZOW;
    demoNast_ = teraz + konfig::DEMO_CO_MS / 1000.0;
  }
  const maszyna::Widok w = maszyna::widok(stan_, teraz);
  silnik_.ustawWyraz(w.wyraz);
  silnik_.ustawPoziomAlertu(w.maAlert ? w.poziomAlertu : 1);
  silnik_.ustawPoziom(twarz::Zrodlo::glosnik, poziomZewnetrzny(GLOSNIK, teraz));
  const double mik = mik_ ? mikLokalny_ : 0;
  const double zewn = poziomZewnetrzny(MIK, teraz);
  silnik_.ustawPoziom(twarz::Zrodlo::mik, mik > zewn ? mik : zewn);
  return w;
}

Efekty Awatar::klatka(Plotno& p, double teraz) {
  double dt = 0;
  Efekty ef{{}, 0};
  const maszyna::Widok w = przygotuj(teraz, dt, ef);
  const bool ogr = silnik_.ograniczony();
  ekran_ = ekran::krokKarty(ekran_, w.maKarte, ogr, (float)dt);
  silnik_.ustawKotwicePoziome(ekran::wagaKotwic(ekran_));
  const twarz::Poza& poza = silnik_.krok(dt);
  ekran::rysuj(p, poza, w, teraz, ogr, ekran_);
  return ef;
}

const twarz::Poza& Awatar::klatkaEkranu(double teraz, maszyna::Widok& w, Efekty& ef) {
  double dt = 0;
  w = przygotuj(teraz, dt, ef);
  silnik_.ustawUklad(w.maKarte ? twarz::Uklad::karta : w.maNapisy ? twarz::Uklad::napisy : twarz::Uklad::pelny);
  silnik_.ustawKotwicePoziome(0);
  return silnik_.krok(dt);
}
