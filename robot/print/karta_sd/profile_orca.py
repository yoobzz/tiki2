# Spłaszcza profile Bambu z OrcaSlicera (inherits + include) do trzech plików JSON dla trybu wiersza poleceń.
#   python3 profile_orca.py <OrcaSlicer>/share/OrcaSlicer/profiles/BBL <katalog_wyj> <proces> <filament> [JSON ze zmianami]
# Zmiany: {"machine": {...}, "process": {...}, "filament": {...}} nadpisują wartości z profili.
import glob
import json
import os
import sys

R, OUT, PROCES, FILAMENT = sys.argv[1:5]
ZMIANY = json.loads(sys.argv[5]) if len(sys.argv) > 5 else {}
MASZYNA = "Bambu Lab A1 0.4 nozzle"


def indeks(typ):
    wynik = {}
    for f in glob.glob(os.path.join(R, typ, "**", "*.json"), recursive=True):
        try:
            wynik[json.load(open(f, encoding="utf-8")).get("name")] = f
        except (OSError, ValueError):
            pass
    return wynik


INDEKS = {t: indeks(t) for t in ("machine", "process", "filament")}


def pelny(typ, nazwa):
    d = json.load(open(INDEKS[typ][nazwa], encoding="utf-8"))
    wynik = {}
    if d.get("inherits"):
        wynik.update(pelny(typ, d["inherits"]))
    for inc in d.get("include", []):
        t = json.load(open(INDEKS[typ][inc], encoding="utf-8"))
        wynik.update({k: v for k, v in t.items() if k not in ("type", "name", "instantiation", "from", "setting_id")})
    wynik.update({k: v for k, v in d.items() if k not in ("inherits", "include")})
    return wynik


os.makedirs(OUT, exist_ok=True)
for typ, nazwa, plik in [("machine", MASZYNA, "maszyna.json"), ("process", PROCES, "proces.json"),
                         ("filament", FILAMENT, "filament.json")]:
    d = pelny(typ, nazwa)
    d.update(ZMIANY.get(typ, {}))
    json.dump(d, open(os.path.join(OUT, plik), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
