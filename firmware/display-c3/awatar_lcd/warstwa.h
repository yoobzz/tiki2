// warstwa.h – elementy interfejsu Tiki rysowane pod twarzą (orbita, przyciski, pierścień, ikony, słowo).
// Wypełnia je ui_tiki.cpp, rysuje ekran_rgb.cpp wiersz po wierszu. Czysty C++ (test na hoście).
#pragma once
#include <stdint.h>

namespace warstwa {

enum class Rodzaj : uint8_t { kolo, luk, ikona, napis };
enum class Kolor : uint8_t { tusz, akcent, tlo, nagr, piasek };  // piasek: kolor tabletki (stały)

struct Element {
  Rodzaj rodzaj = Rodzaj::kolo;
  float x = 0, y = 0;     // kolo/luk: środek; ikona: lewy górny róg; napis: środek w poziomie, środek w pionie
  float promien = 0;      // kolo, luk
  float grubosc = 0;      // kolo: 0 = wypełnione; luk: grubość kreski
  float kat0 = 0, kat1 = 0;  // luk: od góry zgodnie z zegarem, w radianach (kat1 może być > 2π)
  Kolor kolor = Kolor::tusz;
  float alfa = 1;
  const uint8_t* maska = nullptr;  // ikona: maska krycia ikony::ROZMIAR²
  char tekst[24] = {0};            // napis
  bool duzy = false;               // napis większą czcionką
};

constexpr int MAKS = 80;  // tydzień potrzebuje 72 (pomiar test_host 13.11); mniej = ucięte kropki

struct Warstwa {
  Element e[MAKS];
  int ile = 0;
  uint32_t wersja = 0;  // zmiana = trzeba przerysować obszar warstwy
};

}  // namespace warstwa
