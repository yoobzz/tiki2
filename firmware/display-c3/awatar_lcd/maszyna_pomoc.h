// maszyna_pomoc.h – pomocnicze funkcje maszyny (wewnętrzne). Każda bierze stan przez
// wartość i oddaje zmienioną kopię, jak zmien()/ustawAktywnosc() w maszyna.js.
#pragma once
#include "maszyna.h"

namespace maszyna {

Stan ustawAktywnosc(Stan s, Aktywnosc a, double teraz);  // zeruje też przejsciowy
Stan zPrzejsciowym(Stan s, stany::WyrazId w, double teraz, double czas);
Stan zKomunikatem(Stan s, const Karta& k, double teraz, double czas);
Stan bezKomunikatu(Stan s);
Stan bezNapisow(Stan s);
Stan ruch(Stan s, double teraz);  // budzi i przesuwa licznik zasypiania
bool przerywalna(const Stan& s);  // myślenie, zapisywanie, analiza zdjęcia

Karta nowaKarta(RodzajKarty r);
Alert nowyAlert(const char* id, RodzajAlertu r, int prio, double teraz);

int znajdzAlert(const Stan& s, const char* id);  // indeks albo -1
Stan dodajAlert(Stan s, const Alert& a);
Stan usunAlert(Stan s, const char* id);

// efekty
void dodaj(Efekty& ef, const Efekt& e);
void dolacz(Efekty& ef, const Efekty& inne);
Efekt efekt(Fx fx);
Efekt efLed(int komora, const char* tryb);
Efekt efWibracja(const char* wzor);
Efekt efMikrofon(bool wl);
Efekt efWyslij(Wiadomosc m);
Efekt efWyslijId(Wiadomosc m, const char* id);

Wynik wynik(const Stan& s);
Wynik wynik(const Stan& s, const Efekty& ef);

}  // namespace maszyna
