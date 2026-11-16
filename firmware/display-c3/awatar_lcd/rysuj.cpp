// rysuj.cpp – zob. rysuj.h. Ekran jest 1-bitowy, więc krycie (a) przechodzi przez progi:
// pełne -> zwykły znaczek, słabe -> kropkowany kontur, poniżej -> niewidoczny.
#include "rysuj.h"

#include <math.h>

#include "config.h"

using twarz::Cecha;
using twarz::N;

namespace {

constexpr float DLUGOSC_MIN = 1e-3f;

struct Pkt {
  float x, y;
};

void naPiksele(const Cecha& c, const Rzut& r, Pkt* wyj) {
  for (int i = 0; i < N; i++) wyj[i] = Pkt{r.cx + c.pkt[i * 2] * r.k, r.cy + c.pkt[i * 2 + 1] * r.k};
}

void wypelnij(Plotno& p, const Pkt* pk) {
  Pkt s{0, 0};
  for (int i = 0; i < N; i++) {
    s.x += pk[i].x;
    s.y += pk[i].y;
  }
  s.x /= N;
  s.y /= N;
  for (int i = 0; i < N; i++) {
    const Pkt& a = pk[i];
    const Pkt& b = pk[(i + 1) % N];
    p.trojkat(s.x, s.y, a.x, a.y, b.x, b.y, Kolor::bialy);
  }
}

void odcinekGruby(Plotno& p, const Pkt& a, const Pkt& b, float pol) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  const float d = sqrtf(dx * dx + dy * dy);
  if (d < DLUGOSC_MIN) return;
  const float nx = -dy / d * pol, ny = dx / d * pol;
  p.trojkat(a.x + nx, a.y + ny, b.x + nx, b.y + ny, b.x - nx, b.y - ny, Kolor::bialy);
  p.trojkat(a.x + nx, a.y + ny, b.x - nx, b.y - ny, a.x - nx, a.y - ny, Kolor::bialy);
}

void obrys(Plotno& p, const Pkt* pk, float grubosc) {
  const float pol = grubosc / 2;
  for (int i = 0; i < N; i++) {
    p.kolo(pk[i].x, pk[i].y, pol, Kolor::bialy);
    odcinekGruby(p, pk[i], pk[(i + 1) % N], pol);
  }
}

// słaby znaczek: pojedyncze piksele co KROK_KROPEK wzdłuż pętli
void kropkowany(Plotno& p, const Pkt* pk) {
  float doNast = 0;
  for (int i = 0; i < N; i++) {
    const Pkt& a = pk[i];
    const Pkt& b = pk[(i + 1) % N];
    const float d = hypotf(b.x - a.x, b.y - a.y);
    float s = doNast;
    for (; s <= d; s += konfig::KROK_KROPEK) {
      const float u = d > DLUGOSC_MIN ? s / d : 0;
      p.piksel((int)floorf(a.x + (b.x - a.x) * u), (int)floorf(a.y + (b.y - a.y) * u), Kolor::bialy);
    }
    doNast = s - d;
  }
}

}  // namespace

void rysujCeche(Plotno& p, const Cecha& c, const Rzut& r) {
  if (c.a < konfig::PROG_SLABY) return;
  Pkt pk[N];
  naPiksele(c, r, pk);
  if (c.a < konfig::PROG_PELNY) {
    kropkowany(p, pk);
    return;
  }
  const float wyp = c.wyp < 1 ? c.wyp : 1;
  if (wyp * c.a >= konfig::PROG_PELNY) wypelnij(p, pk);
  const float grubosc = c.szer * r.k;
  obrys(p, pk, grubosc > konfig::MIN_GRUBOSC ? grubosc : konfig::MIN_GRUBOSC);
}

void rysujPoze(Plotno& p, const twarz::Poza& poza, const Rzut& r) {
  rysujCeche(p, poza.oczy[0], r);
  rysujCeche(p, poza.oczy[1], r);
  rysujCeche(p, poza.usta, r);
  for (int i = 0; i < poza.liczbaDodatkow; i++) rysujCeche(p, poza.dodatki[i], r);
}
