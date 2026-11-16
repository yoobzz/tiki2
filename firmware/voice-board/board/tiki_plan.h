// Plan dnia Tiki (leki i zadania) głosem: piesek ma narzędzia MCP self.tiki_plan.*, a sam plan żyje
// na ekranie Tiki (zapisany w jego pamięci). Narzędzie wysyła polecenie na tiki.local:4210
// ({"t":"plan_lek","id":N,...}) i czeka do 2 s na {"t":"plan_wynik","id":N,"wynik":...,"opis":...} na porcie 4211.
// Ekran sam przysyła też opis planu po każdej zmianie i co minutę ({"t":"plan","opis":...}).
// Przypomnienie z ekranu ({"t":"przypomnij","tekst":"czas na lek: magnez"}): dźwięk, a gdy piesek nie rozmawia,
// także zdanie na głos. {"t":"sluchaj"}: mikrofon na ekranie = zacznij rozmowę.
#pragma once

namespace tiki_plan {

void DodajNarzedzia();

// polecenie z sieci (JSON); true, gdy to było polecenie planu
bool Polecenie(const char* json);

}  // namespace tiki_plan
