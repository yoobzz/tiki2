// plotno.cpp – wspólne wypełnianie figur zmiennoprzecinkowych (reguła środka piksela).
#include "plotno.h"

#include <math.h>

namespace {

constexpr float SRODEK = 0.5f;

float minF(float a, float b) { return a < b ? a : b; }
float maxF(float a, float b) { return a > b ? a : b; }

// piksele x, których środek leży w [xl, xr]
void zakres(float xl, float xr, int& a, int& b) {
  a = (int)ceilf(xl - SRODEK);
  b = (int)floorf(xr - SRODEK);
}

}  // namespace

void Plotno::odcinekPrzyciety(int x0, int x1, int y, Kolor k) {
  if (y < 0 || y >= wysokosc() || x1 < 0 || x0 >= szerokosc() || x0 > x1) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= szerokosc()) x1 = szerokosc() - 1;
  odcinek(x0, x1, y, k);
}

void Plotno::piksel(int x, int y, Kolor k) { odcinekPrzyciety(x, x, y, k); }

void Plotno::prostokat(int x, int y, int w, int h, Kolor k) {
  for (int r = y; r < y + h; r++) odcinekPrzyciety(x, x + w - 1, r, k);
}

void Plotno::kolo(float cx, float cy, float r, Kolor k) {
  if (r <= 0) return;
  const int y0 = (int)ceilf(cy - r - SRODEK);
  const int y1 = (int)floorf(cy + r - SRODEK);
  for (int y = y0; y <= y1; y++) {
    const float dy = (float)y + SRODEK - cy;
    const float d2 = r * r - dy * dy;
    if (d2 < 0) continue;
    const float pol = sqrtf(d2);
    int a, b;
    zakres(cx - pol, cx + pol, a, b);
    odcinekPrzyciety(a, b, y, k);
  }
}

void Plotno::trojkat(float x0, float y0, float x1, float y1, float x2, float y2, Kolor k) {
  const float xs[3] = {x0, x1, x2};
  const float ys[3] = {y0, y1, y2};
  const int ya = (int)ceilf(minF(y0, minF(y1, y2)) - SRODEK);
  const int yb = (int)floorf(maxF(y0, maxF(y1, y2)) - SRODEK);
  for (int y = ya; y <= yb; y++) {
    const float yc = (float)y + SRODEK;
    float xl = INFINITY, xr = -INFINITY;
    for (int i = 0; i < 3; i++) {
      const int j = (i + 1) % 3;
      const float ay = ys[i], by = ys[j];
      if ((yc < ay && yc < by) || (yc > ay && yc > by) || ay == by) continue;
      const float x = xs[i] + (xs[j] - xs[i]) * (yc - ay) / (by - ay);
      xl = minF(xl, x);
      xr = maxF(xr, x);
    }
    if (xl > xr) continue;
    int a, b;
    zakres(xl, xr, a, b);
    odcinekPrzyciety(a, b, y, k);
  }
}

// cienka linia 1 px: krok po dłuższej osi
void Plotno::linia(float x0, float y0, float x1, float y1, Kolor k) {
  const float dx = x1 - x0, dy = y1 - y0;
  const int krokow = (int)ceilf(maxF(fabsf(dx), fabsf(dy)));
  if (krokow == 0) {
    piksel((int)floorf(x0), (int)floorf(y0), k);
    return;
  }
  for (int i = 0; i <= krokow; i++) {
    const float u = (float)i / krokow;
    piksel((int)floorf(x0 + dx * u), (int)floorf(y0 + dy * u), k);
  }
}
