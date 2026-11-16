# Tiki 2 – druk (16.11)

Wymiary: 66 × 27 × 129 mm (z tyłu 62 mm). Poprzednia wersja miała 46 mm grubości.
STL-e są już obrócone do druku. Wszystko drukuje się z białego PETG, tylko światłowód z przezroczystego TPU.
Model: skrypt `../enclosure/cad/tiki2.csx` (wymiary na górze), bryły w `../enclosure/cad/tiki2_czesci.step`, rendery w `../enclosure/renders/`.

Co się zmieniło względem pierwszej wersji (46 mm):
- Głośnik KS36 (Ø36 × 4,6 mm) leży za płytką pieska, membraną do kratki w plecach.
- Ekran nie ma czarnej ramki. Panel wyjęty z ramki płytki wklejasz szkłem od środka w płytką kieszeń przedniej ścianki, a okno jest w ściance. Płytka C3 leży tuż za panelem, tak jak w module, i trzyma się na zatrzaskach w 4 narożnikach. Taśma owija dolną krawędź płytki, więc jej długość nie ma znaczenia.
- Klawisz MÓW jest na lewym boku, na wysokości ekranu. W prawej ręce naciskasz go kciukiem, w lewej palcem wskazującym. Mikroprzełącznik siedzi w kołysce na plecach.
- Świecąca kreska nad komorami nie ma szczeliny. Od środka ścianka jest tam ścieniona do 0,6 mm, więc biały PETG prześwituje, gdy świecą diody. Lampka z tyłu działa tak samo.
- Kapsuła jest płytsza (komory ok. 13 × 21 × 28 mm) i ma przesunięty ogon. **Stare kapsuły nie pasują**, trzeba wydrukować 7 nowych.
- Nie ma kamery.

## Najpierw: próbka 03 (ok. 20 min)

To wycinek przedniej ścianki z oknem, kieszenią szkła, zatrzaskami płytki C3 i rurkami mikrofonu i diody. Włóż w nią ekran tak jak do głowy, czyli panel szkłem w kieszeń, a za nim płytkę C3 w zatrzaski, i sprawdź:
1. **Obraz wypełnia okno.** Nie widać białej ścianki na obrazie ani szerokiego czarnego paska.
2. **Panel wchodzi w kieszeń** 43,5 × 61,8 mm bez luzu na boki.
3. **Płytka C3 wchodzi w 4 zatrzaski.** Szerszy brzeg (4,6 mm) jest po lewej, taśma na dole. Płytka nie dotyka rurek po prawej, a taśma owija dolną krawędź bez naciągania.

Obraz i okno przyjąłem jak w standardowym panelu 2,4″: szkło 42,7 × 60,3 mm, obraz 36,7 × 49,0 mm, 3,3 mm od górnej krawędzi szkła (koniec bez taśmy). Jeśli obraz jest przesunięty, zmierz odstęp od górnej krawędzi szkła do obrazu i popraw `AA_GORA` w skrypcie (w razie potrzeby też `PANEL_H` i `PANEL_T`).

## Druk

PETG, 0,2 mm, 3 obrysy, 20 % wypełnienia, bez podpór.

| plik | materiał | ile | wymiary | uwagi |
|---|---|---|---|---|
| 01_glowa_przod | PETG biały | 1 | 65 × 95 × 25 | przodem na stole |
| 02_glowa_plecy | PETG biały | 1 | 63 × 95 × 16 | plecami na stole |
| 03_probka_okna | PETG biały | 1 | 60 × 73 × 12 | **najpierw**, przodem na stole |
| 04_kapsula_x7 | PETG biały | 7 | 65 × 27 × 37 | dnem na stole |
| 05_klapka_1..4_x7 | PETG biały | po 7 | 12 × 25 × 3 | licem na stole |
| 06_klawisz_mow | PETG biały | 1 | 18 × 8 × 5 | czapką na stole |
| 07_swiatlowod_tpu | TPU przezroczysty | 1 | Ø4 × 14 | stojąco, 100 % |

## Do kupienia / z szuflady

- **Śruby:**
  - 4 × M2 × 8 do pleców (te same co w poprzedniej wersji; słupki mają 8–14 mm materiału);
  - 1 × M2 × 6 do płytki pieska.
- **Pasek LED** WS2812 96 diod/m: odcinek 5 diod = 52 mm. Przyklej go od środka na przód, diodami do ścianki, nad samym dnem. Diody 1, 2, 4 i 5 wypadają nad komorami 1–4.
  - Trzy przewody (GND, 5V, sygnał) przylutuj **od tyłu płytki pieska** do pinów złącza serwa nr 4 (GPIO17). Od przodu przed złączem jest tylko ok. 3 mm do płytki ekranu.
- **Mikroprzełącznik** 6 × 6 × 5 mm i dwa przewody do pól BOOT.
- **Filament 1,75 mm** na oś klapek, ok. 66 mm na każdą kapsułę.
- **Klej:** cyjanoakrylowy albo B-7000 do szkła panelu, pianka, taśma dwustronna.

## Składanie

1. **Panel ekranu.** Odklej panel od płytki C3, ale nie odrywaj taśmy. Wklej go szkłem w kieszeń przedniej ścianki: klej tylko na czarny brzeg szkła, taśmą w dół.
2. **Płytka C3.** Złóż ją z powrotem za panelem, tak jak była, i wciśnij w zatrzaski w 4 narożnikach. USB-C płytki ekranu zostaje w środku.
3. **Pasek LED.** Przyklej go od środka na przód, nad dnem, diodami do ścianki.
4. **Klawisz MÓW i światłowód.** Klawisz włóż od środka w otwór w lewym boku, kołnierz zostaje w środku. Światłowód włóż od środka w tulejkę po prawej od ekranu.
5. **Płytka pieska.**
   - Przytnij piny złączy serw.
   - Baterię przyklej taśmą w oknie płytki.
   - Włóż płytkę elementami do przodu, USB-C do góry, dolną krawędzią w gniazdo przy dnie, i przykręć 1 × M2 × 6 u góry.
   - Między mikrofonem a rurką daj piankę. Rurka jest pod ekranem po prawej.
6. **Plecy.**
   - Głośnik wciśnij w pierścień, membraną do kratki, kabelki w przerwę u góry pierścienia.
   - Mikroprzełącznik wsuń w kołyskę przy lewym boku, popychaczem w lewo, i przyklej kroplą kleju.
   - Załóż plecy i przykręć 4 × M2 × 8.
   - Sprawdź, czy klawisz MÓW klika.
7. **Kapsuła.** Załóż klapki, przełóż filament przez prawy bok i zawiasy, a nadmiar utnij. Kapsułę wsuwasz pod głowę z prawej strony, aż się zatrzaśnie.

## Do zrobienia w programie

- Firmware pieska:
  - komory 1–4 to diody 1, 2, 4 i 5 paska;
  - kreska świeci przez 0,6 mm białego PETG, więc jasność ustaw wyżej niż przy dyfuzorze.

## Uwagi

- 16.11 (po 13:50): STL-e podmienione. Ząbki i listwa pod dolną krawędzią płytki pieska były przy druku przodem na stole półkami 5,5 mm w powietrzu; mają teraz skosy 45° (pod listwą został tylko występ 2,7 mm, bo to jego spód opiera płytkę). Jeśli wydrukowałeś przód przed 13:50, wydrukuj go jeszcze raz z nowego pliku. Bambu Studio dalej pokazuje „floating cantilever” dla przodu przez sufity otworów (MÓW, USB-C) i zaokrąglenia krawędzi przy stole; to mosty i łagodne skosy.
- Profil do Bambu A1 (PETG Basic, PEI teksturowana): `../enclosure/print/tiki2_glowa_A1.3mf`, jeden komplet bez próbki 03 i światłowodu, ok. 2 h 36 min, 62 g.
- Śruby pleców są przy dolnych i górnych rogach, tam gdzie płytka pieska jest wąska: dół z = 47, góra z = 120. Za szyną płytki było tylko 6,5 mm.
- Kolizje sprawdzone w modelu: 431 par części i elektroniki, bez kolizji. Wyjątek to zawiasy klapek w kapsule (0,5 mm³, tak samo jak w wersji anim).
- STL-e 01 i 04 są po eksporcie zespawane (wierzchołki bliżej niż 0,01 mm połączone), więc wszystkie 10 plików jest szczelnych. Po ponownym `Buduj(true)` uruchom `python3 enclosure/cad/stl_spaw.py <katalog>/*.stl`, a sprawdzisz to `python3 enclosure/cad/stl_szczelnosc.py <katalog>`.
