# Tiki na nogach

Robot kołowo-nożny z Tiki jako głową. Balansuje na dwóch żółtych silnikach TT, a dwa serwa MG996R w biodrach podnoszą, opuszczają i przechylają korpus. Głową jest gotowy Tiki 2 wsunięty na szyję jak na kapsułę albo nowa głowa z ekranem leżącym poziomo. Tiki mówi robotowi, co ma robić (jedź, kucnij, zatańcz), a robot reaguje światłem i nogami na to, czy Tiki słucha, mówi albo się cieszy.

![Tiki 2 na robocie](renders/tiki2.png)

| | |
|---|---|
| ![nowa głowa](renders/nowa.png) | ![w środku](renders/srodek.png) |

Pierwsze szkice: [stoi](renders/koncept_1.jpg), [skręca](renders/koncept_2.jpg), [przysiad](renders/koncept_3.jpg).

## Co jest gdzie

| folder | co |
|---|---|
| `stl/` | części do druku, już obrócone na stół |
| `cad/robot.py` | cały model w CadQuery: wymiary na górze, `python robot.py` robi STL i `robot_czesci.step` |
| `cad/zlozenie/` | te same części w układzie robota (do renderów) |
| `cad/render_robot.py` | rendery złożenia w Blenderze (Cycles) |
| `firmware/tiki_nogi/` | balans na Arduino Nano |
| `../firmware/voice-board/` | Tiki: narzędzia `self.robot.*` (plik `tiki_robot.cc`, włączone przez `TIKI_ROBOT 1`) |
| `BOM.csv` | lista części |

## Części

Elektronika (to, co już masz):
- 2 × silnik TT 1:48 z kołem 65 mm,
- sterownik L298N (czerwony moduł 43 × 43 mm),
- Arduino Nano (program działa też na Uno, ale korpus ma szyny tylko na Nano),
- MPU-6050 na płytce GY-521,
- 2 × MG996R z orczykami i wkrętami z zestawu,
- 2 × ogniwo 18650 bez koszyka (koszyk jest wydrukowany w korpusie),
- pasek WS2812, 8 diod (96/m albo 60/m, byle 8 sztuk zmieściło się na 84 mm),
- Tiki 2 albo elektronika Tiki do nowej głowy.

Jedna rzecz do dokupienia: **przetwornica step-down 5–6 V / 3 A** (LM2596, XL4015 albo podobna, ok. 10–15 zł). Serwa MG996R ciągną w szczycie 1–2 A, a stabilizator 5 V na L298N daje ok. 0,5 A. Bez przetwornicy Nano resetowałby się przy każdym ruchu nóg.

Drobnica:

| co | ile | gdzie |
|---|---|---|
| śruba M3 × 30 z nakrętką | 4 | silnik TT do nogi (zwykle są w zestawie z silnikami) |
| wkręt M3 × 12 do plastiku | 4 | pokrywa do korpusu |
| wkręt M3 × 10 | 2 | szyja do pokrywy (od środka) |
| śruba M3 × 8 + nakrętka + podkładka | 4 | styki ogniw |
| wkręt M3 × 6 | 4 | L298N |
| wkręt M2,5 × 6 | 2 | GY-521 |
| przewody 22–24 AWG (silniki, zasilanie), 26–28 AWG (sygnały), dupont | | |
| taśma dwustronna | | przetwornica, pasek LED |
| opcjonalnie: włącznik kołyskowy 15 × 21 mm | 1 | z tyłu korpusu jest pod niego zaślepka 0,6 mm do wyłamania |
| opcjonalnie: 2 × rezystor 10 kΩ | 2 | pomiar baterii na A0 (polecenie `BAT 1`) |

## Druk

PETG, 0,2 mm, 3 obrysy, 15–20 % wypełnienia, **bez podpór**. Części leżą w STL tak, jak mają leżeć na stole.

| plik | ile | kolor | wymiary | uwagi |
|---|---|---|---|---|
| `07_probka_serwa` | 1 | dowolny | 61 × 36 × 5 | **najpierw** (ok. 15 min): kawałek ścianki z gniazdem serwa |
| `01_korpus` | 1 | jasny | 108 × 78 × 74 | dnem na stole; mostek nad gniazdem serwa ma 21 mm |
| `02_pokrywa` | 1 | jasny | 108 × 78 × 10 | górą na stole |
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

Sam robot z Tiki 2 to 6 wydruków. Najwięcej plastiku zjada korpus (92 cm³ bryły).

### Próbka serwa przed korpusem

Wsuń MG996R w gniazdo od zewnątrz, aż uszy oprą się o ściankę. Sprawdź:
1. serwo wchodzi bez siłowania i nie lata na boki,
2. otwory w uszach trafiają w szczeliny ścianki (szczeliny mają ±1 mm luzu na rozstaw 48,5–50,5 mm).

Wymiary serwa i silnika TT są przyjęte z typowych rysunków (w `cad/robot.py` mają dopisek SPRAWDŹ). Jeśli Twoje są inne, zmień stałe na górze pliku i uruchom `python robot.py`.

## Zasilanie

```
2 × 18650 szeregowo (7,4 V, pełne 8,4 V, puste 6,0 V)
 ├─ (włącznik, opcjonalnie)
 ├─ L298N +12V / GND ............ silniki TT (L298N gubi ok. 2 V, silniki dostają ok. 5–6 V)
 ├─ przetwornica IN+ / IN- → 6,0 V ... oba MG996R (czerwony +, brązowy -)
 └─ Arduino Nano VIN / GND ........ Nano, MPU-6050 i pasek LED z jego 5 V
Tiki ma swoją baterię; z robotem łączy go tylko sygnał i masa.
```

- **Przetwornicę ustaw na 6,0 V, zanim podłączysz serwa** (pokrętło, miernik na wyjściu).
- **Wszystkie masy razem**: bateria, L298N, przetwornica, Nano, masa sygnału od Tiki.
- Na L298N **zdejmij zworki ENA i ENB** (prędkość idzie z PWM Nano). Zworkę 5V-EN zostaw. Wyjścia 5 V z L298N nie łącz z 5 V Nano.
- Ogniwa bez zabezpieczenia: nie rozładowuj poniżej 6,0 V na dwa ogniwa. Ładuj je w ładowarce, poza robotem. Z dzielnikiem na A0 (`BAT 1`) pasek zaczyna mrugać na czerwono przy 6,6 V.

## Połączenia

| Arduino Nano | dokąd |
|---|---|
| D0 (RX) | Tiki: płytka głosowa, złącze serwa 5 (GPIO18), sygnał |
| GND | Tiki: złącze serwa 5, masa |
| D4 | pasek WS2812, DIN |
| D5 | L298N ENA (lewy silnik, PWM) |
| D7, D8 | L298N IN1, IN2 |
| D6 | L298N ENB (prawy silnik, PWM) |
| D11, D12 | L298N IN3, IN4 |
| D9 | MG996R lewe, sygnał (pomarańczowy) |
| D10 | MG996R prawe, sygnał |
| A4, A5 | GY-521 SDA, SCL |
| 5V, GND | GY-521 VCC, GND; pasek LED 5V, GND |
| VIN | bateria + |
| A0 | opcjonalnie: środek dzielnika 10k/10k z baterii |

L298N OUT1/OUT2 to lewy silnik, OUT3/OUT4 prawy. Kierunek poprawisz potem poleceniem, nie musisz przekładać przewodów.

Przy wgrywaniu programu do Nano przez USB **odepnij przewód od Tiki (D0)**, inaczej wgrywanie się nie uda.

## Składanie

1. **Ogniwa.** Przykręć do czterech języczków przy dnie śruby M3 × 8 łbem do ogniwa, nakrętką na zewnątrz. Pod nakrętki włóż końcówki przewodów:
   - z jednej strony mostek między dwoma języczkami (połączenie szeregowe),
   - z drugiej plus i minus.

   Ogniwa wkładasz od góry, odwrotnie względem siebie. Języczki sprężynują i dociskają je. Odstęp między łbami to 64,4 mm na ogniwa 65 mm. Ogniwa z zabezpieczeniem (68–70 mm) wymagają łbów po zewnętrznej stronie języczków.
2. **L298N** na czterech słupkach tylnej ścianki, radiatorem do góry. Przewody silników wyprowadź przez otwory z tyłu boków korpusu.
3. **Nano** wsuń z boku w szyny na przedniej ściance, elementami do ścianki, pinami do środka.
4. **GY-521** przykręć do dwóch słupków pod Nano, pinami do góry i scalakiem do środka. Płytka musi siedzieć sztywno.
5. **Przetwornica** pod GY-521, na taśmie.
6. **Serwa.**
   - Wsuń je od zewnątrz w gniazda, wałem na zewnątrz i w dół (wał jest w dolnej części gniazda).
   - Przykręć uszy czterema wkrętami z zestawu serwa.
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
10. **Szyja** do pokrywy: dwa wkręty M3 × 10 od środka. Przewód od Tiki przechodzi przez kanał z tyłu szyi i otwór w pokrywie.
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

Najpierw wydrukuj `13_probka_okna` i sprawdź, czy obraz wypełnia okno. Pozycję obrazu na szkle wziąłem z Tiki 2: obraz leży 3,3 mm od krawędzi szkła po stronie przeciwnej do taśmy. Jeśli jest inaczej, popraw `AA_BOK` w `cad/robot.py`.

## Program (Arduino Nano)

`firmware/tiki_nogi/tiki_nogi.ino`, płytka „Arduino Nano” (stary bootloader w klonach: „ATmega328P (Old Bootloader)”). Biblioteka: Adafruit NeoPixel z Menedżera bibliotek; Wire, Servo i EEPROM są wbudowane. Program zajmuje ok. 21 kB flash i 1 kB RAM.

Port szeregowy: **38400**, zakończenie linii „nowa linia”.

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
python render_robot.py -- tiki2 ../renders/tiki2.png 96 1200 1200    # pakiet bpy albo Blender 4.2+
```
