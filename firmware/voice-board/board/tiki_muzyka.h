// Muzyka ze Spotify przez Maca: librespot na Macu (głośnik „Tiki” w aplikacji Spotify) koduje dźwięk do Opus
// 24 kHz mono, ramki 60 ms, i wysyła każdą ramkę osobnym pakietem UDP na port 4212 pieska
// (osobny most na komputerze, nie ma go w tym repo). Piesek wkłada ramki do tej samej kolejki dekodera,
// którą gra głos z serwera – tylko gdy nie rozmawia (w rozmowie muzyka milknie i sama wraca po niej).
#pragma once

namespace tiki_muzyka {

void Start(int port);

// czy w ostatnich sekundach przyszła muzyka (wtedy dźwięk głośnika to muzyka, nie głos Tiki)
bool Gra();

void DodajNarzedzia();

}  // namespace tiki_muzyka
