// emocje.h – mina Tiki z treści wypowiedzi (log pieska z fabrycznym Xiaozhi nie podaje emocji z serwera).
// Proste reguły po polsku: wykrzykniki, pytania, słowa radości, ciekawości, namysłu, przeprosin.
// Gdy płytka z Xiaozhi poda prawdziwą emocję (happy, laughing, thinking...), emocjaZNazwy() ma pierwszeństwo.
// Czysty C++ (test na hoście).
#pragma once
#include "stany.h"

namespace emocje {

// indeks miny (stany::WyrazId) dla zdania; mowienie = neutralnie
stany::WyrazId zTekstu(const char* tekst);
// emocja Xiaozhi (happy, laughing, funny, loving, surprised, curious, thinking, confused, sad, crying, angry, neutral...) -> mina; -1 = nieznana
int zNazwy(const char* nazwa);
// czy po wypowiedzi pokazać krótką radość
bool wesola(stany::WyrazId w);

}  // namespace emocje
