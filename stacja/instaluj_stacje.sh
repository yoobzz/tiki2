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

WERSJA_SYSTEMU=2   # podnieś, gdy zmienia się krok 1
w_grupie() { id -nG "$USER" | tr ' ' '\n' | grep -qx "$1"; }
system_gotowy() {
  dpkg -s tmux git python3-serial python3-venv cmake ninja-build udisks2 >/dev/null 2>&1 &&
    w_grupie dialout && [ -f "/var/lib/systemd/linger/$USER" ] && [ -f /etc/udev/rules.d/99-stacja-tiki.rules ] &&
    [ "$(cat /etc/stacja-tiki/wersja 2>/dev/null)" = "$WERSJA_SYSTEMU" ]
}

if system_gotowy; then
  ok "Już zrobione wcześniej."
else
  ROOT_SKRYPT=$(mktemp /tmp/stacja-root.XXXXXX)
  cat > "$ROOT_SKRYPT" <<'KONIEC_ROOT'
#!/bin/bash
set -e
U="$1"
WERSJA_SYSTEMU="$2"
export DEBIAN_FRONTEND=noninteractive
APT="apt-get -y -o DPkg::Lock::Timeout=900"
$APT update
$APT install git wget curl ca-certificates tmux zsh unzip xz-utils perl \
  python3 python3-pip python3-venv python3-serial \
  flex bison gperf cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0 \
  libnotify-bin udisks2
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
# karta SD do drukarki: stacja (usługa w tle, bez okienek) może ją zamontować i odmontować
mkdir -p /etc/polkit-1/rules.d /etc/polkit-1/localauthority/50-local.d
cat > /etc/polkit-1/rules.d/49-stacja-tiki.rules <<REGULA
// Stacja Tiki: $U montuje, odmontowuje i wysuwa nośniki wymienne (karta SD do drukarki)
// także z usługi stacji, która działa bez sesji na pulpicie. Dyski systemowe nadal wymagają hasła.
polkit.addRule(function(action, subject) {
  var akcje = ["org.freedesktop.udisks2.filesystem-mount",
               "org.freedesktop.udisks2.filesystem-mount-other-seat",
               "org.freedesktop.udisks2.filesystem-unmount-others",
               "org.freedesktop.udisks2.eject-media",
               "org.freedesktop.udisks2.eject-media-other-seat"];
  if (subject.user == "$U" && akcje.indexOf(action.id) >= 0) {
    return polkit.Result.YES;
  }
});
REGULA
# to samo dla starszego polkit (Ubuntu 22.04)
cat > /etc/polkit-1/localauthority/50-local.d/49-stacja-tiki.pkla <<REGULA
[Stacja Tiki: karta SD]
Identity=unix-user:$U
Action=org.freedesktop.udisks2.filesystem-mount;org.freedesktop.udisks2.filesystem-mount-other-seat;org.freedesktop.udisks2.filesystem-unmount-others;org.freedesktop.udisks2.eject-media;org.freedesktop.udisks2.eject-media-other-seat
ResultAny=yes
ResultInactive=yes
ResultActive=yes
REGULA
# stacja działa od włączenia komputera, także bez logowania się na pulpit
loginctl enable-linger "$U"
# i nie zasypia, bo wtedy telefon jej nie widzi
systemctl mask sleep.target suspend.target hibernate.target hybrid-sleep.target
# wersja zmian systemowych: instalator sprawdza ją, bo reguły polkit nie są czytelne dla użytkownika
mkdir -p /etc/stacja-tiki && echo "$WERSJA_SYSTEMU" > /etc/stacja-tiki/wersja
echo "ROOT_OK"
KONIEC_ROOT
  echo "Zaraz pojawi się okienko z prośbą o hasło do tego komputera."
  RC=127
  if command -v pkexec >/dev/null 2>&1; then pkexec /bin/bash "$ROOT_SKRYPT" "$USER" "$WERSJA_SYSTEMU"; RC=$?; fi
  if [ "$RC" = 126 ] || [ "$RC" = 127 ]; then     # okienko zamknięte albo go nie ma
    uwaga "Okienko z hasłem się nie udało. Wpisz hasło tutaj, w terminalu (nie widać go przy pisaniu):"
    sudo /bin/bash "$ROOT_SKRYPT" "$USER" "$WERSJA_SYSTEMU" <&0 >&3 2>&4; RC=$?
  fi
  rm -f "$ROOT_SKRYPT"
  if system_gotowy; then ok "Pakiety, dostęp do USB i karty SD, start przy włączeniu, bez usypiania."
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
- `tiki-karta`: kopiuje gotowe wydruki robota (`.gcode.3mf` dla Bambu Lab A1) na kartę SD włożoną do tego komputera. Opis niżej.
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

## Wydruki na kartę SD (drukarka Bambu Lab A1)
Gdy użytkownik prosi o wgranie wydruków na kartę („wgraj wydruki na kartę”, „karta jest w NUC-u”):
1. `tiki-karta --sprawdz`: pokazuje pliki i nośniki wymienne. Pendrive z instalatorem stacji jest oznaczony i pomijany.
2. `tiki-karta`: pobiera najnowsze pliki z GitHuba (bez internetu bierze ostatnio pobrane), kopiuje je do głównego folderu karty, sprawdza sumy i odmontowuje kartę.
   - Gdy podłączonych nośników jest kilka, zapytaj, który to karta, i użyj `tiki-karta --urzadzenie /dev/...`.
   - Gdy karta ma inny system plików niż FAT32/exFAT, nie formatuj jej sam: poproś o sformatowanie jej w drukarce.
3. Napisz, że można wyjąć kartę, włożyć ją do drukarki i wybrać plik na ekranie drukarki. Przypomnij, żeby najpierw wydrukować próbkę serwa (kwadrans), a plik z nową głową tylko wtedy, gdy ktoś jej chce. Szczegóły są w `tiki2/robot/print/karta_sd/README.md`.
Pliki powstają w `tiki2/robot/print/karta_sd/` (`tnij.sh`, OrcaSlicer). Nie tnij ich na stacji, chyba że użytkownik poprosi.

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

cat > "$HOME/.local/bin/tiki-karta" <<'KONIEC_KARTA'
#!/usr/bin/env python3
"""tiki-karta [--sprawdz] [--urzadzenie /dev/sdX1] [--zostaw]

Kopiuje gotowe wydruki robota (.gcode.3mf dla Bambu Lab A1) na kartę SD włożoną do tego komputera.
  1. pobiera najnowsze pliki z GitHuba (bez internetu bierze ostatnio pobrane),
  2. szuka karty SD (pomija dyski systemowe i pendrive z instalatorem stacji),
  3. kopiuje pliki do głównego folderu karty, sprawdza sumy kontrolne i odmontowuje kartę.
--sprawdz      tylko pokaż pliki i znalezione karty, niczego nie kopiuj
--urzadzenie   wskaż partycję karty, gdy podłączonych nośników jest kilka (np. /dev/sdb1)
--zostaw       nie odmontowuj karty po skopiowaniu
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.request

ZRODLO = os.environ.get("TIKI_KARTA_ZRODLO", "https://raw.githubusercontent.com/yoobzz/tiki2")
GALEZIE = ["refs/heads/claude/affectionate-rubin-yxc6ak", "refs/heads/main"]
SCIEZKA = "robot/print/karta_sd"
SCHOWEK = os.path.expanduser("~/stacja/wydruki")
REPO = os.path.expanduser("~/stacja/tiki2/" + SCIEZKA)
SYSTEMOWE = {"/", "/boot", "/boot/efi", "/home", "/usr", "/var", "[SWAP]"}
PODOBNE_DO_SD = re.compile(r"\bSD\b|SDXC|SDHC|MMC|CRW|card|reader|multi", re.I)


def sha256(sciezka, bez_pamieci=False):
    h = hashlib.sha256()
    with open(sciezka, "rb") as f:
        if bez_pamieci:   # czytaj z karty, nie z pamięci podręcznej systemu
            try:
                os.posix_fadvise(f.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
            except (AttributeError, OSError):
                pass
        for kawalek in iter(lambda: f.read(1 << 20), b""):
            h.update(kawalek)
    return h.hexdigest()


def lista_z_tekstu(tekst):
    wynik = []
    for linia in tekst.splitlines():
        czesci = linia.split()
        if len(czesci) == 2 and re.fullmatch(r"[0-9a-f]{64}", czesci[0]) and czesci[1].endswith(".gcode.3mf") \
                and "/" not in czesci[1]:
            wynik.append((czesci[0], czesci[1].lstrip("*")))
    return wynik


def komplet(folder, lista):
    return lista and all(os.path.isfile(os.path.join(folder, n)) and sha256(os.path.join(folder, n)) == h
                         for h, n in lista)


def pobierz():
    """Zwraca (folder, lista [(sha256, nazwa)], opis źródła)."""
    os.makedirs(SCHOWEK, exist_ok=True)
    for galaz in GALEZIE:
        baza = f"{ZRODLO}/{galaz}/{SCIEZKA}"
        try:
            with urllib.request.urlopen(baza + "/LISTA.txt", timeout=30) as r:
                lista = lista_z_tekstu(r.read().decode())
        except Exception:
            continue
        if not lista:
            continue
        try:
            for h, n in lista:
                cel = os.path.join(SCHOWEK, n)
                if os.path.isfile(cel) and sha256(cel) == h:
                    continue
                print(f"  pobieram {n}")
                with urllib.request.urlopen(f"{baza}/{n}", timeout=120) as r, open(cel + ".part", "wb") as f:
                    shutil.copyfileobj(r, f)
                if sha256(cel + ".part") != h:
                    raise ValueError(f"zła suma kontrolna: {n}")
                os.replace(cel + ".part", cel)
        except Exception as e:
            print(f"  ! pobieranie z GitHuba przerwane: {e}")
            break
        with open(os.path.join(SCHOWEK, "LISTA.txt"), "w") as f:
            f.writelines(f"{h}  {n}\n" for h, n in lista)
        return SCHOWEK, lista, "GitHub (najnowsze)"
    for folder, opis in ((SCHOWEK, "ostatnio pobrane (bez internetu)"), (REPO, "repozytorium na stacji")):
        try:
            lista = lista_z_tekstu(open(os.path.join(folder, "LISTA.txt")).read())
        except OSError:
            continue
        if komplet(folder, lista):
            return folder, lista, opis
    return None, [], ""


def tak(v):
    return v in (True, 1, "1", "true")


def nosniki():
    """Partycje (albo całe nośniki bez partycji) na kartach, czytnikach i pendrive'ach."""
    out = subprocess.run(["lsblk", "-J", "-b", "-p", "-o",
                          "NAME,TYPE,RM,HOTPLUG,TRAN,FSTYPE,LABEL,MOUNTPOINT,SIZE,MODEL,VENDOR"],
                         capture_output=True, text=True, check=True).stdout
    wynik = []
    for dysk in json.loads(out).get("blockdevices", []):
        if dysk.get("type") != "disk":
            continue
        czesci = dysk.get("children") or [dysk]
        if any((c.get("mountpoint") or "") in SYSTEMOWE for c in czesci):
            continue
        nazwa = dysk.get("name") or ""
        if not (tak(dysk.get("rm")) or tak(dysk.get("hotplug")) or dysk.get("tran") == "usb" or "mmcblk" in nazwa):
            continue
        opis_dysku = " ".join(x.strip() for x in (dysk.get("vendor") or "", dysk.get("model") or "") if x and x.strip())
        for c in czesci:
            if not c.get("fstype"):
                continue
            wynik.append({
                "dev": c["name"], "dysk": nazwa, "fs": c.get("fstype"), "etykieta": c.get("label") or "",
                "montaz": c.get("mountpoint") or "", "rozmiar": int(c.get("size") or 0), "opis": opis_dysku,
                "sd": "mmcblk" in nazwa or bool(PODOBNE_DO_SD.search(opis_dysku)),
            })
    return wynik


def to_pendrive_stacji(n):
    return bool(n["montaz"]) and any(os.path.exists(os.path.join(n["montaz"], p))
                                     for p in ("STACJA_TIKI.desktop", "instaluj_stacje.sh"))


def opis(n):
    gb = n["rozmiar"] / 1e9
    return (f'{n["dev"]}  {gb:.1f} GB  {n["fs"]}  „{n["etykieta"] or "bez nazwy"}”  {n["opis"] or "?"}'
            + (f'  (zamontowana: {n["montaz"]})' if n["montaz"] else ""))


def wybierz(lista, urzadzenie):
    if urzadzenie:
        pasujace = [n for n in lista if n["dev"] == urzadzenie]
        if not pasujace:
            sys.exit(f"Nie widzę {urzadzenie} wśród nośników wymiennych.")
        return pasujace[0]
    lista = [n for n in lista if not to_pendrive_stacji(n)]
    if len(lista) == 1:
        return lista[0]
    sd = [n for n in lista if n["sd"]]
    if len(sd) == 1:
        return sd[0]
    if not lista:
        sys.exit("Nie widzę karty SD. Włóż kartę z drukarki do czytnika (albo czytnik USB do komputera) "
                 "i uruchom mnie jeszcze raz.")
    print("Widzę kilka nośników i nie wiem, który to karta z drukarki:")
    for n in lista:
        print("  " + opis(n))
    print("Wyjmij te, które nie są kartą, albo wskaż kartę: tiki-karta --urzadzenie /dev/...")
    sys.exit(2)


def zamontuj(n):
    if n["montaz"]:
        return n["montaz"]
    r = subprocess.run(["udisksctl", "mount", "-b", n["dev"], "--no-user-interaction"],
                       capture_output=True, text=True)
    m = subprocess.run(["findmnt", "-n", "-o", "TARGET", "--source", n["dev"]],
                       capture_output=True, text=True).stdout.strip().splitlines()
    if not m:
        sys.exit(f"Nie mogę zamontować karty {n['dev']}: {(r.stderr or r.stdout).strip()}")
    return m[0]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sprawdz", action="store_true")
    a.add_argument("--urzadzenie")
    a.add_argument("--zostaw", action="store_true")
    arg = a.parse_args()

    print("Wydruki robota:")
    folder, lista, zrodlo = pobierz()
    if not lista:
        sys.exit("Nie mam plików do skopiowania: brak internetu i nic nie zostało pobrane wcześniej.")
    razem = sum(os.path.getsize(os.path.join(folder, n)) for _, n in lista)
    print(f"  źródło: {zrodlo}, {len(lista)} plików, {razem / 1e6:.1f} MB")
    for _, n in lista:
        print(f"  - {n}")

    wszystkie = nosniki()
    if arg.sprawdz:
        print("Nośniki wymienne:" if wszystkie else "Nie widzę żadnego nośnika wymiennego.")
        for n in wszystkie:
            znacznik = "  [pendrive stacji]" if to_pendrive_stacji(n) else ("  [karta SD?]" if n["sd"] else "")
            print("  " + opis(n) + znacznik)
        return

    karta = wybierz(wszystkie, arg.urzadzenie)
    print("Karta: " + opis(karta))
    if karta["fs"] not in ("vfat", "exfat"):
        sys.exit(f"Karta ma system plików {karta['fs']}. Drukarka czyta FAT32 albo exFAT: "
                 "sformatuj kartę w drukarce (Ustawienia, karta SD, Formatuj) i spróbuj jeszcze raz.")
    cel = zamontuj(karta)
    brakuje = sum(os.path.getsize(os.path.join(folder, n)) for h, n in lista
                  if not (os.path.isfile(os.path.join(cel, n)) and sha256(os.path.join(cel, n)) == h))
    if shutil.disk_usage(cel).free < brakuje + (1 << 20):
        sys.exit(f"Na karcie jest za mało miejsca (potrzeba {brakuje / 1e6:.1f} MB).")

    for h, n in lista:
        doc = os.path.join(cel, n)
        if os.path.isfile(doc) and sha256(doc) == h:
            print(f"  ✔ {n} (już był)")
            continue
        tmp = os.path.join(cel, n + ".part")
        with open(os.path.join(folder, n), "rb") as zr, open(tmp, "wb") as f:
            shutil.copyfileobj(zr, f, 1 << 20)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, doc)
        os.sync()
        if sha256(doc, bez_pamieci=True) != h:
            sys.exit(f"  ✘ {n}: plik na karcie różni się od oryginału. Karta może być uszkodzona.")
        print(f"  ✔ {n}")

    os.sync()
    if arg.zostaw:
        print(f"Gotowe. Karta zostaje zamontowana w {cel}.")
        return
    r = subprocess.run(["udisksctl", "unmount", "-b", karta["dev"], "--no-user-interaction"],
                       capture_output=True, text=True)
    if r.returncode == 0:
        print("Gotowe. Karta odmontowana: możesz ją wyjąć i włożyć do drukarki.")
    else:
        print("Pliki są na karcie, ale nie mogę jej odmontować: "
              f"{(r.stderr or r.stdout).strip()}\nZanim ją wyjmiesz, kliknij ikonę wysuwania przy karcie w menedżerze plików.")
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        subprocess.run(["notify-send", "-i", "media-flash", "Wydruki na karcie",
                        "Włóż kartę do drukarki i wybierz plik na jej ekranie."], check=False)


if __name__ == "__main__":
    main()
KONIEC_KARTA
chmod +x "$HOME/.local/bin/tiki-karta"

# ikona na pulpicie: „Wydruki Tiki na kartę SD”
PULPIT=$(xdg-user-dir DESKTOP 2>/dev/null || true)
{ [ -z "$PULPIT" ] || [ "$PULPIT" = "$HOME" ]; } && PULPIT="$HOME/Desktop"
mkdir -p "$PULPIT"
IKONA="$PULPIT/wydruki-tiki-na-karte.desktop"
cat > "$IKONA" <<KONIEC_IKONA
[Desktop Entry]
Type=Application
Version=1.0
Name=Wydruki Tiki na kartę SD
Comment=Kopiuje gotowe pliki dla drukarki Bambu Lab A1 na włożoną kartę SD
Icon=media-flash
Terminal=false
Exec=xfce4-terminal --hold --title=Karta-SD --geometry=100x30 -x $HOME/.local/bin/tiki-karta
KONIEC_IKONA
chmod +x "$IKONA"
# Xfce uruchamia ikonę bez pytania, gdy zna jej sumę kontrolną
gio set "$IKONA" metadata::xfce-exe-checksum "$(sha256sum "$IKONA" | cut -d' ' -f1)" 2>/dev/null || true
gio set "$IKONA" metadata::trusted true 2>/dev/null || true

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

# Claude może bez pytania: arduino-cli, tiki-port, tiki-karta, ls i podgląd/pobieranie z gita.
# Wgrywanie esptool / ESP-IDF i wszystko inne nadal wymaga Twojej zgody w aplikacji.
python3 - "$HOME/.claude/settings.json" <<'KONIEC_JSON'
import json, os, sys
p = sys.argv[1]
try:
    s = json.load(open(p))
except Exception:
    s = {}
reguly = ["Bash(arduino-cli *)", "Bash(tiki-port *)", "Bash(tiki-karta)", "Bash(tiki-karta *)", "Bash(ls *)",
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
ok "CLAUDE.md, tiki-port, tiki-karta, ikona na pulpicie, usługa stacja-tiki, uprawnienia Claude."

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
