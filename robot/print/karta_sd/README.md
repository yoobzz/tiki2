# Gotowe pliki na kartę SD (Bambu Lab A1)

Te pliki są już pocięte: drukarka czyta je z karty SD i drukuje bez komputera i bez telefonu. Na jej ekranie widać miniaturę płyty, czas i zużycie filamentu.

Wszystko w jednym kolorze (biały PETG), ustawione na szybki druk:

| plik | co jest na płycie | czas | PETG |
|---|---|---|---|
| `tiki_1_probka_serwa.gcode.3mf` | próbka gniazda serwa, **najpierw** | 17 min | 5 g |
| `tiki_2_robot.gcode.3mf` | korpus, pokrywa, 2 nogi, szyja, opaska z uszami na Tiki 2 | 4 h 08 min | 167 g |
| `tiki_3_nowa_glowa.gcode.3mf` | **tylko jeśli chcesz nową głowę** zamiast Tiki 2: przód, plecy, klawisz MÓW, opaska z uszami | 1 h 36 min | 55 g |

Do robota z Tiki 2 jako głową wystarczą pliki 1 i 2. Najpierw wydrukuj próbkę i sprawdź, czy serwo dobrze w nią wchodzi (opis w `../../README.md`, „Próbka serwa przed korpusem”). Jeśli coś nie pasuje, najpierw trzeba poprawić gniazdo w `../../cad/robot.py` i pociąć pliki jeszcze raz.

Przed drukiem sprawdź, czy płyta PEI leży równo i jest czysta. Jeśli przy pierwszej warstwie któraś część się odklei, przerwij wydruk.

## Jak je wgrać na kartę

**MacBookiem** (albo dowolnym komputerem):
1. Pobierz pliki `.gcode.3mf` z tego folderu na GitHubie (otwórz plik, przycisk pobierania).
2. Wyjmij kartę z drukarki i włóż ją do Maca (czytnik kart albo czytnik USB-C).
3. W Finderze przeciągnij pliki do głównego folderu karty, nie do podfolderu.
4. Wysuń kartę (ikona przy jej nazwie w Finderze) i włóż ją do drukarki.

Stacja na NUC-u (`../../../stacja/`, polecenie `tiki-karta`) robi to samo i dodatkowo sprawdza sumy kontrolne, ale nie jest potrzebna.

## Druk

Na ekranie drukarki: karta SD → wybierz plik → załaduj właściwy filament → Drukuj.

Ustawienia w plikach: Bambu Lab A1, dysza 0,4 mm, warstwa 0,28 mm, 3 obrysy, 15 % wypełnienia, bez podpór, płyta **Textured PEI** (stół 70 °C). Filament: profil Bambu PETG HF z dyszą na 250 °C (pierwsza warstwa 245 °C) i przepływem do 18 mm³/s, czyli ścianki i wypełnienie idą do ok. 150 mm/s. To zakres, który SUNLU podaje dla PETG High Speed Matte: 240–250 °C przy 100–300 mm/s, stół 70–80 °C. W drukarce ustaw zewnętrzną szpulę na PETG. PETG chłonie wilgoć, więc szpulę, która długo leżała otwarta, wysusz przed drukiem.

Skąd ten czas: na ustawieniach standardowych (0,2 mm, PETG Basic, 13 mm³/s) sam robot trwałby 5 h 21 min. Ścianki korpusu (2,2 mm) i nóg drukują się pełne przy każdych ustawieniach, a korpus to ponad połowa plastiku. Dalsze skracanie wymagałoby cieńszych ścianek w CAD, a na nich trzymają się serwa.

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
