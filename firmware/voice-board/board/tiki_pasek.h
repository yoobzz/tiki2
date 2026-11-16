// Świecąca linia Tiki: pasek WS2812 (96 diod/m, 5 sztuk) za mlecznym dyfuzorem na przodzie obudowy,
// wpięty w złącze serwa (5V, GND, sygnał). Pokazuje:
// - stan rozmowy: łączenie (zielona fala), słucha (lawendowy środek, jaśniej gdy słyszy głos),
//   mówi (niebieska fala), konfiguracja Wi-Fi / aktualizacja (zielone mruganie); w spoczynku zgaszona;
// - lek: bursztynowe pulsowanie diody nad wybraną komorą kapsuły (1-4) – ma pierwszeństwo przed stanem
//   i trwa, dopóki ktoś go nie skasuje (najdłużej 30 min);
// - sygnał: dowolny kolor i efekt na kilka sekund (dla agenta, np. „pokaż na zielono, że się udało”).
// Sterowanie: narzędzia MCP self.light_line.* oraz polecenia UDP 4211:
//   {"t":"komora","n":2}   {"t":"komora","n":0} (kasuje)   {"t":"pasek","r":0,"g":80,"b":0,"efekt":"blysk","s":5}
#pragma once

#include <driver/gpio.h>

namespace tiki_pasek {

void Start(gpio_num_t gpio, int ile);

// wołane przy każdej zmianie stanu urządzenia (z DiodaStanu::OnStateChanged)
void StanUrzadzenia(int stan, bool glos);

// 1..4 = komora z lekiem, 0 = skasuj
void Komora(int n);

// polecenie z sieci (JSON); true, gdy to było polecenie paska
bool Polecenie(const char* json);

}  // namespace tiki_pasek
