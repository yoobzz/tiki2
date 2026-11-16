#include <cstdint>
#ifndef _TIKI_MOST_H_
#define _TIKI_MOST_H_

// Most do ekranu Tiki bez Maca: linie logu Xiaozhi ("State: a -> b", ">> tekst", "<< tekst")
// przechwycone hookiem esp_log i wysłane pakietami UDP na tiki.local:4210 w formacie,
// który ekran już zna ("xz I (t) Application: STATE: listening" itd.).

namespace tiki_most {

// instaluje hook logu i uruchamia zadanie wysyłające (raz, przy starcie płytki)
void Start(const char* host, int port);

// gotowa linia (bez "\n") do wysłania; nieblokujące, przy pełnej kolejce gubi
void Wyslij(const char* linia);

// poziomy ust 0..1 z jednej paczki dźwięku (okna po okno_ms); każdy wychodzi do ekranu, gdy jego kawałek
// zaczyna grać: po opoznienie_ms (bufor DMA) i zaraz po poprzedniej paczce
void PoziomyGlosnika(const float* v, int ile, int okno_ms, int opoznienie_ms);

// polecenia z sieci: linie tekstu na UDP port (np. {"t":"serwo","port":1,"kat":90}); obsluga w zadaniu sieci
void SluchajPolecen(int port, void (*obsluga)(const char*));

// co okres_ms linia "xz ... TikiMost: jestem glosnosc=NN": ekran wie, że piesek jest połączony,
// i ustawia pokrętło głośności (glosnosc() 0..100)
void Jestem(int okres_ms, int (*glosnosc)());

// kiedy (esp_timer_get_time, us) głośnik ostatnio grał coś słyszalnego; słowo budzące zaraz po tym to echo własnego głosu
int64_t OstatniDzwiekUs();
void NotujDzwiek();

}  // namespace tiki_most

#endif
