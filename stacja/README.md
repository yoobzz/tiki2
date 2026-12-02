# Stacja Tiki: NUC wgrywa płytki, Ty piszesz z telefonu

Komputer z Xubuntu (np. Intel NUC bez klawiatury) staje się stacją do programowania płytek. Działa na nim Claude Code w trybie Remote Control. W aplikacji Claude na telefonie piszesz „wgraj robota na Uno”, a Claude na NUC-u kompiluje i wgrywa program na płytkę podłączoną kablem USB.

Stacja wgrywa też gotowe wydruki robota na kartę SD drukarki Bambu Lab A1.

Działa z każdą płytką: Arduino Uno/Nano (robot), ESP32-C3 i ESP32-S3 pod Arduino (ekran Tiki) oraz ESP-IDF (płytka głosowa).

## Czego potrzebujesz

- NUC z Xubuntu, internet, myszkę i pendrive.
- Konto Claude z planem Pro albo Max. Remote Control nie działa na klucz API.
- **Raz, na ok. 10 minut, coś do pisania.** Trzeba wpisać hasło do komputera i zalogować się do Claude. Wystarczy pożyczona klawiatura USB albo telefon z Androidem jako klawiatura Bluetooth (w Sklepie Play wpisz „Bluetooth keyboard”). Na klawiaturze ekranowej Xubuntu nie polegam, bo w wersji 24.04 bywa niestabilna.

## Instalacja

1. Skopiuj na pendrive dwa pliki z tego folderu: `STACJA_TIKI.desktop` i `instaluj_stacje.sh`. Z telefonu zrobisz to przez przejściówkę USB OTG. Wystarczy też sam `STACJA_TIKI.desktop`: wtedy instalator pobierze się z GitHuba.
2. Włóż pendrive do NUC-a. Otwórz go w menedżerze plików i kliknij dwa razy **Zainstaluj stację Tiki**.
3. Xubuntu ostrzeże przed niezaufanym programem uruchamiającym. Kliknij **Uruchom mimo to** (Launch Anyway).
4. Otworzy się terminal i okienko z hasłem: wpisz hasło do komputera.
5. Otworzy się przeglądarka: zaloguj się do Claude tym samym kontem co w telefonie. Jeśli strona pokaże kod, wklej go w terminalu.
6. Na końcu Claude Remote Control zada pytania (np. „Enable Remote Control?”, „Trust …?”). Na każde odpowiedz **y** i Enter. Kiedy pokaże adres albo kod QR, zamknij okno krzyżykiem.
7. Narzędzia do płytek (ok. 5 GB) instalują się dalej w tle, zwykle 20–40 minut. Na koniec pojawi się powiadomienie.

Jeśli po podwójnym kliknięciu plik otworzy się w edytorze tekstu: kliknij prawym przyciskiem w pustym miejscu folderu pendrive'a, wybierz **Otwórz terminal tutaj** i wpisz `bash instaluj_stacje.sh`.

Instalator można uruchomić drugi raz: pomija to, co już jest zrobione. Jego kopia leży w `~/stacja/instaluj_stacje.sh`.

## Jak tego używać

1. Podłącz płytkę do NUC-a kablem USB (takim do danych, nie tylko do ładowania).
2. Na telefonie: aplikacja Claude → **Code** → **NUC stacja Tiki** (ikona komputera, zielona kropka, gdy jest online).
3. Napisz, co chcesz, np.:
   - „co jest podłączone?”
   - „pobierz najnowszego robota i wgraj go na Uno”
   - „wyślij do robota KP 25 i pokaż, co odpowie”
   - „zbuduj i wgraj płytkę głosową”

Claude pyta w aplikacji o zgodę na komendy. Bez pytania może tylko: `arduino-cli`, `tiki-port`, `tiki-karta`, `ls` oraz podgląd i pobieranie zmian z gita. Wgrywanie przez esptool i ESP-IDF zawsze wymaga Twojej zgody.

## Wydruki na kartę SD

1. Wyjmij kartę SD z drukarki i włóż ją do NUC-a (czytnik kart w NUC-u albo czytnik USB).
2. Kliknij dwa razy na pulpicie **Wydruki Tiki na kartę SD**. Z telefonu możesz zamiast tego napisać do stacji „wgraj wydruki na kartę”.
3. Gdy pojawi się „Karta odmontowana: możesz ją wyjąć”, włóż kartę do drukarki i wybierz plik na jej ekranie.

Pod spodem działa `tiki-karta`. Pobiera najnowsze pliki z GitHuba (`robot/print/karta_sd/`), a bez internetu bierze ostatnio pobrane. Kopiuje je do głównego folderu karty, sprawdza sumy kontrolne i odmontowuje kartę. Niczego z karty nie kasuje. Pendrive z instalatorem stacji rozpoznaje i pomija. Jeśli podłączonych nośników jest kilka i nie wie, który to karta, poprosi o wyjęcie pozostałych.

Gdy zrobię coś w innej rozmowie (np. nową wersję programu robota), wypycham to na GitHuba. Claude na stacji pobiera to wtedy przez `git pull`.

Stacja startuje sama po włączeniu NUC-a, nawet bez logowania się na pulpit. Jeśli internet zniknie na dłużej, Remote Control uruchamia się ponownie co 20 sekund.

## Co instaluje

| co | gdzie |
|---|---|
| Claude Code | `~/.local/bin/claude` |
| arduino-cli, rdzenie `arduino:avr` i `esp32:esp32`, biblioteki Adafruit NeoPixel, Servo, U8g2 | `~/.local/bin`, `~/.arduino15` |
| ESP-IDF 6.1 (esp32, esp32s3, esp32c3) | `~/esp/esp-idf-v6.1`, `~/.espressif` |
| esptool | `~/.local/bin/esptool` |
| `tiki-port`: wysyła linie na port szeregowy i pokazuje odpowiedź płytki | `~/.local/bin/tiki-port` |
| `tiki-karta`: kopiuje wydruki robota na kartę SD drukarki | `~/.local/bin/tiki-karta`, pobrane pliki w `~/stacja/wydruki` |
| ikona **Wydruki Tiki na kartę SD** | pulpit |
| repozytorium tiki2 | `~/stacja/tiki2` |
| instrukcja dla Claude na stacji | `~/stacja/CLAUDE.md` |
| usługa startująca stację | `~/.config/systemd/user/stacja-tiki.service` |

Zmiany w systemie (z hasłem, raz):
- pakiety: git, tmux, zsh, Python z pyserial, cmake, ninja i reszta wymagań ESP-IDF,
- konto w grupach `dialout` i `plugdev`, czyli dostęp do portów USB,
- reguła udev `/etc/udev/rules.d/99-stacja-tiki.rules`: ModemManager nie zaczepia płytek,
- usunięty `brltty`, który zabiera port przejściówkom CH340 z klonów Arduino,
- reguła polkit `/etc/polkit-1/rules.d/49-stacja-tiki.rules` (i `.pkla` dla starszego Ubuntu): Twoje konto montuje i odmontowuje nośniki wymienne bez okienka z hasłem, także z usługi stacji w tle. Dyski wewnętrzne dalej wymagają hasła,
- usługi użytkownika działają od startu komputera (`loginctl enable-linger`),
- komputer nie usypia się (uśpienie i hibernacja wyłączone), bo uśpionego telefon nie widzi.

## Gdy coś nie działa

- **Stacji nie ma w telefonie.** Sprawdź, czy NUC jest włączony i ma internet. Logowanie do Claude mogło wygasnąć. Wtedy uruchom instalator jeszcze raz (znów potrzebujesz czegoś do pisania).
- **Karta SD: „Nie mogę zamontować karty”.** Uruchom instalator jeszcze raz: dołoży regułę polkit (wymaga hasła). Do tego czasu otwórz kartę w menedżerze plików i kliknij ikonę jeszcze raz.
- **Claude nie widzi płytki.** Spróbuj innego kabla i podłącz płytkę wprost do NUC-a, bez huba.
- **Logi:** `~/stacja/logi/`. **Stan narzędzi:** `~/stacja/STAN.txt`. Brakujące narzędzia doinstaluje `bash ~/stacja/narzedzia.sh` (Claude na stacji może to zrobić sam).
- **Usunięcie stacji:** `systemctl --user disable --now stacja-tiki`, potem usuń `~/stacja`.

Instalator sprawdziłem na sucho, na podstawionych komendach, a launcher `.desktop` parserem GLib. `tiki-karta` sprawdziłem na udawanych nośnikach (karta, pendrive stacji, dysk systemowy, brak internetu). Na prawdziwym Xubuntu jeszcze nie działał.
