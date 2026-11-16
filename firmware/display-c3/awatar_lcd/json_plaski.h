// json_plaski.h – mały, odporny parser płaskiego obiektu JSON (bez sterty, bez bibliotek).
// Wartości: tekst, liczba, true/false, null. Zagnieżdżony obiekt/tablica jest poprawnie
// pomijany i oznaczany jako "inne" (walidacja pola wtedy go odrzuci).
#pragma once

namespace json {

constexpr int MAKS_POL = 24;

enum class Typ : unsigned char { brak, tekst, liczba, logiczna, nul, inne };

struct Wartosc {
  Typ typ = Typ::brak;
  const char* tekst = nullptr;
  double liczba = 0;
  bool logiczna = false;
};

struct Pole {
  const char* klucz;
  Wartosc w;
};

struct Obiekt {
  Pole pola[MAKS_POL];
  int ile = 0;
  // ostatnie wystąpienie klucza (jak JSON.parse); brak = Typ::brak
  Wartosc pobierz(const char* klucz) const;
};

enum class Wynik : unsigned char { ok, nieJson, nieObiekt };

// Parsuje s W MIEJSCU (teksty są dekodowane i zakańczane zerem w buforze s).
Wynik parsuj(char* s, Obiekt& o);

}  // namespace json
