// twarz_ksztalty.cpp – zob. twarz_ksztalty.h; kolejność działań jak w ksztalty.js.
#include "twarz_ksztalty.h"

#include <math.h>

namespace twarz {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double FALA_X0 = -0.42;  // sinus(-0.42, 0.42, amp, 1, faza) z falaUst
constexpr double FALA_X1 = 0.42;
constexpr int FALA_ODCINKOW = 24;

int indeks(const Mapowanie& m, int i) {
  return m.odwr ? (m.k - i + N) % N : (m.k + i) % N;
}

}  // namespace

Mapowanie mapowanie(const float* a, const float* b) {
  Mapowanie najlepsze;
  double najmniej = INFINITY;
  for (int o = 0; o < 2; o++) {
    const bool odwr = o == 1;
    for (int k = 0; k < N; k++) {
      const Mapowanie m{k, odwr};
      double koszt = 0;
      for (int i = 0; i < N; i++) {
        const int j = indeks(m, i);
        const double dx = (double)a[i * 2] - b[j * 2];
        const double dy = (double)a[i * 2 + 1] - b[j * 2 + 1];
        koszt += dx * dx + dy * dy;
      }
      if (koszt < najmniej) {
        najmniej = koszt;
        najlepsze = m;
      }
    }
  }
  return najlepsze;
}

void zastosujMapowanie(const float* b, Mapowanie m, float* wynik) {
  for (int i = 0; i < N; i++) {
    const int j = indeks(m, i);
    wynik[i * 2] = b[j * 2];
    wynik[i * 2 + 1] = b[j * 2 + 1];
  }
}

void probkuj(const double* punkty, int ile, bool zamknieta, float* wynik) {
  double petla[MAKS_PUNKTOW_LAMANEJ * 4];
  if (ile > MAKS_PUNKTOW_LAMANEJ) ile = MAKS_PUNKTOW_LAMANEJ;
  int m = 0;
  for (int i = 0; i < ile; i++, m++) {
    petla[m * 2] = punkty[i * 2];
    petla[m * 2 + 1] = punkty[i * 2 + 1];
  }
  if (!zamknieta) {
    for (int i = ile - 2; i >= 1; i--, m++) {
      petla[m * 2] = punkty[i * 2];
      petla[m * 2 + 1] = punkty[i * 2 + 1];
    }
  }
  double odc[MAKS_PUNKTOW_LAMANEJ * 2];
  double suma = 0;
  for (int i = 0; i < m; i++) {
    const int nast = (i + 1) % m;
    odc[i] = hypot(petla[nast * 2] - petla[i * 2], petla[nast * 2 + 1] - petla[i * 2 + 1]);
    suma += odc[i];
  }
  if (suma < 1e-9) {
    for (int i = 0; i < N; i++) {
      wynik[i * 2] = (float)petla[0];
      wynik[i * 2 + 1] = (float)petla[1];
    }
    return;
  }
  int seg = 0;
  double przed = 0;
  for (int i = 0; i < N; i++) {
    const double cel = ((double)i / N) * suma;
    while (seg < m - 1 && przed + odc[seg] < cel) {
      przed += odc[seg];
      seg++;
    }
    const int nast = (seg + 1) % m;
    const double u = odc[seg] > 0 ? (cel - przed) / odc[seg] : 0;
    wynik[i * 2] = (float)(petla[seg * 2] + (petla[nast * 2] - petla[seg * 2]) * u);
    wynik[i * 2 + 1] = (float)(petla[seg * 2 + 1] + (petla[nast * 2 + 1] - petla[seg * 2 + 1]) * u);
  }
}

void falaUst(double faza, double amp, float* wynik) {
  double pkt[(FALA_ODCINKOW + 1) * 2];
  for (int i = 0; i <= FALA_ODCINKOW; i++) {
    const double u = (double)i / FALA_ODCINKOW;
    pkt[i * 2] = FALA_X0 + (FALA_X1 - FALA_X0) * u;
    pkt[i * 2 + 1] = sin(u * PI * 2 * 1 + faza) * amp;
  }
  probkuj(pkt, FALA_ODCINKOW + 1, false, wynik);
}

}  // namespace twarz
