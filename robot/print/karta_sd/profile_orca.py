# Spłaszcza profile Bambu z OrcaSlicera (inherits + include) do trzech plików JSON dla trybu wiersza poleceń.
#   python3 profile_orca.py <OrcaSlicer>/share/OrcaSlicer/profiles/BBL <katalog_wyj> [JSON ze zmianami]
# Spłaszcza profile OrcaSlicer (inherits + include) do pełnych plików JSON dla CLI.
import json, os, sys
R = sys.argv[1]; OUT = sys.argv[2]
def wczytaj(typ, nazwa):
    return json.load(open(os.path.join(R, typ, nazwa + ".json"), encoding="utf-8"))
def pelny(typ, nazwa):
    d = wczytaj(typ, nazwa)
    wynik = {}
    if "inherits" in d and d["inherits"]:
        wynik.update(pelny(typ, d["inherits"]))
    for inc in d.get("include", []):
        t = wczytaj(typ, inc)
        wynik.update({k: v for k, v in t.items() if k not in ("type", "name", "instantiation", "from", "setting_id")})
    wynik.update({k: v for k, v in d.items() if k not in ("inherits", "include")})
    return wynik
zmiany = json.loads(sys.argv[3]) if len(sys.argv) > 3 else {}
for typ, nazwa, plik in [("machine", "Bambu Lab A1 0.4 nozzle", "maszyna.json"),
                         ("process", "0.20mm Standard @BBL A1", "proces.json"),
                         ("filament", "Bambu PETG Basic @BBL A1", "filament.json")]:
    d = pelny(typ, nazwa)
    d.update(zmiany.get(typ, {}))
    json.dump(d, open(os.path.join(OUT, plik), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print(plik, len(d), "kluczy", d.get("name"))
