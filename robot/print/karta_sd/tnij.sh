#!/usr/bin/env bash
# Tnie płyty robota na gotowe pliki .gcode.3mf dla Bambu Lab A1 (karta SD).
# Wymaga OrcaSlicera 2.5 (wolny, jest w Nix: nix shell nixpkgs#orca-slicer nixpkgs#xvfb-run).
#   bash tnij.sh                         -> pliki obok tego skryptu
# Potem: python miniatury_sd.py (bpy) i python3 wykoncz.py.
set -euo pipefail
TU=$(cd "$(dirname "$0")" && pwd)
STL="$TU/../../stl"
ORCA=$(command -v orca-slicer)
BBL=$(dirname "$(readlink -f "$ORCA")")/../share/OrcaSlicer/profiles/BBL
ROB=$(mktemp -d)
trap 'rm -rf "$ROB"' EXIT

# PETG Basic, płyta Textured PEI, 0,2 mm, 3 ściany, 20% wypełnienia (jak w projektach .3mf).
# Układanie trzyma części 2 mm od krawędzi stołu (wykoncz.py przywraca w pliku pełny stół 256 mm).
python3 "$TU/profile_orca.py" "$BBL" "$ROB" \
  '{"process": {"wall_loops": "3", "sparse_infill_density": "20%", "curr_bed_type": "Textured PEI Plate"}, "machine": {"curr_bed_type": "Textured PEI Plate", "printable_area": ["2x2", "254x2", "254x254", "2x254"]}}'

tnij() {
  local n=$1; shift
  local czesci=()
  for c in "$@"; do czesci+=("$STL/$c.stl"); done
  mkdir -p "$ROB/$n"
  # OrcaSlicer zapisuje result.json w bieżącym folderze, więc tnie w folderze tymczasowym
  (cd "$ROB" && xvfb-run -a orca-slicer --datadir "$ROB/dane" \
    --load-settings "$ROB/maszyna.json;$ROB/proces.json" --load-filaments "$ROB/filament.json" \
    --orient 0 --arrange 1 --allow-rotations --slice 0 --outputdir "$ROB/$n" --export-3mf "$n.gcode.3mf" \
    "${czesci[@]}" > "$ROB/$n.log" 2>&1) || { tail -20 "$ROB/$n.log"; exit 1; }
  cp "$ROB/$n/$n.gcode.3mf" "$TU/"
  echo "gotowe: $n.gcode.3mf"
}

# Jeden kolor (biały), wszystko na jednej płycie. Próbka serwa osobno: 20 min przed 7 h.
tnij tiki_1_probka_serwa 07_probka_serwa
tnij tiki_2_wszystko 01_korpus 02_pokrywa 10_glowa_przod 11_glowa_plecy 12_opaska_glowy \
  05_opaska_tiki2 04_noga_x2 04_noga_x2 03_szyja 14_klawisz_mow
