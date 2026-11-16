// ekran.h – kompozycja klatki 128x64 jak tryb "oled" w src/web/rysuj.js:
// twarz, karta po prawej (twarz maleje i ucieka w lewo), wskaźniki niezależne od mimiki
// (nagrywanie: ramka, kropka, "REC mm:ss"; po prawej: czeka / błąd / bez sieci / bateria),
// migawka jako odwrócenie ekranu. Czysty C++ (płótno z zewnątrz).
#pragma once
#include "maszyna.h"
#include "plotno.h"
#include "twarz.h"

namespace ekran {

struct StanEkranu {
  float kartaU = 0;  // 0 = pełna twarz, 1 = twarz z kartą
};

// Nowy stan płynnego przejścia do karty (po czasie dt).
StanEkranu krokKarty(StanEkranu s, bool jestKarta, bool ograniczony, float dt);

// Przesunięcie dodatków pod ekran poziomy: pełne przy samej twarzy, zero przy karcie.
float wagaKotwic(const StanEkranu& s);

void rysuj(Plotno& p, const twarz::Poza& poza, const maszyna::Widok& w, double czas, bool ograniczony,
           const StanEkranu& s);

}  // namespace ekran
