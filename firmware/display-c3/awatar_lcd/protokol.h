// protokol.h – port src/core/protokol.js: jedna wiadomość JSON na linię.
// {"t":"ptt","a":"dol"}  {"t":"lek","id":"m1","nazwa":"metformina","dawka":"500 mg","godzina":"12:00","komora":2}
// Walidacja na granicy systemu: nieznany typ albo złe pola = odrzucenie z opisem błędu
// (te same komunikaty co w JS). Parser obsługuje płaski obiekt JSON bez dodatkowych bibliotek.
#pragma once
#include <stddef.h>

#include "maszyna.h"

namespace protokol {

constexpr int LIMIT_ZNAKOW = 4096;  // jak protokol.js
constexpr int DL_BLEDU = 96;

struct Odczyt {
  bool ok;
  maszyna::Zdarzenie zd;
  char blad[DL_BLEDU];
};

// Dekoduje linię W MIEJSCU (teksty zdarzenia wskazują na bufor linii, ważne do następnej linii).
Odczyt odczytaj(char* linia);

// Efekt maszyny jako linia JSON (wiadomość "wyslij" albo {"fx":...}). Zwraca długość.
size_t efektJakoJson(const maszyna::Efekt& e, char* wyj, size_t cap);

// {"t":"odrzucone","blad":"..."}
size_t bladJakoJson(const char* blad, char* wyj, size_t cap);

// Zapis tekstu jako łańcucha JSON (z cudzysłowami, ze znakami ucieczki).
size_t tekstJson(const char* s, char* wyj, size_t cap);

}  // namespace protokol
