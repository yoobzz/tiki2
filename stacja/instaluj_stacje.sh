#!/usr/bin/env bash
# Stacja Tiki: zamienia komputer z Xubuntu (np. NUC bez klawiatury) w stację do wgrywania płytek.
#
# Claude Code działa tu w trybie Remote Control. W aplikacji Claude na telefonie (zakładka Code)
# widać ten komputer jako „NUC stacja Tiki”. Piszesz tam, co wgrać, a Claude robi to tutaj,
# na płytce podłączonej kablem USB do tego komputera.
#
# Uruchamiasz jako zwykły użytkownik (nie root), z pliku STACJA_TIKI.desktop na pendrivie
# albo: bash instaluj_stacje.sh
# Raz pyta o hasło (okienko) i raz prosi o zalogowanie do Claude. Potem resztę robi sama.
# Można uruchomić drugi raz: pomija to, co już jest zrobione.

set -uo pipefail

NAZWA="NUC stacja Tiki"
STACJA="$HOME/stacja"
LOGI="$STACJA/logi"
export PATH="$HOME/.local/bin:$PATH"

mkdir -p "$LOGI"
# Kopia instalatora w ~/stacja: bash czyta skrypt w trakcie pracy, więc pendrive można potem wyjąć,
# a instalator zostaje na dysku do ponownego uruchomienia.
TEN=$(readlink -f "$0" 2>/dev/null || echo "$0")
if [ "$TEN" != "$STACJA/instaluj_stacje.sh" ] && [ -f "$TEN" ]; then
  cp -f "$TEN" "$STACJA/instaluj_stacje.sh" && exec bash "$STACJA/instaluj_stacje.sh" "$@"
fi
exec 3>&1 4>&2                                   # terminal: dla logowania i ekranu stacji
exec > >(tee -a "$LOGI/instalacja.log") 2>&1     # reszta także do logu

naglowek() { printf '\n\033[1;36m== %s ==\033[0m\n' "$*"; }
ok()       { printf '\033[1;32m✔ %s\033[0m\n' "$*"; }
uwaga()    { printf '\033[1;33m! %s\033[0m\n' "$*"; }
powiadom() { command -v notify-send >/dev/null 2>&1 && notify-send -i utilities-terminal "$1" "$2" 2>/dev/null; return 0; }
koniec_z_bledem() {
  printf '\033[1;31m✘ %s\033[0m\n' "$*"
  powiadom "Stacja Tiki: błąd" "$*"
  echo "Cały zapis jest w $LOGI/instalacja.log. To okno możesz zamknąć."
  exit 1
}

cat <<'TEKST'

  ┌──────────────────────────────────────────────────────────────────┐
  │  STACJA TIKI                                                     │
  │                                                                  │
  │  Ten komputer będzie wgrywał płytki, a Ty piszesz z telefonu.    │
  │                                                                  │
  │  Teraz przez ok. 10 minut potrzebujesz czegoś do pisania         │
  │  (klawiatura albo telefon jako klawiatura Bluetooth):            │
  │    1. hasło do tego komputera, w okienku,                        │
  │    2. logowanie do Claude w przeglądarce,                        │
  │    3. dwa razy „y” i Enter na końcu.                             │
  │  Potem narzędzia (ok. 5 GB) doinstalują się same w tle.          │
  └──────────────────────────────────────────────────────────────────┘

TEKST

[ "$(id -u)" = 0 ] && koniec_z_bledem "Uruchom mnie jako zwykły użytkownik, nie jako root."

. /etc/os-release 2>/dev/null || true
case " ${ID:-} ${ID_LIKE:-} " in
  *" ubuntu "*|*" debian "*) ok "System: ${PRETTY_NAME:-?}" ;;
  *) uwaga "To nie wygląda na Ubuntu/Xubuntu (${PRETTY_NAME:-?}). Próbuję mimo to." ;;
esac

wget -q --spider --timeout=15 https://github.com || koniec_z_bledem "Brak internetu. Podłącz Wi-Fi albo kabel i uruchom mnie jeszcze raz."
WOLNE=$(df -BG --output=avail "$HOME" | tail -1 | tr -dc 0-9)
[ "${WOLNE:-0}" -lt 12 ] && uwaga "Na dysku jest tylko ${WOLNE} GB wolnego miejsca, a narzędzia ESP32 zajmą ok. 5–8 GB."

# ---------------------------------------------------------------- 1. system (root)
naglowek "1/5 Pakiety systemowe i dostęp do portów USB"

w_grupie() { id -nG "$USER" | tr ' ' '\n' | grep -qx "$1"; }
system_gotowy() {
  dpkg -s tmux git python3-serial python3-venv cmake ninja-build >/dev/null 2>&1 &&
    w_grupie dialout && [ -f "/var/lib/systemd/linger/$USER" ] && [ -f /etc/udev/rules.d/99-stacja-tiki.rules ]
}

if system_gotowy; then
  ok "Już zrobione wcześniej."
else
  ROOT_SKRYPT=$(mktemp /tmp/stacja-root.XXXXXX)
  cat > "$ROOT_SKRYPT" <<'KONIEC_ROOT'
#!/bin/bash
set -e
U="$1"
export DEBIAN_FRONTEND=noninteractive
APT="apt-get -y -o DPkg::Lock::Timeout=900"
$APT update
$APT install git wget curl ca-certificates tmux zsh unzip xz-utils perl \
  python3 python3-pip python3-venv python3-serial \
  flex bison gperf cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0 \
  libnotify-bin
# brltty (obsługa monitorów Braille'a) przejmuje przejściówki CH340/CH341 z klonów Arduino i port znika
$APT remove brltty || true
# dostęp do /dev/ttyACM* i /dev/ttyUSB* bez roota
usermod -aG dialout,plugdev "$U"
cat > /etc/udev/rules.d/99-stacja-tiki.rules <<'REGULY'
# Stacja Tiki: ModemManager nie zagląda do płytek (wysyła im komendy AT i psuje wgrywanie).
# Arduino, Arduino.org, CH340/CH341, CP210x, FTDI, Espressif
ATTRS{idVendor}=="2341", ENV{ID_MM_DEVICE_IGNORE}="1"
ATTRS{idVendor}=="2a03", ENV{ID_MM_DEVICE_IGNORE}="1"
ATTRS{idVendor}=="1a86", ENV{ID_MM_DEVICE_IGNORE}="1"
ATTRS{idVendor}=="10c4", ENV{ID_MM_DEVICE_IGNORE}="1"
ATTRS{idVendor}=="0403", ENV{ID_MM_DEVICE_IGNORE}="1"
ATTRS{idVendor}=="303a", ENV{ID_MM_DEVICE_IGNORE}="1"
REGULY
udevadm control --reload-rules || true
udevadm trigger --subsystem-match=tty || true
# stacja działa od włączenia komputera, także bez logowania się na pulpit
loginctl enable-linger "$U"
# i nie zasypia, bo wtedy telefon jej nie widzi
systemctl mask sleep.target suspend.target hibernate.target hybrid-sleep.target
echo "ROOT_OK"
KONIEC_ROOT
  echo "Zaraz pojawi się okienko z prośbą o hasło do tego komputera."
  RC=127
  if command -v pkexec >/dev/null 2>&1; then pkexec /bin/bash "$ROOT_SKRYPT" "$USER"; RC=$?; fi
  if [ "$RC" = 126 ] || [ "$RC" = 127 ]; then     # okienko zamknięte albo go nie ma
    uwaga "Okienko z hasłem się nie udało. Wpisz hasło tutaj, w terminalu (nie widać go przy pisaniu):"
    sudo /bin/bash "$ROOT_SKRYPT" "$USER" <&0 >&3 2>&4; RC=$?
  fi
  rm -f "$ROOT_SKRYPT"
  if system_gotowy; then ok "Pakiety, dostęp do USB, start przy włączeniu, bez usypiania."
  elif command -v tmux >/dev/null 2>&1; then uwaga "Krok 1 nie udał się w całości (kod $RC), szczegóły wyżej. Idę dalej."
  else koniec_z_bledem "Bez hasła nie zainstaluję pakietów systemowych. Uruchom mnie jeszcze raz."
  fi
fi

# ---------------------------------------------------------------- 2. folder stacji
naglowek "2/5 Folder stacji: $STACJA"
mkdir -p "$STACJA" "$HOME/.local/bin" "$HOME/.config/systemd/user" "$HOME/.claude"

cat > "$STACJA/CLAUDE.md" <<'KONIEC_MD'
# Stacja Tiki (NUC)

Ten komputer to stacja do wgrywania płytek. Użytkownik pisze z telefonu (aplikacja Claude, Remote Control). Zwykle nie ma przy sobie klawiatury i nie patrzy na monitor tego komputera, więc wszystko, co ważne, opisuj w czacie. Pisz krótko i po polsku.

## Co tu jest
- `tiki2/`: repozytorium projektu (github.com/yoobzz/tiki2). Przed budowaniem pobierz zmiany: `git -C tiki2 fetch --all` i `git -C tiki2 pull` na gałęzi, o którą chodzi. Robot jest na gałęzi `claude/affectionate-rubin-yxc6ak`, dopóki nie trafi do `main`.
- `arduino-cli` z rdzeniami `arduino:avr` (Uno, Nano) i `esp32:esp32` oraz bibliotekami Adafruit NeoPixel, Servo i U8g2.
- ESP-IDF 6.1 w `~/esp/esp-idf-v6.1`. Przed użyciem w tej samej komendzie: `. ~/esp/esp-idf-v6.1/export.sh`.
- `esptool`: osobny, do wgrywania gotowych plików .bin.
- `tiki-port PORT [-b BAUD] [-t SEKUNDY] [LINIA ...]`: wysyła linie na port szeregowy i wypisuje, co płytka odpowie w ciągu kilku sekund. Używaj go zamiast interaktywnego monitora portu.
- `STAN.txt`: wynik instalacji narzędzi, `logi/`: logi. Jeśli czegoś brakuje, uruchom `bash ~/stacja/narzedzia.sh` (doinstalowuje brakujące, można powtarzać).

## Jak znaleźć płytkę
`arduino-cli board list` oraz `ls -l /dev/serial/by-id/`.
- Uno oryginalne: `/dev/ttyACM*`. Klon z CH340: `/dev/ttyUSB*`.
- ESP32-S3 / ESP32-C3 z wbudowanym USB: `/dev/ttyACM*` (producent 303a, Espressif).
- Jeśli płytek jest kilka, zapytaj, którą wgrać. Jeśli nie widać żadnej, poproś o inny kabel USB (wiele kabli tylko ładuje) i o podłączenie bezpośrednio do NUC-a.

## Wgrywanie
- Robot (Arduino Uno):
  - z kodu: `arduino-cli compile --fqbn arduino:avr:uno tiki2/robot/firmware/tiki_nogi`, potem `arduino-cli upload -p PORT --fqbn arduino:avr:uno tiki2/robot/firmware/tiki_nogi`,
  - gotowy plik: `arduino-cli upload -p PORT --fqbn arduino:avr:uno --input-file tiki2/robot/firmware/tiki_nogi/tiki_nogi_uno.hex`.
  - Przed wgraniem przypomnij o wyjęciu przewodu od Tiki z RX (pin D0), inaczej wgrywanie się nie uda.
  - Po wgraniu sprawdź: `tiki-port PORT -b 38400 -t 3 "?"`. Przed testami silników (TEST, balans) przypomnij, żeby koła były w powietrzu.
- Ekran Tiki i inne szkice ESP32 pod Arduino: FQBN i opcje są w komentarzu na górze szkicu.
- Płytka głosowa (ESP32-S3, xiaozhi): według `tiki2/firmware/voice-board/README.md` (`zbuduj.sh`, `wgraj.sh`). `wgraj.sh` robi najpierw kopię całego flasha. Nie pomijaj jej bez zgody.

## Zasady
- Przed każdym wgraniem napisz, co i na który port wgrywasz.
- Nie kasuj całej pamięci ESP32 (erase-flash) bez wyraźnej zgody: w NVS są Wi-Fi i ustawienia.
- Nie commituj i nie wypychaj niczego do GitHuba, chyba że użytkownik o to poprosi.
KONIEC_MD

cat > "$HOME/.local/bin/tiki-port" <<'KONIEC_PY'
#!/usr/bin/env python3
"""tiki-port PORT [-b BAUD] [-t SEKUNDY] [--bez-resetu] [LINIA ...]

Wysyła podane linie na port szeregowy (każdą z \\n na końcu) i przez SEKUNDY wypisuje to,
co płytka odpowie. Arduino Uno resetuje się przy otwarciu portu, więc domyślnie
czeka 2 s na start programu. Przykład: tiki-port /dev/ttyACM0 -b 38400 -t 3 "?"
"""
import argparse
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("Brak pyserial: sudo apt install python3-serial")

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("port")
p.add_argument("linie", nargs="*")
p.add_argument("-b", "--baud", type=int, default=115200)
p.add_argument("-t", "--czas", type=float, default=3.0, help="ile sekund słuchać po wysłaniu")
p.add_argument("--bez-resetu", action="store_true", help="nie czekaj na restart płytki po otwarciu portu")
a = p.parse_args()

s = serial.Serial()
s.port, s.baudrate, s.timeout = a.port, a.baud, 0.1
if a.bez_resetu:
    s.dtr = False
    s.rts = False
try:
    s.open()
except serial.SerialException as e:
    sys.exit(f"Nie mogę otworzyć {a.port}: {e}")
if not a.bez_resetu:
    time.sleep(2.0)
    s.reset_input_buffer()
for linia in a.linie:
    s.write((linia + "\n").encode())
    s.flush()
    time.sleep(0.1)
koniec = time.time() + a.czas
while time.time() < koniec:
    d = s.read(4096)
    if d:
        sys.stdout.write(d.decode("utf-8", "replace"))
        sys.stdout.flush()
s.close()
KONIEC_PY
chmod +x "$HOME/.local/bin/tiki-port"

# pętla: Remote Control kończy się po ok. 10 min bez internetu, więc startuje go od nowa
cat > "$STACJA/petla.sh" <<KONIEC_PETLA
#!/bin/bash
export PATH="\$HOME/.local/bin:/usr/local/bin:/usr/bin:/bin"
cd "\$HOME/stacja" || exit 1
while true; do
  echo "\$(date '+%F %T') start: claude remote-control" >> "\$HOME/stacja/logi/stacja.log"
  claude remote-control --name "$NAZWA" --spawn same-dir
  echo "\$(date '+%F %T') koniec: \$?" >> "\$HOME/stacja/logi/stacja.log"
  sleep 20
done
KONIEC_PETLA

# start: osobny serwer tmux (-L stacja) z grupą dialout, żeby Claude miał dostęp do portów USB
cat > "$STACJA/start.sh" <<'KONIEC_START'
#!/bin/bash
# Po instalacji grupa dialout działa dopiero po ponownym zalogowaniu; sg daje ją od razu.
if [ "${1:-}" != "--z-grupa" ] && ! id -Gn | tr ' ' '\n' | grep -qx dialout \
   && id -nG "$USER" | tr ' ' '\n' | grep -qx dialout; then
  exec sg dialout -c "$0 --z-grupa"
fi
T="tmux -L stacja"
$T has-session -t stacja 2>/dev/null && exit 0
$T new-session -d -s stacja -x 160 -y 45 "bash $HOME/stacja/petla.sh"
$T set -g mouse on
$T set -g status-style "bg=colour31,fg=white"
$T set -g status-left-length 150
$T set -g status-left " Stacja Tiki: na pytania odpowiedz y i Enter. Potem po prostu zamknij to okno, stacja działa dalej. "
$T set -g status-right ""
KONIEC_START
chmod +x "$STACJA/petla.sh" "$STACJA/start.sh"

cat > "$HOME/.config/systemd/user/stacja-tiki.service" <<'KONIEC_UNIT'
[Unit]
Description=Stacja Tiki: Claude Remote Control do wgrywania płytek z telefonu

[Service]
Type=oneshot
RemainAfterExit=yes
Environment=PATH=%h/.local/bin:/usr/local/bin:/usr/bin:/bin
ExecStart=%h/stacja/start.sh
ExecStop=/usr/bin/tmux -L stacja kill-server

[Install]
WantedBy=default.target
KONIEC_UNIT

# Claude może bez pytania: arduino-cli, tiki-port, ls i podgląd/pobieranie z gita.
# Wgrywanie esptool / ESP-IDF i wszystko inne nadal wymaga Twojej zgody w aplikacji.
python3 - "$HOME/.claude/settings.json" <<'KONIEC_JSON'
import json, os, sys
p = sys.argv[1]
try:
    s = json.load(open(p))
except Exception:
    s = {}
reguly = ["Bash(arduino-cli *)", "Bash(tiki-port *)", "Bash(ls *)",
          "Bash(git status *)", "Bash(git log *)", "Bash(git diff *)",
          "Bash(git fetch *)", "Bash(git pull *)", "Bash(git -C tiki2 status *)",
          "Bash(git -C tiki2 log *)", "Bash(git -C tiki2 fetch *)", "Bash(git -C tiki2 pull *)"]
lista = s.setdefault("permissions", {}).setdefault("allow", [])
for r in reguly:
    if r not in lista:
        lista.append(r)
tmp = p + ".tmp"
with open(tmp, "w") as f:
    json.dump(s, f, indent=2, ensure_ascii=False)
os.replace(tmp, p)
KONIEC_JSON
ok "CLAUDE.md, tiki-port, usługa stacja-tiki, uprawnienia Claude."

# ---------------------------------------------------------------- 3. narzędzia w tle
naglowek "3/5 Narzędzia do płytek (w tle, ok. 20–40 min)"
cat > "$STACJA/narzedzia.sh" <<'KONIEC_NARZEDZIA'
#!/usr/bin/env bash
# Instaluje (albo doinstalowuje) narzędzia stacji. Można uruchamiać wiele razy.
set -uo pipefail
export PATH="$HOME/.local/bin:$PATH"
STACJA="$HOME/stacja"
IDF_DIR="$HOME/esp/esp-idf-v6.1"
LOG="$STACJA/logi/narzedzia.log"
mkdir -p "$STACJA/logi" "$HOME/.local/bin"
exec > >(tee -a "$LOG") 2>&1
STAN="$STACJA/STAN.txt"
: > "$STAN.tmp"
BLEDY=0

krok() {
  local opis="$1"; shift
  echo; echo "=== $opis ($(date '+%T')) ==="
  if "$@"; then echo "OK    $opis" >> "$STAN.tmp"
  else echo "BŁĄD  $opis (szczegóły: $LOG)" >> "$STAN.tmp"; BLEDY=$((BLEDY + 1)); fi
}
powiadom() { command -v notify-send >/dev/null 2>&1 && notify-send -i utilities-terminal "$1" "$2" 2>/dev/null; return 0; }

arduino_cli() {
  if ! command -v arduino-cli >/dev/null 2>&1; then
    curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh \
      | BINDIR="$HOME/.local/bin" sh || return 1
  fi
  arduino-cli version || return 1
  [ -f "$HOME/.arduino15/arduino-cli.yaml" ] || arduino-cli config init || return 1
  arduino-cli config set board_manager.additional_urls \
    https://espressif.github.io/arduino-esp32/package_esp32_index.json || return 1
  arduino-cli core update-index
}
uno()   { arduino-cli core install arduino:avr && arduino-cli lib install "Adafruit NeoPixel" Servo U8g2; }
esp32() { arduino-cli core install esp32:esp32; }
esptool_osobny() {
  local V="$HOME/.local/share/stacja/venv"
  [ -x "$V/bin/python" ] || python3 -m venv "$V" || return 1
  "$V/bin/pip" install -q -U esptool pyserial || return 1
  ln -sf "$V/bin/esptool" "$HOME/.local/bin/esptool"
  esptool version
}
repo() {
  if [ -d "$STACJA/tiki2/.git" ]; then git -C "$STACJA/tiki2" fetch --all --prune
  else git clone https://github.com/yoobzz/tiki2.git "$STACJA/tiki2"; fi
}
esp_idf() {
  mkdir -p "$HOME/esp"
  if [ ! -f "$IDF_DIR/export.sh" ]; then
    rm -rf "$IDF_DIR"
    git clone -b release/v6.1 --depth 1 --recursive --shallow-submodules \
        https://github.com/espressif/esp-idf.git "$IDF_DIR" \
      || { rm -rf "$IDF_DIR"; git clone -b release/v6.1 --recursive \
             https://github.com/espressif/esp-idf.git "$IDF_DIR"; } || return 1
  fi
  "$IDF_DIR/install.sh" esp32,esp32s3,esp32c3
}

powiadom "Stacja Tiki" "Instaluję narzędzia do płytek w tle. Dam znać, gdy skończę."
krok "arduino-cli"                             arduino_cli
krok "Arduino Uno / Nano + biblioteki"         uno
krok "esptool"                                 esptool_osobny
krok "repozytorium tiki2"                      repo
krok "ESP32 pod Arduino (ekran Tiki)"          esp32
krok "ESP-IDF 6.1 (płytka głosowa)"            esp_idf
{ echo "Stan narzędzi, $(date '+%F %T')"; cat "$STAN.tmp"; } > "$STAN"; rm -f "$STAN.tmp"
echo; cat "$STAN"
if [ "$BLEDY" = 0 ]; then powiadom "Stacja Tiki gotowa" "Wszystkie narzędzia zainstalowane."
else powiadom "Stacja Tiki: $BLEDY błędów" "Zobacz ~/stacja/STAN.txt. Claude na stacji może to naprawić."; fi
KONIEC_NARZEDZIA
chmod +x "$STACJA/narzedzia.sh"

if tmux -L instalacja has-session -t narzedzia 2>/dev/null; then
  ok "Instalacja narzędzi już trwa w tle."
else
  tmux -L instalacja new-session -d -s narzedzia "bash $STACJA/narzedzia.sh" \
    && ok "Ruszyła w tle. Postęp: $LOGI/narzedzia.log, wynik: $STACJA/STAN.txt" \
    || uwaga "Nie udało się uruchomić w tle. Później: bash $STACJA/narzedzia.sh"
fi

# ---------------------------------------------------------------- 4. Claude Code
naglowek "4/5 Claude Code"
if ! command -v claude >/dev/null 2>&1; then
  curl -fsSL https://claude.ai/install.sh | bash || koniec_z_bledem "Instalacja Claude Code się nie udała."
fi
command -v claude >/dev/null 2>&1 || koniec_z_bledem "Nie widzę polecenia claude w $HOME/.local/bin."
ok "Claude Code $(claude --version 2>/dev/null | head -1)"

if [ -s "$HOME/.claude/.credentials.json" ]; then
  ok "Już zalogowany do Claude."
else
  cat <<'TEKST'

  Zaraz otworzy się przeglądarka z logowaniem do Claude.
  Zaloguj się kontem z planem Pro lub Max (tym samym co w telefonie).
  Jeśli przeglądarka pokaże kod, wklej go tutaj, w terminalu, i Enter.
  Jeśli przeglądarka się nie otworzy: naciśnij c (skopiuje adres) i wklej go w przeglądarce.

TEKST
  claude auth login <&0 >&3 2>&4 || uwaga "Logowanie zwróciło błąd."
  [ -s "$HOME/.claude/.credentials.json" ] && ok "Zalogowany." \
    || uwaga "Nie widzę zapisanego logowania. Jeśli stacja nie pojawi się w telefonie, uruchom mnie jeszcze raz."
fi

# ---------------------------------------------------------------- 5. stacja
naglowek "5/5 Uruchamiam stację"
systemctl --user daemon-reload
systemctl --user enable stacja-tiki.service >/dev/null 2>&1 || uwaga "Nie mogę włączyć startu przy uruchomieniu."
systemctl --user restart stacja-tiki.service || koniec_z_bledem "Usługa stacji nie wystartowała: systemctl --user status stacja-tiki"
sleep 3
tmux -L stacja has-session -t stacja 2>/dev/null || koniec_z_bledem "Nie widzę sesji stacji (tmux -L stacja)."
ok "Stacja działa i będzie startować sama po każdym włączeniu komputera."
powiadom "Stacja Tiki" "Odpowiedz y na pytania w oknie terminala, potem je zamknij."

cat <<TEKST

  Za 10 sekund zobaczysz tu ekran Claude Remote Control.
  Pierwszy raz zada pytania, np. „Enable Remote Control? (y/n)” i „Trust ...? [y/N]”.
  Na każde odpowiedz: y i Enter.
  Kiedy pokaże adres albo kod QR, po prostu zamknij to okno krzyżykiem. Stacja działa dalej.

  Na telefonie: aplikacja Claude → Code → „$NAZWA” (ikona komputera z zieloną kropką).
  Narzędzia do płytek instalują się jeszcze w tle. Gdy skończą, pojawi się powiadomienie.

TEKST
for i in 10 9 8 7 6 5 4 3 2 1; do printf '\r  %2d ' "$i"; sleep 1; done; echo
tmux -L stacja attach -t stacja <&0 >&3 2>&4
