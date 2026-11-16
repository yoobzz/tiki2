// maszyna_pomoc.cpp – zob. maszyna_pomoc.h.
#include "maszyna_pomoc.h"

#include <string.h>

#include "utf8.h"

namespace maszyna {

Stan ustawAktywnosc(Stan s, Aktywnosc a, double teraz) {
  s.aktywnosc = a;
  s.aktywnaOd = teraz;
  s.maPrzejsciowy = false;
  return s;
}

Stan zPrzejsciowym(Stan s, stany::WyrazId w, double teraz, double czas) {
  s.maPrzejsciowy = true;
  s.przejsciowy = w;
  s.przejsciowyDo = teraz + czas;
  return s;
}

Stan zKomunikatem(Stan s, const Karta& k, double teraz, double czas) {
  s.maKomunikat = true;
  s.komunikat = k;
  s.komunikatDo = teraz + czas;
  return s;
}

Stan bezKomunikatu(Stan s) {
  s.maKomunikat = false;
  return s;
}

Stan bezNapisow(Stan s) {
  s.maNapisy = false;
  s.napisy[0] = 0;
  return s;
}

Stan ruch(Stan s, double teraz) {
  Stan o = s.aktywnosc == Aktywnosc::sen ? ustawAktywnosc(s, Aktywnosc::spokoj, teraz) : s;
  o.ostatniRuch = teraz;
  return o;
}

bool przerywalna(const Stan& s) {
  const Aktywnosc a = s.aktywnosc;
  return a == Aktywnosc::myslenie || a == Aktywnosc::zapamietywanie || a == Aktywnosc::ciekawosc;
}

Karta nowaKarta(RodzajKarty r) {
  Karta k;
  memset(&k, 0, sizeof(k));
  k.rodzaj = r;
  k.poziom = 1;
  return k;
}

Alert nowyAlert(const char* id, RodzajAlertu r, int prio, double teraz) {
  Alert a;
  memset(&a, 0, sizeof(a));
  kopiujTekst(a.id, sizeof(a.id), id);
  a.rodzaj = r;
  a.prio = prio;
  a.utworzony = teraz;
  a.od = teraz;
  a.dane.poziom = 1;
  return a;
}

int znajdzAlert(const Stan& s, const char* id) {
  for (int i = 0; i < s.liczbaAlertow; i++)
    if (!strcmp(s.alerty[i].id, id)) return i;
  return -1;
}

Stan usunAlert(Stan s, const char* id) {
  int n = 0;
  for (int i = 0; i < s.liczbaAlertow; i++) {
    if (strcmp(s.alerty[i].id, id) != 0) s.alerty[n++] = s.alerty[i];
  }
  s.liczbaAlertow = n;
  return s;
}

// Pełna kolejka (więcej niż MAKS_ALERTOW naraz): wypada najstarszy o najniższym priorytecie.
Stan dodajAlert(Stan s, const Alert& a) {
  Stan o = usunAlert(s, a.id);
  if (o.liczbaAlertow >= MAKS_ALERTOW) {
    int naj = 0;
    for (int i = 1; i < o.liczbaAlertow; i++) {
      const Alert& x = o.alerty[i];
      const Alert& y = o.alerty[naj];
      if (x.prio < y.prio || (x.prio == y.prio && x.utworzony < y.utworzony)) naj = i;
    }
    o = usunAlert(o, o.alerty[naj].id);
  }
  o.alerty[o.liczbaAlertow++] = a;
  return o;
}

void dodaj(Efekty& ef, const Efekt& e) {
  if (ef.ile < MAKS_EFEKTOW) ef.e[ef.ile++] = e;
}

void dolacz(Efekty& ef, const Efekty& inne) {
  for (int i = 0; i < inne.ile; i++) dodaj(ef, inne.e[i]);
}

Efekt efekt(Fx fx) {
  Efekt e;
  memset(&e, 0, sizeof(e));
  e.fx = fx;
  e.msg = Wiadomosc::brak;
  return e;
}

Efekt efLed(int komora, const char* tryb) {
  Efekt e = efekt(Fx::led);
  e.komora = komora;
  e.slowo = tryb;
  return e;
}

Efekt efWibracja(const char* wzor) {
  Efekt e = efekt(Fx::wibracja);
  e.slowo = wzor;
  return e;
}

Efekt efMikrofon(bool wl) {
  Efekt e = efekt(Fx::mikrofon);
  e.wl = wl;
  return e;
}

Efekt efWyslij(Wiadomosc m) {
  Efekt e = efekt(Fx::wyslij);
  e.msg = m;
  return e;
}

Efekt efWyslijId(Wiadomosc m, const char* id) {
  Efekt e = efWyslij(m);
  kopiujTekst(e.id, sizeof(e.id), id);
  return e;
}

Wynik wynik(const Stan& s) {
  Wynik w;
  w.stan = s;
  w.efekty.ile = 0;
  return w;
}

Wynik wynik(const Stan& s, const Efekty& ef) {
  Wynik w;
  w.stan = s;
  w.efekty = ef;
  return w;
}

}  // namespace maszyna
