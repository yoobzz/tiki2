# Gotowe pliki na kartę SD (Bambu Lab A1)

Te pliki są już pocięte: drukarka czyta je z karty SD i drukuje bez komputera i bez telefonu. Na jej ekranie widać miniaturę płyty, czas i zużycie filamentu.

Wszystko jest w jednym kolorze (biały PETG), a cały robot mieści się na jednej płycie:

| plik | co jest na płycie | czas | PETG |
|---|---|---|---|
| `tiki_1_probka_serwa.gcode.3mf` | próbka gniazda serwa, **najpierw** | 20 min | 5 g |
| `tiki_2_wszystko.gcode.3mf` | korpus, pokrywa, 2 nogi, szyja, opaska z uszami na Tiki 2, nowa głowa (przód, plecy, klawisz MÓW) i opaska z uszami na nową głowę | 7 h 16 min | 215 g |

Najpierw wydrukuj próbkę i sprawdź, czy serwo dobrze w nią wchodzi (opis w `../../README.md`, „Próbka serwa przed korpusem”). Jeśli coś nie pasuje, najpierw trzeba poprawić gniazdo w `../../cad/robot.py` i pociąć pliki jeszcze raz, a dopiero potem puszczać 7-godzinny wydruk.

W pliku 2 części stoją do 2 mm od krawędzi stołu. Przed drukiem sprawdź, czy płyta PEI leży równo i jest czysta na całej powierzchni. Pierwsza warstwa trwa ok. 40 minut: jeśli któraś część się odklei, przerwij wydruk.

Na szpuli musi być co najmniej ok. 230 g filamentu.

## Jak je wgrać na kartę

**Stacją na NUC-u** (`../../../stacja/`):
1. Wyjmij kartę z drukarki i włóż ją do NUC-a (czytnik kart albo czytnik USB).
2. Kliknij dwa razy ikonę **Wydruki Tiki na kartę SD** na pulpicie NUC-a. Możesz też napisać na telefonie do stacji „wgraj wydruki na kartę”.
3. Gdy zobaczysz „Karta odmontowana”, wyjmij kartę i włóż ją do drukarki.

Stacja pobiera najnowsze pliki z GitHuba, kopiuje je do głównego folderu karty, sprawdza sumy kontrolne i odmontowuje kartę. Pendrive z instalatorem stacji pomija.

**Dowolnym komputerem:** skopiuj pliki `.gcode.3mf` do głównego folderu karty.

## Druk

Na ekranie drukarki: karta SD → wybierz plik → załaduj właściwy filament → Drukuj.

Ustawienia w plikach: Bambu Lab A1, dysza 0,4 mm, PETG Basic (245 °C), płyta **Textured PEI** (stół 70 °C), warstwa 0,2 mm, 3 obrysy, 20 % wypełnienia, bez podpór. Przepływ jest ograniczony do 13 mm³/s, czyli najwyżej ok. 155 mm/s.

Pasuje to do SUNLU PETG High Speed Matte. Producent podaje dla niego 240–250 °C przy 100–300 mm/s oraz stół 70–80 °C. W drukarce ustaw zewnętrzną szpulę na PETG. PETG chłonie wilgoć, więc jeśli szpula leżała długo otwarta, wysusz ją przed 7-godzinnym wydrukiem. Na innej płycie zmień ją w drukarce albo przytnij pliki jeszcze raz z inną płytą.

Pliki przyciąłem w OrcaSlicer 2.5.3 na oficjalnych profilach Bambu dla A1, z oficjalnym G-code startowym A1 (poziomowanie, czyszczenie dyszy). Sprawdziłem, że wszystkie ruchy z wytłaczaniem mieszczą się na stole 256 × 256 mm, a sumy MD5 G-code się zgadzają. Na prawdziwej A1 jeszcze ich nie drukowałem: przy pierwszym wydruku patrz na pierwszą warstwę.

## Jak powstały

| plik | co robi |
|---|---|
| `tnij.sh` | tnie płyty z `../../stl/` w OrcaSlicerze (wiersz poleceń, Nix: `nix shell nixpkgs#orca-slicer nixpkgs#xvfb-run`) |
| `profile_orca.py` | spłaszcza profile Bambu z OrcaSlicera (inherits, include) dla trybu wiersza poleceń |
| `miniatury_sd.py` | renderuje miniatury płyt w Blenderze (pakiet `bpy`) z siatek zapisanych w plikach |
| `wykoncz.py` | dokłada miniatury, kolor filamentu i kod modelu A1, nie ruszając G-code |
| `LISTA.txt` | sumy SHA-256 plików (`sha256sum -c LISTA.txt`); według niej stacja pobiera pliki |

Po zmianie STL: `bash tnij.sh`, `python miniatury_sd.py`, `python3 wykoncz.py`, `sha256sum *.gcode.3mf > LISTA.txt`.
