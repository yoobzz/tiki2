// teksty.cpp – zob. teksty.h. Opisujemy fakty i funkcje, nie uczucia urządzenia.
#include "teksty.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "utf8.h"

namespace teksty {

using maszyna::Etap;
using maszyna::Karta;
using maszyna::RodzajKarty;

namespace {

Tresc pusta() {
  Tresc t;
  memset(&t, 0, sizeof(t));
  return t;
}

void tytul(Tresc& t, const char* s) { kopiujTekst(t.tytul, sizeof(t.tytul), s); }

void linia(Tresc& t, const char* s) {
  if (t.ile < MAKS_LINII) kopiujTekst(t.linie[t.ile++], DL_LINII, s);
}

// `${nazwa} ${dawka}`.trim()
void nazwaIDawka(const Karta& k, char* wyj, size_t cap) {
  if (k.dawka[0]) snprintf(wyj, cap, "%s %s", k.nazwa, k.dawka);
  else snprintf(wyj, cap, "%s", k.nazwa);
}

Tresc lek(const Karta& k) {
  Tresc t = pusta();
  char b[DL_LINII];
  if (k.etap == Etap::otwarta) {
    snprintf(b, sizeof(b), "komora %d otwarta", k.komora);
    tytul(t, b);
    nazwaIDawka(k, b, sizeof(b));
    linia(t, b);
    linia(t, "przyjęte?");
    return t;
  }
  if (k.etap == Etap::pomylka) {
    snprintf(b, sizeof(b), "to komora %d", k.otwartaKomora);
    tytul(t, b);
    snprintf(b, sizeof(b), "lek jest w komorze %d", k.komora);
    linia(t, b);
    linia(t, "zamknij tę i otwórz właściwą");
    t.uwaga = true;
    return t;
  }
  snprintf(b, sizeof(b), "lek · %s", k.godzina);
  tytul(t, b);
  nazwaIDawka(k, b, sizeof(b));
  linia(t, b);
  if (k.podpowiedz) snprintf(b, sizeof(b), "najpierw otwórz komorę %d", k.komora);
  else snprintf(b, sizeof(b), "komora %d", k.komora);
  linia(t, b);
  t.mocno = k.poziom > 1;
  return t;
}

Tresc zwykla(const char* ty, const char* l1 = nullptr, const char* l2 = nullptr) {
  Tresc t = pusta();
  tytul(t, ty);
  if (l1) linia(t, l1);
  if (l2) linia(t, l2);
  return t;
}

Tresc zLiczba(const char* wzorTytulu, int liczba, const char* l1 = nullptr) {
  char b[DL_TYTULU];
  snprintf(b, sizeof(b), wzorTytulu, liczba);
  return zwykla(b, l1);
}

Tresc zNazwa(const char* ty, const char* nazwa, const char* dopisek) {
  char b[DL_LINII];
  snprintf(b, sizeof(b), "%s%s", nazwa, dopisek);
  return zwykla(ty, b);
}

Tresc nagranieZapisane(const Karta& k) {
  char czas[12], b[DL_LINII];
  czasNagrania(k.sekundy, czas, sizeof(czas));
  snprintf(b, sizeof(b), "%s · podsumowanie w aplikacji", czas);
  return zwykla("nagranie zapisane", b);
}

Tresc zdjecie(const Karta& k) {
  char b[DL_LINII];
  snprintf(b, sizeof(b), "niepewne: %d", k.liczba);
  return zwykla("zdjęcie", k.tekst, k.liczba ? b : nullptr);
}

Tresc zKodem(Tresc t, const char* kod, bool uwaga) {
  kopiujTekst(t.kod, sizeof(t.kod), kod);
  t.uwaga = uwaga;
  return t;
}

}  // namespace

void czasNagrania(double s, char* wyj, size_t cap) {
  const long m = (long)floor(s / 60);
  const long sek = (long)floor(fmod(s, 60));
  snprintf(wyj, cap, "%02ld:%02ld", m, sek);
}

Tresc trescKarty(const Karta& k) {
  char b[DL_LINII];
  switch (k.rodzaj) {
    case RodzajKarty::lek: return lek(k);
    case RodzajKarty::lek_ok: return zNazwa("zapisane", k.nazwa, " · przyjęte");
    case RodzajKarty::lek_pominiety: return zNazwa("zapisane", k.nazwa, " · pominięte");
    case RodzajKarty::lek_pozniej: return zLiczba("przypomnę za %d min", k.liczba);
    case RodzajKarty::komora_poza_planem: return zLiczba("komora %d otwarta", k.komora, "poza harmonogramem · zapisane");
    case RodzajKarty::przypomnienie:
      if (k.godzina[0]) snprintf(b, sizeof(b), "przypomnienie · %s", k.godzina);
      return zwykla(k.godzina[0] ? b : "przypomnienie", k.tekst);
    case RodzajKarty::blad:
      snprintf(b, sizeof(b), "błąd · %s", k.kod);
      return zKodem(zwykla(b, k.tekst, "spróbuj jeszcze raz"), "", true);
    case RodzajKarty::bateria_krytyczna:
      snprintf(b, sizeof(b), "bateria %d%%", k.liczba);
      return zKodem(zwykla(b, "podłącz ładowarkę", "przypomnienia o lekach działają do końca"), "", true);
    case RodzajKarty::bateria: return zLiczba("bateria %d%%", k.liczba, "ekran przygaszony");
    case RodzajKarty::parowanie: return zKodem(zwykla("łączenie z telefonem", "wpisz w aplikacji kod"), k.kod, false);
    case RodzajKarty::sparowano: return zwykla("połączono", k.nazwa);
    case RodzajKarty::pamiec:
      snprintf(b, sizeof(b), "źródło: %s", k.nazwa);
      return zwykla("zapisane w pamięci", k.tekst, b);
    case RodzajKarty::zdjecie_analiza: return zwykla("zdjęcie", "analizuję");
    case RodzajKarty::zdjecie: return zdjecie(k);
    case RodzajKarty::zdjecie_offline: return zwykla("zdjęcie zapisane", "przeanalizuję po połączeniu");
    case RodzajKarty::offline: return zwykla("bez sieci", "działa: leki, przypomnienia, notatki", "resztę wyślę po połączeniu");
    case RodzajKarty::online: return zwykla("sieć wróciła");
    case RodzajKarty::zapisane_lokalnie: return zwykla("zapisane na urządzeniu", "wyślę po połączeniu");
    case RodzajKarty::nagrywanie_start: return zwykla("nagrywam", "wciśnij nagrywanie jeszcze raz, żeby skończyć");
    case RodzajKarty::nagrywanie_stop: return nagranieZapisane(k);
    case RodzajKarty::dzisiaj: return zwykla("dzisiaj", "12:00 · lek, komora 2", "18:00 · wysłać projekt");
    default: return zwykla(k.tekst);
  }
}

}  // namespace teksty
