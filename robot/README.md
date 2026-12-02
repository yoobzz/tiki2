# Tiki na nogach

Robot kołowo-nożny z Tiki jako głową. Balansuje na dwóch żółtych silnikach TT, a dwa serwa MG996R w biodrach podnoszą, opuszczają i przechylają korpus. Głową jest gotowy Tiki 2 wsunięty na szyję jak na kapsułę albo nowa głowa z ekranem leżącym poziomo. Tiki mówi robotowi, co ma robić (jedź, kucnij, zatańcz), a robot reaguje światłem i nogami na to, czy Tiki słucha, mówi albo się cieszy. Mózgiem balansu jest Arduino Uno z Sensor Shield v5.0, silnikami kręci L298N.

![Tiki 2 na robocie](renders/tiki2.png)

| | |
|---|---|
| ![nowa głowa](renders/nowa.png) | ![w środku](renders/srodek.png) |
| ![z tyłu: L298N na plecach](renders/tyl.png) | |

Pierwsze szkice: [stoi](renders/koncept_1.jpg), [skręca](renders/koncept_2.jpg), [przysiad](renders/koncept_3.jpg).

## Co jest gdzie

| folder | co |
|---|---|
| `print/karta_sd/` | **pocięte pliki na kartę SD drukarki A1** (`.gcode.3mf`), stacja na NUC-u kopiuje je na kartę |
| `print/` | gotowe projekty Bambu Studio dla A1 (PETG, 0,2 mm), do druku z telefonu przez MakerWorld i Bambu Handy |
| `stl/` | części do druku, już obrócone na stół |
| `cad/robot.py` | cały model w CadQuery: wymiary na górze, `python robot.py` robi STL i `robot_czesci.step` |
| `cad/zlozenie/` | te same części w układzie robota (do renderów) |
| `cad/render_robot.py` | rendery złożenia w Blenderze (Cycles) |
| `firmware/tiki_nogi/` | balans na Arduino Uno |
| `../firmware/voice-board/` | Tiki: narzędzia `self.robot.*` (plik `tiki_robot.cc`, włączone przez `TIKI_ROBOT 1`) |
| `BOM.csv` | lista części |

## Części

Elektronika (to, co już masz):
- 2 × silnik TT 1:48 z kołem 65 mm,
- sterownik L298N (czerwony moduł 43 × 43 mm),
- Arduino Uno z nakładką Sensor Shield v5.0 (przy każdym pinie ma wtyki G/V/S, do tego złącza IIC i COM),
- MPU-6050 na płytce GY-521,
- 2 × MG996R z orczykami i wkrętami z zestawu,
- 2 × ogniwo 18650 bez koszyka (koszyk jest wydrukowany w korpusie),
- pasek WS2812, 8 diod (96/m albo 60/m, byle 8 sztuk zmieściło się na 84 mm),
- Tiki 2 albo elektronika Tiki do nowej głowy.

Sensor Shield to nie sterownik silników, tylko wygodne wyprowadzenie pinów. Silnikami kręci L298N.

Jedna rzecz do dokupienia: **przetwornica step-down 5–6 V / 3 A** (LM2596, XL4015 albo podobna, ok. 10–15 zł). Serwa MG996R ciągną w szczycie 1–2 A. Stabilizatory na Uno i na L298N dają po ok. 0,5 A, więc bez przetwornicy Uno resetowałoby się przy każdym ruchu nóg.

Drobnica:

| co | ile | gdzie |
|---|---|---|
| śruba M3 × 30 z nakrętką | 4 | silnik TT do nogi (zwykle są w zestawie z silnikami) |
| wkręt M3 × 12 do plastiku | 4 | pokrywa do korpusu |
| wkręt M3 × 10 | 2 | szyja do pokrywy (od środka) |
| śruba M3 × 8 + nakrętka + podkładka | 4 | styki ogniw |
| wkręt M3 × 6 | 4 | Arduino Uno |
| wkręt M3 × 8 | 4 | L298N na plecach |
| wkręt M2,5 × 6 | 2 | GY-521 |
| przewody żeńsko-żeńskie (dupont), 22–24 AWG do zasilania | | |
| taśma dwustronna | | przetwornica, pasek LED |
| opcjonalnie: włącznik kołyskowy 15 × 21 mm | 1 | z tyłu korpusu jest pod niego zaślepka 0,6 mm do wyłamania |
| opcjonalnie: 2 × rezystor 10 kΩ | 2 | pomiar baterii na A0 (polecenie `BAT 1`) |

## Druk

PETG, 0,2 mm, 3 obrysy, 15–20 % wypełnienia, **bez podpór**. Części leżą w STL tak, jak mają leżeć na stole.

### Z karty SD (najprościej)

W `print/karta_sd/` są gotowe, pocięte pliki dla A1: drukarka drukuje je prosto z karty SD. Wszystko w jednym kolorze, na szybkich ustawieniach: próbka serwa (17 min), robot (4 h 08 min, 167 g PETG) i osobno, jeśli chcesz, nowa głowa (1 h 36 min). Kartę włóż do NUC-a ze stacją (`../stacja/`) i kliknij na pulpicie **Wydruki Tiki na kartę SD** (albo napisz do stacji z telefonu „wgraj wydruki na kartę”). Potem włóż kartę do drukarki i wybierz plik na jej ekranie. Szczegóły są w `print/karta_sd/README.md`.

### Bez komputera (telefon + Bambu Handy)

W `print/` są gotowe projekty Bambu Studio dla A1: PETG Basic, płyta PEI teksturowana, ustawienia jak przy Tiki 2. Każdy plik to jedna płyta z częściami już ułożonymi na stole:

| plik | co | kolor |
|---|---|---|
| `tiki_nogi_A1_1_probka_serwa.3mf` | próbka gniazda serwa, **najpierw** (ok. 15 min) | dowolny |
| `tiki_nogi_A1_2_korpus_pokrywa_nogi.3mf` | korpus, pokrywa, 2 nogi | jasny |
| `tiki_nogi_A1_3_czerwone.3mf` | szyja i obie opaski z uszami | czerwony |
| `tiki_nogi_A1_4_probka_okna.3mf` | nowa głowa: próbka okna (tylko jeśli robisz nową głowę) | dowolny |
| `tiki_nogi_A1_5_nowa_glowa.3mf` | nowa głowa: przód, plecy, klawisz MÓW | jasny |

Bambu Handy nie tnie plików z pamięci telefonu, ale drukuje modele z MakerWorld. Dlatego:
1. Zapisz pliki `.3mf` w telefonie.
2. W przeglądarce telefonu wejdź na makerworld.com, zaloguj się tym samym kontem co w Bambu Handy i wybierz **Upload**. Jeśli strona nie pozwala wgrywać na telefonie, włącz w przeglądarce „wersję na komputer”.
3. Pliki `.3mf` dodaj jako **profile wydruku** (Print Profile), a widoczność modelu ustaw na **prywatną**.
4. W Bambu Handy otwórz model (MakerWorld, Twoje modele), wybierz płytę i **Drukuj**. Chmura tnie ją pod Twoją drukarkę.

Te pliki są złożone skryptem `print/zrob_3mf.py` w formacie projektów Bambu Studio, nie wyeksportowane z samego Bambu Studio. Biblioteka 3MF czyta je bez błędów, a wszystkie siatki są szczelne. Jeśli MakerWorld nie przyjmie ich jako profilu wydruku, wgraj je jako zwykłe pliki modelu albo poproś kogoś z komputerem o otwarcie ich w Bambu Studio i wysłanie na drukarkę. Ustawienia są w środku.

### Pliki

| plik | ile | kolor | wymiary | uwagi |
|---|---|---|---|---|
| `07_probka_serwa` | 1 | dowolny | 61 × 36 × 5 | **najpierw** (ok. 15 min): kawałek ścianki z gniazdem serwa |
| `01_korpus` | 1 | jasny | 108 × 86 × 74 | dnem na stole; mostek nad gniazdem serwa ma 21 mm |
| `02_pokrywa` | 1 | jasny | 108 × 86 × 10 | górą na stole |
| `03_szyja` | 1 | czerwony | 65 × 27 × 15 | spodem na stole, ogon do góry |
| `04_noga_x2` | 2 | jasny | 34 × 109 × 14 | stroną orczyka na stole; ta sama część na obie strony |
| `05_opaska_tiki2` | 1 | czerwony | 80 × 58 × 6 | uszy na Tiki 2 |
| głowa nowa: | | | | |
| `13_probka_okna` | 1 | dowolny | 73 × 57 × 9 | **najpierw**: okno, kieszeń szkła i zatrzaski płytki C3 |
| `10_glowa_przod` | 1 | jasny | 93 × 72 × 20 | przodem na stole |
| `11_glowa_plecy` | 1 | jasny | 93 × 72 × 8 | plecami na stole |
| `12_opaska_glowy` | 1 | czerwony | 98 × 56 × 10 | uszy na nową głowę |
| `14_klawisz_mow` | 1 | jasny | Ø9 × 4,5 | kołnierzem na stole |
| `07_swiatlowod_tpu` z Tiki 2 | 1 | przezroczysty TPU | | `../enclosure/stl/` |

Sam robot z Tiki 2 to 6 wydruków. Najwięcej plastiku zjada korpus (91 cm³ bryły).

### Próbka serwa przed korpusem

Wsuń MG996R w gniazdo od zewnątrz, aż uszy oprą się o ściankę. Sprawdź:
1. serwo wchodzi bez siłowania i nie lata na boki,
2. otwory w uszach trafiają w szczeliny ścianki (szczeliny mają ±1 mm luzu na rozstaw 48,5–50,5 mm).

Wymiary serwa i silnika TT są przyjęte z typowych rysunków (w `cad/robot.py` mają dopisek SPRAWDŹ). Jeśli Twoje są inne, zmień stałe na górze pliku i uruchom `python robot.py`.

## Zasilanie

```
2 × 18650 szeregowo (7,4 V, pełne 8,4 V, puste 6,0 V)
 ├─ (włącznik, opcjonalnie)
 ├─ L298N +12V / GND .............. silniki TT (L298N gubi ok. 2 V, silniki dostają ok. 5–6 V)
 ├─ przetwornica IN+ / IN- → 6,0 V ... niebieski zacisk na Sensor Shield → wtyki V przy pinach → serwa
 └─ Sensor Shield POWER: VIN / GND .. Uno, z jego 5 V: MPU-6050 i pasek LED
Tiki ma swoją baterię; z robotem łączy go tylko sygnał i masa.
```

- **Na Sensor Shield zdejmij zworkę SEL** obok niebieskiego zacisku. Wtedy wtyki V przy pinach biorą prąd z zacisku (przetwornica), a nie z 5 V Uno.
- **Przetwornicę ustaw na 6,0 V, zanim ją podłączysz** (pokrętło, miernik na wyjściu). Po podłączeniu sprawdź miernikiem, czy na V przy D9 jest 6 V, a na pinie 5V w POWER 5 V.
- **Wszystkie masy razem**: bateria, L298N, przetwornica, Uno i masa sygnału od Tiki. Na Sensor Shield wszystkie G i „-” to ta sama masa.
- Na L298N **zdejmij zworki ENA i ENB** (prędkość idzie z PWM Uno). Zworkę 5V-EN zostaw. Wyjścia 5 V z L298N nie łącz z niczym.
- Ogniwa bez zabezpieczenia: nie rozładowuj poniżej 6,0 V na dwa ogniwa. Ładuj je w ładowarce, poza robotem. Z dzielnikiem na A0 (`BAT 1`) pasek zaczyna mrugać na czerwono przy 6,6 V.

## Połączenia

Wszystko wpinasz w Sensor Shield przewodami żeńsko-żeńskimi. Przy pinie: G = masa, V = zasilanie (u nas 6 V z przetwornicy), S = sygnał.

| Sensor Shield | dokąd |
|---|---|
| D9 (G V S) | MG996R lewe, wtyczka wprost: brązowy G, czerwony V, pomarańczowy S |
| D10 (G V S) | MG996R prawe, tak samo |
| D5 S | L298N ENA (lewy silnik, PWM) |
| D7 S, D8 S | L298N IN1, IN2 |
| D6 S | L298N ENB (prawy silnik, PWM) |
| D11 S, D12 S | L298N IN3, IN4 |
| dowolne G | L298N GND (tam, gdzie minus baterii) |
| D4 S | pasek WS2812, DIN; **zasilanie paska z 5V i GND w POWER, nie z V** (V ma 6 V, za dużo dla diod) |
| IIC: SCL, SDA, -, + | GY-521: SCL, SDA, GND, VCC; jeśli na + jest 6 V, weź VCC z 5V w POWER |
| COM: RX, - | Tiki: płytka głosowa, złącze serwa 5 (GPIO18) i jego masa |
| POWER: VIN, GND | bateria + i - |
| niebieski zacisk | przetwornica 6 V: + i - |
| A0 S | opcjonalnie: środek dzielnika 10k/10k z baterii |

L298N OUT1/OUT2 to lewy silnik, OUT3/OUT4 prawy. Kierunek poprawisz potem poleceniem, nie musisz przekładać przewodów.

Przy wgrywaniu programu przez USB **wyjmij przewód od Tiki z RX w złączu COM**, inaczej wgrywanie się nie uda.

## Składanie

1. **Ogniwa** leżą z przodu dna.
   - Przykręć do czterech języczków śruby M3 × 8 łbem do ogniwa, nakrętką na zewnątrz.
   - Pod nakrętki włóż końcówki przewodów: z jednej strony mostek między dwoma języczkami (połączenie szeregowe), z drugiej plus i minus.
   - Ogniwa wkładasz od góry, odwrotnie względem siebie. Języczki sprężynują i dociskają je.
   - Odstęp między łbami to 64,4 mm na ogniwa 65 mm. Ogniwa z zabezpieczeniem (68–70 mm) wymagają łbów po zewnętrznej stronie języczków.
2. **Arduino Uno** przykręć 4 × M3 × 6 do słupków na tylnej ściance: pionowo, USB-B do góry, elementami do środka. Załóż na nie Sensor Shield.
3. **L298N** przykręć 4 × M3 × 8 na zewnątrz pleców, radiatorem na zewnątrz.
   - Przewody silników idą od razu na zewnątrz do nóg.
   - Zasilanie i sygnały wchodzą do środka otworem obok Uno.
4. **GY-521** przykręć do dwóch słupków na przedniej ściance, pinami do góry i scalakiem do środka. Płytka musi siedzieć sztywno.
5. **Przetwornica** na przedniej ściance nad GY-521, na taśmie.
6. **Serwa.**
   - Wsuń je od zewnątrz w gniazda, wałem na zewnątrz i w dół (wał jest w dolnej części gniazda).
   - Przykręć uszy czterema wkrętami z zestawu serwa.
   - Wtyczki wepnij w D9 (lewe) i D10 (prawe).
   - Przed założeniem nóg ustaw serwa na środek: wgraj program, wpisz `NOGI 0`.
7. **Nogi.**
   - Orczyk (okrągły albo krzyżak) włóż w gniazdo nogi i przykręć dwoma małymi wkrętami z zestawu serwa przez jego otwory (nawierć 1,5 mm).
   - Nasadź nogę na wał tak, żeby wisiała pionowo w dół.
   - Przez otwór od zewnątrz wkręć śrubę orczyka.
8. **Silniki TT** na zewnętrznej stronie nóg, między listwami: wał w dużym otworze na dole, przekładnia w dół, puszka silnika w górę.
   - Przykręć dwiema śrubami M3 × 30 przez szczeliny.
   - Jeśli otwory Twojego silnika wypadają poza szczeliny, przewierć 3 mm przez nogę w ich miejscu.
   - Koła wciśnij na wał.
9. **Pasek LED.** 8 diod przyklej od środka pod przednią fazą pokrywy, diodami do ścianki. Faza jest tam ścieniona do 0,8 mm, więc jasny PETG prześwituje.
10. **Szyja** do pokrywy: dwa wkręty M3 × 10 od środka. Przewód od Tiki przechodzi przez kanał z tyłu szyi i otwór w pokrywie do złącza COM.
11. **Pokrywa** na korpus: cztery wkręty M3 × 12 w narożnikach.
12. **Głowa.**
    - Tiki 2 wsuń z prawej strony na ogon szyi, tak jak kapsułę, aż kliknie zatrzask.
    - Opaskę z uszami załóż od góry 6–11 mm od przodu głowy, przed USB-C.
    - Przewód (sygnał + masa, skręcona para) przeprowadź z płytki głosowej przez kratkę głośnika albo mały otwór w plecach.

### Nowa głowa (ekran poziomo)

To ta sama elektronika co w Tiki 2, tylko obrócona.
- Panel 2,4″ wklejasz szkłem w kieszeń przedniej ścianki, leżący (taśma z lewej).
- Płytka C3 wchodzi za panelem w zatrzaski (góra, dół, prawa).
- Płytka głosowa leży bokiem: lewą krawędzią w rowku, przykręcona dwoma M2 × 6 do słupków. USB-C wypada w prawym boku.
- Głośnik siedzi w pierścieniu na plecach.
- Mikroprzełącznik MÓW jest w kołysce pod klawiszem na górze, przewody idą do pól BOOT.
- Plecy przykręcasz 4 × M2 × 8.
- Głowa ma od spodu ten sam rowek co Tiki 2, więc wsuwa się na tę samą szyję. Przewód do robota wychodzi otworem nisko z tyłu.

Najpierw wydrukuj próbkę okna i sprawdź, czy obraz wypełnia okno. Pozycję obrazu na szkle wziąłem z Tiki 2: obraz leży 3,3 mm od krawędzi szkła po stronie przeciwnej do taśmy. Jeśli jest inaczej, popraw `AA_BOK` w `cad/robot.py`.

## Program (Arduino Uno)

`firmware/tiki_nogi/tiki_nogi.ino`, płytka „Arduino Uno”. Biblioteka: Adafruit NeoPixel z Menedżera bibliotek; Wire, Servo i EEPROM są wbudowane. Program zajmuje ok. 21 kB flash i 1 kB RAM.

Port szeregowy: **38400**, zakończenie linii „nowa linia”.

Bez laptopa: obok szkicu leży gotowy plik `tiki_nogi_uno.hex`. Wgrasz go z telefonu z Androidem przez kabel USB OTG aplikacją, która wgrywa pliki .hex na Arduino (np. ArduinoDroid). Do strojenia wystarczy dowolny terminal USB na telefonie (np. „Serial USB Terminal”), ustawiony na 38400 i nową linię.

Plik .hex jest zbudowany avr-gcc 7.3 z rdzeniem ArduinoCore-avr i biblioteką Adafruit NeoPixel. Kompilację sprawdziłem, ale na prawdziwym Uno go nie uruchamiałem.

### Pierwsze uruchomienie

Trzymaj robota w ręce, koła w powietrzu.

1. `KALIB` (robot pionowo, nieruchomo przez ok. sekundę): program zapamiętuje, która oś czujnika patrzy w górę.
2. `T 1` włącza podgląd kąta, `T 0` go wyłącza. Najlepiej oglądać go w Kreślarce (Serial Plotter). Pochyl robota do przodu: kąt ma rosnąć. Jeśli maleje, wpisz `ODWROC`.
3. `TEST`: najpierw lewe, potem prawe koło kręci się do przodu. Jeśli któreś kręci się do tyłu, wpisz `SL` (lewe) albo `SP` (prawe).
4. `NOGI 0` ustawia nogi pionowo w dół. Jeśli stoją krzywo, przełóż orczyk albo popraw o kilka stopni: `NL 3`, `NP -2`. Jeśli przy `NOGI -20` któraś noga idzie do tyłu, wpisz `KL` (lewa) albo `KN` (prawa).
5. `ZAPISZ`.

### Balans

Robot startuje sam, kiedy postawisz go pionowo i przytrzymasz przez ok. 0,6 s. Pasek świeci wtedy turkusowo, przy czekaniu na bursztynowo, a po upadku miga na czerwono. Przy przechyleniu powyżej 40° silniki stają, a nogi się składają.

Strojenie (wpisujesz w trakcie, `ZAPISZ` na koniec):
- `KP` (start 22): o ile mocniej silniki odpowiadają na przechylenie. Zwiększaj, aż robot zacznie się trząść, potem cofnij o 20 %.
- `KD` (0,9): tłumienie. Zwiększaj, jeśli robot się buja.
- `KI` (0,6): powoli zabiera stałe przechylenie.
- `OFS` (0): kąt, przy którym robot naprawdę jest w równowadze. Jeśli ciągle ucieka do przodu, daj ujemny, np. `OFS -1.5`.
- `KV` (0,012): hamuje odjeżdżanie. Robot nie ma enkoderów, więc za prędkość służy średnia moc silników.
- `MARTWA` (45): PWM, przy którym silniki TT w ogóle ruszają. Sprawdź, przy ilu u Ciebie ruszają, i wpisz trochę mniej.
- `?`: stan i wszystkie nastawy.

Silniki TT mają luz w przekładni i nie mają enkoderów, więc robot będzie stał trochę „nerwowo” i z czasem lekko odjeżdżał. Tak jest normalnie, a `KV` i `OFS` to ograniczają. Ogniwa najlepiej, żeby były naładowane: przy słabszej baterii zwiększ `MARTWA`.

### Polecenia

Te same przychodzą od Tiki i z monitora portu:

| polecenie | co robi |
|---|---|
| `J 50 0 1500` | jazda 50 % do przodu przez 1,5 s (`J -50 0` do tyłu, `J 0 60` obrót w prawo) |
| `S` | stop |
| `P stoj` / `wysoko` / `kucnij` / `taniec` / `uklon` / `parking` | poza nóg |
| `L stan` / `wyl` / `tecza` / `mowa` / `sluch` / `mysli` / `kolor 255 80 0` | pasek LED |
| `E happy` | reakcja na emocję: kolor i ruch (happy = taniec, sad = przysiad, surprised = wysoko) |

## Tiki steruje robotem

W płytce głosowej Tiki (`../firmware/voice-board`) jest moduł `tiki_robot.cc`, włączony przez `TIKI_ROBOT 1` w `config.h`. Wysyła on polecenia z złącza serwa 5 (GPIO18) i daje agentowi narzędzia:
- `self.robot.drive` (kierunek, sekundy, prędkość),
- `self.robot.pose`,
- `self.robot.lights`,
- `self.robot.stop`.

Możesz więc powiedzieć „podjedź do mnie”, „zatańcz” albo „kucnij”. Do tego robot sam dostaje stan rozmowy (słucha: niebieski oddech, mówi: fala) i emocję z serwera.

Po zmianie zbuduj i wgraj firmware pieska jak w `../firmware/voice-board/README.md`. Test z komputera w tej samej sieci:

```bash
echo '{"t":"robot","c":"J 40 0 1500"}' | nc -u -w1 <IP pieska> 4211
```

## Model

`cad/robot.py` (CadQuery 2.x, `pip install cadquery`). Wszystkie wymiary są stałymi na górze pliku. Te przyjęte bez pomiaru mają dopisek SPRAWDŹ:
- MG996R,
- silnik TT,
- rozstaw otworów L298N,
- położenie obrazu na szkle.

```bash
cd robot/cad
python robot.py                 # wszystkie części: STL do ../stl, STEP do robot_czesci.step
python robot.py korpus noga     # tylko wybrane
python render_robot.py -- tiki2 ../renders/tiki2.png 96 1200 1200    # pakiet bpy albo Blender 4.2+ (ujęcia: tiki2, nowa, srodek, tyl)
cd ../print
python miniatury_blender.py && python zrob_3mf.py                     # projekty Bambu dla A1 z miniaturami
```
