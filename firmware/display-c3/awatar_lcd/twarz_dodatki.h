// twarz_dodatki.h – port src/core/dodatki.js: drobne znaczki wokół twarzy liczone z czasu.
// Współrzędne twarzy: x -1..1, y w dół, środek twarzy w (0, 0).
#pragma once
#include "stany.h"

namespace twarz {

constexpr int MAKS_ELEMENTOW = 6;

struct ElementDodatku {
  stany::KsztaltZnaczka k;
  double x, y;   // kotwica
  double s;      // skala
  double r;      // obrót (rad)
  double a;      // krycie 0..1
  bool akcent;
  bool maSzer;   // szer podana wprost (inaczej szer kształtu * s)
  double szer;
};

struct KontekstDodatkow {
  bool ograniczony;
  int poziom;
  double lvSzybki;
  double lvWolny;
};

// Wypełnia wyj (do MAKS_ELEMENTOW), zwraca liczbę elementów.
int generujDodatki(stany::Dodatek rodzaj, double tau, double t, const KontekstDodatkow& c, ElementDodatku* wyj);

struct Punkt {
  double x, y;
};

// Kotwica przesunięta pod poziomy ekran 128x64 (waga 0 = jak w JS, 1 = układ poziomy).
Punkt kotwicaPozioma(stany::Dodatek rodzaj, int indeks, double x, double y, double waga);

}  // namespace twarz
