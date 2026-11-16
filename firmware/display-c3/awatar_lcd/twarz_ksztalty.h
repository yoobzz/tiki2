// twarz_ksztalty.h – port funkcji z src/core/ksztalty.js potrzebnych w czasie działania:
// próbkowanie łamanej do pętli N punktów, mapowanie startu/kierunku, fala ust.
// Liczymy w double (jak JS), punkty trzymamy w float (jak Float32Array).
#pragma once
#include "stany.h"

namespace twarz {

constexpr int N = stany::N;
constexpr int MAKS_PUNKTOW_LAMANEJ = 32;

struct Mapowanie {
  int k = 0;
  bool odwr = false;
};

// Najlepsze przesunięcie startu i kierunek pętli b względem a (mniej "wirowania").
Mapowanie mapowanie(const float* a, const float* b);

// wynik[i] = b[j], gdzie j wynika z mapowania; wynik nie może być b
void zastosujMapowanie(const float* b, Mapowanie m, float* wynik);

// Łamana (x, y na przemian, ile punktów) -> pętla N punktów równo po długości.
// Otwarta łamana jest obchodzona tam i z powrotem.
void probkuj(const double* punkty, int ile, bool zamknieta, float* wynik);

// Fala ust w czasie (myślenie): sinus o fazie faza i amplitudzie amp.
void falaUst(double faza, double amp, float* wynik);

}  // namespace twarz
