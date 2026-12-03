// Robot „Tiki na kołach” (robot/ w tym repo): piesek wysyła polecenia tekstowe do Arduino Uno
// po UART (tylko TX, 38400 8N1) z jednego złącza serwa. Uno balansuje sam, piesek tylko mówi, co robić:
//   J <jazda -100..100> <skręt -100..100> <ms>   jazda przez tyle ms, potem robot sam staje
//   S                                            stop
//   P taniec|uklon                               gest kołami (robot nie ma nóg)
//   L stan|wyl|tecza|mowa|sluch|mysli|kolor r g b   światła pod pokrywą
//   E <emocja>                                   reakcja na emocję z serwera (kolor i mały ruch)
// Narzędzia MCP self.robot.* dla agenta; stan rozmowy i emocje idą do robota same.
// Polecenia z sieci (UDP 4211): {"t":"robot","c":"J 60 0 1500"} wysyła linię c bez zmian (do testów z komputera).
#pragma once

#include <driver/gpio.h>

namespace tiki_robot {

void Start(gpio_num_t tx, int baud);

// gotowa linia polecenia (bez "\n"); bez Start() nic nie robi
void Wyslij(const char* linia);

// zmiana stanu rozmowy (z DiodaStanu::OnStateChanged): słucha / mówi / myśli -> światła robota
void StanUrzadzenia(int stan);

// emocja z serwera (llm emotion), np. "happy"
void Emocja(const char* emocja);

void DodajNarzedzia();

// {"t":"robot","c":"..."}; true, gdy to było polecenie robota
bool Polecenie(const char* json);

}  // namespace tiki_robot
