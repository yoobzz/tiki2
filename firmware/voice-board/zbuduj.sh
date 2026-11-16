#!/bin/zsh
# Kompilacja firmware Tiki dla pieska ZZPET.
# 1) scripts/build.py: płytka tiki-zzpet, język polski;
# 2) zamiana słowa budzącego na własne (MultiNet7, pinyin), bo build.py tego nie umie:
#    SLOWO="ti ji" (domyślnie), POKAZ="tiki", PROG=10 (1-99, mniej = czulsze).
#    SLOWO=hiesp zostawia standardowe „Hi ESP”.
set -e
TU=$(cd "$(dirname $0)" && pwd)
SLOWO=${SLOWO:-ti ji}
POKAZ=${POKAZ:-tiki}
PROG=${PROG:-10}
IDF=${IDF:-$HOME/esp/esp-idf-v6.1}   # ESP-IDF release/v6.1
. $IDF/export.sh > /dev/null
cd "$TU/xiaozhi-esp32"
python scripts/build.py tiki-zzpet --language pl-PL

if [[ "$SLOWO" != "hiesp" ]]; then
  python3 - "$SLOWO" "$POKAZ" "$PROG" <<'EOF'
import re, sys
slowo, pokaz, prog = sys.argv[1:4]
p = 'sdkconfig'
s = open(p).read()
for k in ('CONFIG_USE_AFE_WAKE_WORD', 'CONFIG_SR_WN_WN9_HIESP', 'CONFIG_SR_MN_CN_NONE',
          'CONFIG_USE_CUSTOM_WAKE_WORD', 'CONFIG_SR_MN_CN_MULTINET7_QUANT', 'CONFIG_CUSTOM_WAKE_WORD',
          'CONFIG_CUSTOM_WAKE_WORD_DISPLAY', 'CONFIG_CUSTOM_WAKE_WORD_THRESHOLD'):
    s = re.sub(rf'^(# )?{k}( is not set|=.*)$\n', '', s, flags=re.M)
s += ('# CONFIG_USE_AFE_WAKE_WORD is not set\n'
      '# CONFIG_SR_WN_WN9_HIESP is not set\n'
      'CONFIG_USE_CUSTOM_WAKE_WORD=y\n'
      f'CONFIG_CUSTOM_WAKE_WORD="{slowo}"\n'
      f'CONFIG_CUSTOM_WAKE_WORD_DISPLAY="{pokaz}"\n'
      f'CONFIG_CUSTOM_WAKE_WORD_THRESHOLD={prog}\n'
      'CONFIG_SR_MN_CN_MULTINET7_QUANT=y\n')
open(p, 'w').write(s)
EOF
  idf.py build
  grep -E '^CONFIG_(USE_CUSTOM_WAKE_WORD|CUSTOM_WAKE_WORD|SR_MN_CN_MULTINET7_QUANT|USE_AFE_WAKE_WORD|SR_WN_WN9)' sdkconfig
fi
echo "gotowe: $TU/xiaozhi-esp32/build"
