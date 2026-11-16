#!/bin/zsh
# Wgrywa otwarte Xiaozhi (płytka tiki-zzpet) na pieska ZZPET.
# 1) sprawdza numer seryjny USB (= MAC z PIESEK_MAC), bez resetu płytki,
# 2) robi kopię całego flasha 16 MB do ./kopie/ (pomiń: BEZ_KOPII=1). Kopia zawiera hasło Wi-Fi jawnym tekstem.
# 3) wgrywa bootloader, tablicę partycji, ota_data, aplikację i assets; NVS (Wi-Fi, UUID) zostaje.
set -e
# esptool 5.6 z ESP-IDF (brew 5.2 zrywał odczyt flasha przez USB-Serial/JTAG)
IDF=${IDF:-$HOME/esp/esp-idf-v6.1}
. $IDF/export.sh > /dev/null
ESPTOOL=(python -m esptool)
TU=$(cd "$(dirname $0)" && pwd)
PY=${PY:-python3}   # python z pyserial do sprawdzenia portu
BUILD=$TU/xiaozhi-esp32/build

port() { $PY "$TU/sprawdz_pieska.py"; }

PORT=$(port)
echo "piesek na $PORT"

if [[ -z "$BEZ_KOPII" ]]; then
  mkdir -p "$TU/kopie"
  KOPIA=$TU/kopie/zzpet-s3_$(date +%Y%m%d-%H%M)_flash_16MB.bin
  $ESPTOOL --chip esp32s3 -p "$PORT" read-flash 0 0x1000000 "$KOPIA"
  shasum -a 256 "$KOPIA" | tee "$KOPIA.sha256"
  PORT=$(port)
fi

cd "$BUILD"
$ESPTOOL --chip esp32s3 -p "$PORT" --before default-reset --after hard-reset \
  write-flash $(cat flash_args | tr '\n' ' ')
echo "wgrane; log: $PY -m serial.tools.miniterm $PORT 115200"
