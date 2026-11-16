// awatar.h – spina maszynę stanów, silnik i ekran jak src/web/awatar.js (czysty C++).
// Szkic Arduino dostarcza tylko czas, wejście (linie JSON, przycisk, mikrofon) i płótno;
// test na hoście używa tej samej klasy.
#pragma once
#include <stdint.h>

#include "ekran.h"
#include "maszyna.h"
#include "plotno.h"
#include "twarz.h"

class Awatar {
 public:
  // proporcje = wysokość / szerokość ekranu (silnik: zasięg dotyku w pionie); OLED zostaje przy 280/240 jak w JS
  Awatar(double teraz, uint32_t ziarno, double proporcje = 280.0 / 240.0);

  // zdarzenie po walidacji: "poziom" idzie do silnika, reszta do maszyny
  maszyna::Efekty zdarzenie(const maszyna::Zdarzenie& zd, double teraz);

  // komenda testowa jednym znakiem: 0-9 a-f wyraz, x zdejmij, m migawka, r ograniczony ruch,
  // D pętla demo; false = nieznany znak
  bool komenda(char z, double teraz, maszyna::Efekty& ef);

  // poziom z mikrofonu na płytce 0..1 (liczy się tylko przy włączonym mikrofonie)
  void poziomMikrofonu(double v) { mikLokalny_ = v; }

  // jedna klatka OLED: tik maszyny, demo, silnik, rysowanie; zwraca efekty z tiku
  maszyna::Efekty klatka(Plotno& p, double teraz);

  // jedna klatka kolorowego ekranu (tryb "ekran" w awatar.js): bez rysowania, zwraca pozę;
  // widok i efekty z tiku przez parametry. Układ twarzy: karta / napisy / pełny jak w JS.
  const twarz::Poza& klatkaEkranu(double teraz, maszyna::Widok& w, maszyna::Efekty& ef);

  bool mikrofon() const { return mik_; }
  bool ograniczony() const { return silnik_.ograniczony(); }
  bool demo() const { return demo_; }
  const maszyna::Stan& stan() const { return stan_; }

 private:
  void lokalne(const maszyna::Efekty& ef);
  maszyna::Efekty krokMaszyny(const maszyna::Zdarzenie& zd, double teraz);
  maszyna::Efekty wyrazReczny(int indeks, double teraz);
  double poziomZewnetrzny(int i, double teraz) const;
  // wspólny początek klatki: dt, tik, demo, widok i ustawienia silnika
  maszyna::Widok przygotuj(double teraz, double& dt, maszyna::Efekty& ef);

  maszyna::Stan stan_;
  twarz::Silnik silnik_;
  ekran::StanEkranu ekran_;
  double ostatniaKlatka_;
  double ostatniTik_;
  bool mik_ = false;
  double mikLokalny_ = 0;
  double zewn_[2] = {0, 0};      // poziom z protokołu: mik, glosnik
  double zewnCzas_[2] = {-1, -1};
  bool demo_ = false;
  double demoNast_ = 0;
  int demoIndeks_ = 0;
};
