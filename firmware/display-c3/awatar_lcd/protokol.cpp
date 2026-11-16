// protokol.cpp – SCHEMAT i odczytaj() z protokol.js + zapis efektów jako linii JSON.
#include "protokol.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "json_plaski.h"
#include "utf8.h"

namespace protokol {

using json::Typ;
using json::Wartosc;
using maszyna::TypZdarzenia;
using maszyna::Zdarzenie;

namespace {

enum class Rodzaj : unsigned char { tekst, liczba, calkowita, logiczna, jedenZ, wyraz };

struct Regula {
  const char* pole;
  Rodzaj rodzaj;
  bool opcjonalne;
  double min, max;          // tekst: max = długość
  const char* wartosci;     // jedenZ: "dol|gora"
};

struct Schemat {
  const char* typ;
  TypZdarzenia t;
  Regula reguly[5];
};

constexpr double K = stany::KOMORY;
constexpr Regula TEKST(const char* p, double max, bool opc = false) { return {p, Rodzaj::tekst, opc, 0, max, nullptr}; }
constexpr Regula LICZBA(const char* p, double a, double b, bool opc = false) { return {p, Rodzaj::liczba, opc, a, b, nullptr}; }
constexpr Regula CALK(const char* p, double a, double b, bool opc = false) { return {p, Rodzaj::calkowita, opc, a, b, nullptr}; }
constexpr Regula LOG(const char* p, bool opc = false) { return {p, Rodzaj::logiczna, opc, 0, 0, nullptr}; }
constexpr Regula JEDEN(const char* p, const char* w, bool opc = false) { return {p, Rodzaj::jedenZ, opc, 0, 0, w}; }

const Schemat SCHEMAT[] = {
    {"ptt", TypZdarzenia::ptt, {JEDEN("a", "dol|gora")}},
    {"aparat", TypZdarzenia::aparat, {}},
    {"nagrywanie", TypZdarzenia::nagrywanie, {LOG("wl")}},
    {"komora", TypZdarzenia::komora, {CALK("n", 1, K), LOG("otwarta")}},
    {"dotyk", TypZdarzenia::dotyk, {LICZBA("x", 0, 1), LICZBA("y", 0, 1), JEDEN("gest", "stuk|podwojny|przesun_gora|przesun_dol")}},
    {"bateria", TypZdarzenia::bateria, {LICZBA("poziom", 0, 100), LOG("ladowanie", true)}},
    {"siec", TypZdarzenia::siec, {LOG("ok")}},
    {"poziom", TypZdarzenia::poziom, {JEDEN("zrodlo", "mik|glosnik"), LICZBA("v", 0, 1)}},
    {"lek", TypZdarzenia::lek, {TEKST("id", 40), TEKST("nazwa", 60), TEKST("dawka", 30, true), TEKST("godzina", 5, true), CALK("komora", 1, K)}},
    {"lek_potwierdz", TypZdarzenia::lek_potwierdz, {TEKST("id", 40), LOG("przyjety")}},
    {"lek_pozniej", TypZdarzenia::lek_pozniej, {TEKST("id", 40), LICZBA("za", 10, 7200, true)}},
    {"myslenie", TypZdarzenia::myslenie, {}},
    {"transkrypcja", TypZdarzenia::transkrypcja, {TEKST("tekst", 300)}},
    {"mow", TypZdarzenia::mow, {TEKST("tekst", 600), JEDEN("tryb", "odpowiedz|pamiec", true)}},
    {"mow_koniec", TypZdarzenia::mow_koniec, {}},
    {"zapamietuje", TypZdarzenia::zapamietuje, {}},
    {"zapisane", TypZdarzenia::zapisane, {TEKST("tekst", 300), TEKST("zrodlo", 60, true)}},
    {"zdjecie_wynik", TypZdarzenia::zdjecie_wynik, {TEKST("tekst", 300), CALK("niepewne", 0, 99, true)}},
    {"przypomnienie", TypZdarzenia::przypomnienie, {TEKST("id", 40), TEKST("tekst", 200), TEKST("godzina", 5, true)}},
    {"zamknij", TypZdarzenia::zamknij, {TEKST("id", 40)}},
    {"blad", TypZdarzenia::blad, {TEKST("kod", 12), TEKST("tekst", 120)}},
    {"blad_koniec", TypZdarzenia::blad_koniec, {}},
    {"parowanie", TypZdarzenia::parowanie, {TEKST("kod", 12)}},
    {"sparowano", TypZdarzenia::sparowano, {TEKST("nazwa", 40, true)}},
    {"karta", TypZdarzenia::karta, {}},
    {"radosc", TypZdarzenia::radosc, {}},
    {"stan", TypZdarzenia::stan, {{"wyraz", Rodzaj::wyraz, false, 0, 20, nullptr}}},
    {"sen", TypZdarzenia::sen, {}},
    {"pobudka", TypZdarzenia::pobudka, {}},
};

bool naLiscie(const char* s, const char* lista) {
  const size_t n = strlen(s);
  for (const char* p = lista; *p;) {
    const char* kon = strchr(p, '|');
    const size_t m = kon ? (size_t)(kon - p) : strlen(p);
    if (m == n && !strncmp(p, s, n)) return true;
    if (!kon) break;
    p = kon + 1;
  }
  return false;
}

int indeksWyrazu(const char* klucz) {
  for (int i = 0; i < stany::LICZBA_WYRAZOW; i++)
    if (!strcmp(stany::WYRAZY[i].klucz, klucz)) return i;
  return -1;
}

bool poprawne(const Regula& r, const Wartosc& w) {
  if (w.typ == Typ::brak) return r.opcjonalne;
  switch (r.rodzaj) {
    case Rodzaj::tekst: return w.typ == Typ::tekst && dlugoscZnakow(w.tekst) <= r.max;
    case Rodzaj::liczba: return w.typ == Typ::liczba && isfinite(w.liczba) && w.liczba >= r.min && w.liczba <= r.max;
    case Rodzaj::calkowita:
      return w.typ == Typ::liczba && w.liczba == floor(w.liczba) && w.liczba >= r.min && w.liczba <= r.max;
    case Rodzaj::logiczna: return w.typ == Typ::logiczna;
    case Rodzaj::jedenZ: return w.typ == Typ::tekst && naLiscie(w.tekst, r.wartosci);
    case Rodzaj::wyraz:  // null zdejmuje ręczny wyraz; nieznany klucz odrzucamy (JS przyjmuje każdy tekst)
      return w.typ == Typ::nul || (w.typ == Typ::tekst && dlugoscZnakow(w.tekst) <= r.max && indeksWyrazu(w.tekst) >= 0);
  }
  return false;
}

void przypisz(Zdarzenie& zd, const char* pole, const Wartosc& w) {
  const char* s = w.tekst;
  const double v = w.liczba;
  const bool b = w.logiczna;
  if (!strcmp(pole, "a")) zd.a = s;
  else if (!strcmp(pole, "id")) zd.id = s;
  else if (!strcmp(pole, "nazwa")) zd.nazwa = s;
  else if (!strcmp(pole, "dawka")) zd.dawka = s;
  else if (!strcmp(pole, "godzina")) zd.godzina = s;
  else if (!strcmp(pole, "tekst")) zd.tekst = s;
  else if (!strcmp(pole, "kod")) zd.kod = s;
  else if (!strcmp(pole, "zrodlo")) zd.zrodlo = s;
  else if (!strcmp(pole, "tryb")) zd.tryb = s;
  else if (!strcmp(pole, "gest")) zd.gest = s;
  else if (!strcmp(pole, "wyraz")) zd.wyraz = w.typ == Typ::tekst ? indeksWyrazu(s) : -1;
  else if (!strcmp(pole, "komora")) zd.komora = (int)v;
  else if (!strcmp(pole, "n")) zd.n = (int)v;
  else if (!strcmp(pole, "niepewne")) zd.niepewne = (int)v;
  else if (!strcmp(pole, "poziom")) zd.poziom = v;
  else if (!strcmp(pole, "v")) zd.v = v;
  else if (!strcmp(pole, "za")) zd.za = v;
  else if (!strcmp(pole, "x")) zd.x = v;
  else if (!strcmp(pole, "y")) zd.y = v;
  else if (!strcmp(pole, "otwarta")) zd.otwarta = b;
  else if (!strcmp(pole, "przyjety")) zd.przyjety = b;
  else if (!strcmp(pole, "wl")) zd.wl = b;
  else if (!strcmp(pole, "ok")) zd.ok = b;
  else if (!strcmp(pole, "ladowanie")) zd.ladowanie = b;
}

Odczyt odrzuc(const char* blad) {
  Odczyt o;
  o.ok = false;
  kopiujTekst(o.blad, sizeof(o.blad), blad);
  return o;
}

// String(msg.t).slice(0, 20)
void opisTypu(const Wartosc& t, char* wyj, size_t cap) {
  switch (t.typ) {
    case Typ::tekst: {
      char krotki[4 * 20 + 1];
      size_t n = 0, znaki = 0;
      while (t.tekst[n] && znaki < 20) n += (size_t)bajtyZnaku(t.tekst + n), znaki++;
      memcpy(krotki, t.tekst, n);
      krotki[n] = 0;
      snprintf(wyj, cap, "%s", krotki);
      break;
    }
    case Typ::liczba: snprintf(wyj, cap, "%.15g", t.liczba); break;
    case Typ::logiczna: snprintf(wyj, cap, "%s", t.logiczna ? "true" : "false"); break;
    case Typ::nul: snprintf(wyj, cap, "null"); break;
    case Typ::inne: snprintf(wyj, cap, "[object Object]"); break;
    default: snprintf(wyj, cap, "undefined"); break;
  }
}

const Schemat* znajdzSchemat(const Wartosc& t) {
  if (t.typ != Typ::tekst) return nullptr;
  for (const Schemat& s : SCHEMAT)
    if (!strcmp(s.typ, t.tekst)) return &s;
  return nullptr;
}

}  // namespace

Odczyt odczytaj(char* linia) {
  if (dlugoscZnakow(linia) > LIMIT_ZNAKOW) return odrzuc("wiadomość za długa");
  json::Obiekt obj;
  const json::Wynik w = json::parsuj(linia, obj);
  if (w == json::Wynik::nieJson) return odrzuc("to nie jest JSON");
  if (w == json::Wynik::nieObiekt) return odrzuc("oczekiwany obiekt");
  const Wartosc t = obj.pobierz("t");
  const Schemat* s = znajdzSchemat(t);
  char b[DL_BLEDU];
  if (!s) {
    char typ[96];
    opisTypu(t, typ, sizeof(typ));
    snprintf(b, sizeof(b), "nieznany typ: %s", typ);
    return odrzuc(b);
  }
  if (s->t == TypZdarzenia::karta) return odrzuc("karta: nieobsługiwane na tym urządzeniu");
  Odczyt o;
  o.ok = true;
  o.blad[0] = 0;
  o.zd.t = s->t;
  for (const Regula& r : s->reguly) {
    if (!r.pole) break;
    const Wartosc v = obj.pobierz(r.pole);
    if (!poprawne(r, v)) {
      snprintf(b, sizeof(b), "%s: złe pole \"%s\"", s->typ, r.pole);
      return odrzuc(b);
    }
    if (v.typ != Typ::brak) przypisz(o.zd, r.pole, v);
  }
  return o;
}

}  // namespace protokol
