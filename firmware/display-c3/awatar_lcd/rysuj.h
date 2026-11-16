// rysuj.h – rysowanie pozy (wynik silnika) na płótnie: grube zaokrąglone kreski
// (dyski w punktach + czworokąty z dwóch trójkątów) i wypełnienie wachlarzem od środka.
#pragma once
#include "plotno.h"
#include "twarz.h"

// jednostki twarzy -> piksele: px = cx + x * k, py = cy + y * k
struct Rzut {
  float cx, cy, k;
};

void rysujCeche(Plotno& p, const twarz::Cecha& c, const Rzut& r);
void rysujPoze(Plotno& p, const twarz::Poza& poza, const Rzut& r);
