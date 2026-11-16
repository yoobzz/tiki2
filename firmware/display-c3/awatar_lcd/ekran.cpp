// ekran.cpp – zob. ekran.h.
#include "ekran.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "rysuj.h"
#include "teksty.h"
#include "utf8.h"

namespace ekran {

using konfig::EKRAN_H;
using konfig::EKRAN_W;
using stany::WyrazId;

namespace {

constexpr int DL_WIERSZA = 128;
constexpr const char* WIELOKROPEK = "..";

struct Wiersz {
  char tekst[DL_WIERSZA];
  Czcionka czcionka;
  bool tytul;
};

// najdłuższy początek tekstu (całe słowa, a gdy słowo się nie mieści – całe znaki) w szerokości
size_t zmiesc(Plotno& p, const char* s, Czcionka c, int szer) {
  char b[DL_WIERSZA];
  size_t ostatniaSpacja = 0, n = 0, dobre = 0;
  while (s[n]) {
    const size_t nast = n + (size_t)bajtyZnaku(s + n);
    if (nast >= sizeof(b)) break;
    memcpy(b, s, nast);
    b[nast] = 0;
    if (p.szerokoscTekstu(b, c) > szer) break;
    if (s[n] == ' ') ostatniaSpacja = n;
    n = nast;
    dobre = n;
  }
  if (!s[n]) return n;
  return ostatniaSpacja > 0 ? ostatniaSpacja : dobre;
}

// zawija tekst w wiersze; zwraca liczbę dopisanych, ucina gdy brak miejsca
int zawin(Plotno& p, const char* s, Czcionka c, int szer, Wiersz* wyj, int wolne, bool& uciete) {
  int ile = 0;
  while (*s && ile < wolne) {
    while (*s == ' ') s++;
    const size_t n = zmiesc(p, s, c, szer);
    if (n == 0) break;
    Wiersz& w = wyj[ile++];
    memcpy(w.tekst, s, n);
    w.tekst[n] = 0;
    w.czcionka = c;
    w.tytul = false;
    s += n;
  }
  while (*s == ' ') s++;
  uciete = uciete || *s;
  return ile;
}

void dodajWielokropek(Plotno& p, Wiersz& w, int szer) {
  char b[DL_WIERSZA];
  size_t n = strlen(w.tekst);
  for (;;) {
    snprintf(b, sizeof(b), "%.*s%s", (int)n, w.tekst, WIELOKROPEK);
    if (p.szerokoscTekstu(b, w.czcionka) <= szer || n == 0) break;
    while (n > 0 && ((unsigned char)w.tekst[n - 1] & 0xc0) == 0x80) n--;
    if (n > 0) n--;
  }
  kopiujTekst(w.tekst, sizeof(w.tekst), b);
}

// czy każde słowo mieści się w szerokości (inaczej tytuł idzie zwykłą, węższą czcionką)
bool slowaSieMieszcza(Plotno& p, const char* s, Czcionka c, int szer) {
  char b[DL_WIERSZA];
  while (*s) {
    while (*s == ' ') s++;
    size_t n = 0;
    while (s[n] && s[n] != ' ' && n + 1 < sizeof(b)) n++;
    memcpy(b, s, n);
    b[n] = 0;
    if (n && p.szerokoscTekstu(b, c) > szer) return false;
    s += n;
  }
  return true;
}

int wierszeKarty(Plotno& p, const teksty::Tresc& t, int szer, Wiersz* wyj) {
  char tytul[teksty::DL_TYTULU + maszyna::DL_KOD + 2];
  if (t.kod[0]) snprintf(tytul, sizeof(tytul), "%s %s", t.tytul, t.kod);
  else snprintf(tytul, sizeof(tytul), "%s", t.tytul);
  bool uciete = false;
  const Czcionka ct = slowaSieMieszcza(p, tytul, Czcionka::tytul, szer) ? Czcionka::tytul : Czcionka::karta;
  int ile = zawin(p, tytul, ct, szer, wyj, konfig::KARTA_WIERSZY, uciete);
  for (int i = 0; i < ile; i++) wyj[i].tytul = true;
  int i = 0;
  for (; i < t.ile && ile < konfig::KARTA_WIERSZY; i++) {
    ile += zawin(p, t.linie[i], Czcionka::karta, szer, wyj + ile, konfig::KARTA_WIERSZY - ile, uciete);
  }
  for (; i < t.ile; i++) uciete = uciete || t.linie[i][0];  // linie, na które zabrakło miejsca
  if (uciete && ile > 0) dodajWielokropek(p, wyj[ile - 1], szer);
  return ile;
}

void rysujKarte(Plotno& p, const maszyna::Karta& k) {
  const teksty::Tresc t = teksty::trescKarty(k);
  const int x = konfig::KARTA_X;
  const int szer = EKRAN_W - x - konfig::STATUS_MARGINES;
  Wiersz w[konfig::KARTA_WIERSZY];
  const int ile = wierszeKarty(p, t, szer, w);
  p.prostokat(x - 2, konfig::KARTA_Y - 1, EKRAN_W - x + 2, EKRAN_H - konfig::KARTA_Y, Kolor::czarny);
  for (int i = 0; i < ile; i++) {
    const int y = konfig::KARTA_Y + i * konfig::KARTA_WIERSZ;
    const bool odwroc = (t.uwaga || t.mocno) && w[i].tytul;
    if (odwroc) {
      p.prostokat(x - 2, y - 1, p.szerokoscTekstu(w[i].tekst, w[i].czcionka) + 4, konfig::KARTA_WIERSZ - 1, Kolor::bialy);
    }
    p.tekst(x, y, w[i].tekst, w[i].czcionka, odwroc ? Kolor::czarny : Kolor::bialy);
  }
}

void ramka(Plotno& p) {
  p.prostokat(0, 0, EKRAN_W, 1, Kolor::bialy);
  p.prostokat(0, EKRAN_H - 1, EKRAN_W, 1, Kolor::bialy);
  p.prostokat(0, 0, 1, EKRAN_H, Kolor::bialy);
  p.prostokat(EKRAN_W - 1, 0, 1, EKRAN_H, Kolor::bialy);
}

void nagrywanie(Plotno& p, const maszyna::Status& s, double czas, bool ogr) {
  ramka(p);
  const int m = konfig::STATUS_MARGINES;
  if (ogr || sin(czas * konfig::REC_MIGANIE) > konfig::REC_PROG_MIGANIA) {
    p.prostokat(m, m, konfig::REC_KROPKA, konfig::REC_KROPKA, Kolor::bialy);
  }
  char czasTxt[12], b[24];
  teksty::czasNagrania(s.sekundyNagrania, czasTxt, sizeof(czasTxt));
  snprintf(b, sizeof(b), "REC %s", czasTxt);
  p.tekst(m + konfig::REC_KROPKA + 3, konfig::STATUS_Y + 1, b, Czcionka::mala, Kolor::bialy);
}

// po prawej jeden, najważniejszy wskaźnik (jak lista w trybie "ekran" w rysuj.js)
void prawyStatus(Plotno& p, const maszyna::Status& s, WyrazId wyraz) {
  char b[32] = "";
  if (s.czeka) snprintf(b, sizeof(b), "czeka %d", s.czeka);
  else if (s.blad && wyraz != WyrazId::blad) snprintf(b, sizeof(b), "! %s", s.kodBledu);
  else if (s.offline && wyraz != WyrazId::offline) snprintf(b, sizeof(b), "bez sieci");
  else if (s.ladowanie) snprintf(b, sizeof(b), "ładuje %d%%", s.bateria);
  else if (s.slabaBateria) snprintf(b, sizeof(b), "%d%%", s.bateria);
  if (!b[0]) return;
  const int w = p.szerokoscTekstu(b, Czcionka::mala);
  const int x = EKRAN_W - konfig::STATUS_MARGINES - w;
  p.prostokat(x - 1, 0, w + 2, konfig::STATUS_Y + p.wysokoscTekstu(Czcionka::mala) + 1, Kolor::czarny);
  p.tekst(x, konfig::STATUS_Y + 1, b, Czcionka::mala, Kolor::bialy);
}

}  // namespace

StanEkranu krokKarty(StanEkranu s, bool jestKarta, bool ograniczony, float dt) {
  const float tempo = dt * (ograniczony ? konfig::KARTA_TEMPO_OGR : konfig::KARTA_TEMPO);
  s.kartaU += ((jestKarta ? 1.0f : 0.0f) - s.kartaU) * (tempo < 1 ? tempo : 1);
  return s;
}

float wagaKotwic(const StanEkranu& s) { return 1 - s.kartaU; }

void rysuj(Plotno& p, const twarz::Poza& poza, const maszyna::Widok& w, double czas, bool ogr, const StanEkranu& s) {
  p.czysc();
  p.jasnosc(poza.jasnosc);
  const float skala = 1 - konfig::KARTA_ZMNIEJSZ * s.kartaU;
  const Rzut r{konfig::TWARZ_CX - konfig::KARTA_PRZESUN * s.kartaU, konfig::TWARZ_CY, konfig::TWARZ_K * skala};
  rysujPoze(p, poza, r);
  if (w.maKarte && s.kartaU > konfig::KARTA_PROG_TEKSTU) rysujKarte(p, w.karta);
  if (w.status.nagrywanie) nagrywanie(p, w.status, czas, ogr);
  prawyStatus(p, w.status, w.wyraz);
  if (poza.blysk > konfig::PROG_BLYSKU) p.prostokat(0, 0, EKRAN_W, EKRAN_H, Kolor::odwroc);
}

}  // namespace ekran
