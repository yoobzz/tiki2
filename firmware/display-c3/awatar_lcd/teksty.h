// teksty.h – port trescKarty() i czasNagrania() z src/core/teksty.js (te same teksty).
#pragma once
#include <stddef.h>

#include "maszyna.h"

namespace teksty {

constexpr int DL_TYTULU = 64;
constexpr int DL_LINII = maszyna::DL_TEKST + 48;
constexpr int MAKS_LINII = 2;

struct Tresc {
  char tytul[DL_TYTULU];
  char linie[MAKS_LINII][DL_LINII];
  int ile;
  char kod[maszyna::DL_KOD];
  bool uwaga;
  bool mocno;
};

Tresc trescKarty(const maszyna::Karta& k);

// "mm:ss"
void czasNagrania(double sekundy, char* wyj, size_t cap);

}  // namespace teksty
