# Projekty Bambu Studio (.3mf, niepocięte) z plików STL robota: do wgrania na MakerWorld jako profil wydruku
# i drukowania z telefonu przez Bambu Handy (chmura tnie pod Twoją drukarkę), albo do otwarcia w Bambu Studio.
#   python zrob_3mf.py
# Ustawienia drukarki i filamentu (A1, PETG Basic, 0,2 mm, 3 obrysy, 20 %, płyta PEI) bierze z projektu Tiki 2:
# ../../enclosure/print/tiki2_glowa_A1.3mf. Tylko biblioteka standardowa Pythona (+ opcjonalnie miniatury z pliku PNG).
import json
import os
import struct
import uuid
import zipfile

TU = os.path.dirname(os.path.abspath(__file__))
STL = os.path.join(TU, "..", "stl")
WZOR = os.path.join(TU, "..", "..", "enclosure", "print", "tiki2_glowa_A1.3mf")
STOL = 256.0               # A1: 256 × 256 mm
MARGINES, ODSTEP = 14.0, 8.0

JASNY, CZERWONY = "#E4E4E2", "#C0281E"
PLYTY = [
    ("tiki_nogi_A1_1_probka_serwa", "Próbka gniazda serwa (najpierw, ok. 15 min)", JASNY,
     ["07_probka_serwa"]),
    ("tiki_nogi_A1_2_korpus_pokrywa_nogi", "Korpus, pokrywa i dwie nogi (jasny PETG)", JASNY,
     ["01_korpus", "02_pokrywa", "04_noga_x2", "04_noga_x2"]),
    ("tiki_nogi_A1_3_czerwone", "Szyja i opaski z uszami (czerwony PETG)", CZERWONY,
     ["03_szyja", "05_opaska_tiki2", "12_opaska_glowy"]),
    ("tiki_nogi_A1_4_probka_okna", "Nowa głowa: próbka okna ekranu (najpierw)", JASNY,
     ["13_probka_okna"]),
    ("tiki_nogi_A1_5_nowa_glowa", "Nowa głowa: przód, plecy, klawisz MÓW (jasny PETG)", JASNY,
     ["10_glowa_przod", "11_glowa_plecy", "14_klawisz_mow"]),
]


def wczytaj_stl(sciezka):
    """Binarny STL -> (wierzchołki, trójkąty) ze zszytymi wierzchołkami."""
    d = open(sciezka, "rb").read()
    n = struct.unpack("<I", d[80:84])[0]
    idx, wierz, troj = {}, [], []
    for i in range(n):
        off = 84 + i * 50 + 12
        t = []
        for k in range(3):
            v = struct.unpack("<3f", d[off + k * 12: off + k * 12 + 12])
            klucz = (round(v[0], 5), round(v[1], 5), round(v[2], 5))
            if klucz not in idx:
                idx[klucz] = len(wierz)
                wierz.append(klucz)
            t.append(idx[klucz])
        if len(set(t)) == 3:
            troj.append(t)
    return wierz, troj


def krawedzie_ok(troj):
    """Każda krawędź siatki ma dokładnie dwa trójkąty (siatka szczelna)."""
    licz = {}
    for t in troj:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            k = (min(a, b), max(a, b))
            licz[k] = licz.get(k, 0) + 1
    return all(c == 2 for c in licz.values())


def obwiednia(wierz):
    return [min(v[i] for v in wierz) for i in range(3)], [max(v[i] for v in wierz) for i in range(3)]


def uloz(rozmiary):
    """Proste układanie półkami: zwraca środki (x, y) na stole; None, gdy się nie mieści."""
    x, y, wiersz, pozycje = MARGINES, MARGINES, 0.0, []
    for (w, d) in rozmiary:
        if x + w > STOL - MARGINES:
            x, y, wiersz = MARGINES, y + wiersz + ODSTEP, 0.0
        if y + d > STOL - MARGINES:
            return None
        pozycje.append((x + w / 2, y + d / 2))
        x += w + ODSTEP
        wiersz = max(wiersz, d)
    # całość na środek stołu
    x0 = min(p[0] - r[0] / 2 for p, r in zip(pozycje, rozmiary))
    x1 = max(p[0] + r[0] / 2 for p, r in zip(pozycje, rozmiary))
    y0 = min(p[1] - r[1] / 2 for p, r in zip(pozycje, rozmiary))
    y1 = max(p[1] + r[1] / 2 for p, r in zip(pozycje, rozmiary))
    dx, dy = STOL / 2 - (x0 + x1) / 2, STOL / 2 - (y0 + y1) / 2
    return [(p[0] + dx, p[1] + dy) for p in pozycje]


def f(v):
    return ("%.6f" % v).rstrip("0").rstrip(".") if "." in ("%.6f" % v) else "%.6f" % v


NAG = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
       'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
       'xmlns:BambuStudio="http://schemas.bambulab.com/package/2021" '
       'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n')


def obiekt_xml(oid, puuid, wierz, troj, srodek):
    w = [NAG, ' <metadata name="BambuStudio:3mfVersion">1</metadata>\n <resources>\n',
         f'  <object id="{oid}" p:UUID="{puuid}" type="model">\n   <mesh>\n    <vertices>\n']
    for v in wierz:
        w.append(f'     <vertex x="{f(v[0] - srodek[0])}" y="{f(v[1] - srodek[1])}" z="{f(v[2] - srodek[2])}"/>\n')
    w.append("    </vertices>\n    <triangles>\n")
    for t in troj:
        w.append(f'     <triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"/>\n')
    w.append("    </triangles>\n   </mesh>\n  </object>\n </resources>\n <build/>\n</model>\n")
    return "".join(w)


def zrob(nazwa, tytul, kolor, czesci, ustawienia, miniatura=None):
    siatki = []
    for c in czesci:
        wierz, troj = wczytaj_stl(os.path.join(STL, c + ".stl"))
        mn, mx = obwiednia(wierz)
        siatki.append((c, wierz, troj, mn, mx, krawedzie_ok(troj)))
    rozm = [(s[4][0] - s[3][0], s[4][1] - s[3][1]) for s in siatki]
    poz = uloz(rozm)
    if poz is None:
        raise SystemExit(f"{nazwa}: części nie mieszczą się na stole {STOL} mm")

    pliki = {}
    zasoby, budowa, rels, obiekty_cfg, instancje = [], [], [], [], []
    for i, ((c, wierz, troj, mn, mx, szczelna), (px, py)) in enumerate(zip(siatki, poz)):
        sub_id, top_id = 2 * i + 1, 2 * i + 2
        srodek = [(mn[k] + mx[k]) / 2 for k in range(3)]
        sciezka = f"3D/Objects/object_{i + 1}.model"
        pliki[sciezka] = obiekt_xml(sub_id, str(uuid.uuid4()), wierz, troj, srodek)
        tr_komp = f"1 0 0 0 1 0 0 0 1 {f(srodek[0])} {f(srodek[1])} {f(srodek[2])}"
        zasoby.append(f'  <object id="{top_id}" p:UUID="{uuid.uuid4()}" type="model">\n   <components>\n'
                      f'    <component p:path="/{sciezka}" objectid="{sub_id}" p:UUID="{uuid.uuid4()}" transform="{tr_komp}"/>\n'
                      f'   </components>\n  </object>\n')
        # obiekt w STL ma spód na z = 0 i środek w XY; ustawiamy środek obwiedni na (px, py)
        tx, ty, tz = px - (mn[0] + mx[0]) / 2, py - (mn[1] + mx[1]) / 2, -mn[2]
        budowa.append(f'  <item objectid="{top_id}" p:UUID="{uuid.uuid4()}" transform="1 0 0 0 1 0 0 0 1 {f(tx)} {f(ty)} {f(tz)}" printable="1"/>\n')
        rels.append(f' <Relationship Target="/{sciezka}" Id="rel-{i + 1}" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n')
        nazwa_obj = c + ".stl"
        mat = f"1 0 0 {f(srodek[0])} 0 1 0 {f(srodek[1])} 0 0 1 {f(srodek[2])} 0 0 0 1"
        obiekty_cfg.append(
            f'  <object id="{top_id}">\n    <metadata key="name" value="{nazwa_obj}"/>\n    <metadata key="extruder" value="1"/>\n'
            f'    <metadata face_count="{len(troj)}"/>\n'
            f'    <part id="{sub_id}" subtype="normal_part" uuid="{uuid.uuid4()}">\n'
            f'      <metadata key="name" value="{nazwa_obj}"/>\n      <metadata key="matrix" value="{mat}"/>\n'
            f'      <metadata key="source_file" value="{nazwa_obj}"/>\n      <metadata key="source_object_id" value="0"/>\n'
            f'      <metadata key="source_volume_id" value="0"/>\n'
            f'      <metadata key="source_offset_x" value="{f(srodek[0])}"/>\n      <metadata key="source_offset_y" value="{f(srodek[1])}"/>\n'
            f'      <metadata key="source_offset_z" value="{f(srodek[2])}"/>\n'
            f'      <mesh_stat face_count="{len(troj)}" edges_fixed="0" degenerate_facets="0" facets_removed="0" facets_reversed="0" backwards_edges="0"/>\n'
            f'    </part>\n  </object>\n')
        instancje.append(f'    <model_instance>\n      <metadata key="object_id" value="{top_id}"/>\n'
                         f'      <metadata key="instance_id" value="0"/>\n      <metadata key="identify_id" value="{100 + i}"/>\n    </model_instance>\n')
        print(f"  {c:18s} {len(troj):6d} trójkątów, szczelna={szczelna}, środek na stole ({px:.0f}, {py:.0f})")

    dzis = "2026-12-02"
    meta = "".join(f' <metadata name="{k}">{v}</metadata>\n' for k, v in [
        ("Application", "BambuStudio-02.08.02.61"), ("BambuStudio:3mfVersion", "1"), ("Copyright", ""),
        ("CreationDate", dzis), ("Description", ""), ("Designer", ""), ("DesignerCover", ""), ("DesignerUserId", ""),
        ("License", "CC BY-NC-SA 4.0"), ("ModificationDate", dzis), ("Origin", ""), ("ProfileCover", ""),
        ("ProfileDescription", tytul), ("ProfileTitle", tytul), ("Title", "Tiki na nogach")])
    pliki["3D/3dmodel.model"] = (NAG + meta + " <resources>\n" + "".join(zasoby) + " </resources>\n"
                                 f' <build p:UUID="{uuid.uuid4()}">\n' + "".join(budowa) + " </build>\n</model>\n")
    pliki["3D/_rels/3dmodel.model.rels"] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
                                            + "".join(rels) + "</Relationships>")
    miniatury = ""
    if miniatura:
        miniatury = ('    <metadata key="thumbnail_file" value="Metadata/plate_1.png"/>\n')
    pliki["Metadata/model_settings.config"] = (
        '<?xml version="1.0" encoding="UTF-8"?>\n<config>\n' + "".join(obiekty_cfg) +
        '  <plate>\n    <metadata key="plater_id" value="1"/>\n    <metadata key="plater_name" value=""/>\n'
        '    <metadata key="locked" value="false"/>\n    <metadata key="filament_map_mode" value="Auto For Flush"/>\n'
        '    <metadata key="filament_maps" value="1"/>\n    <metadata key="filament_volume_maps" value="0"/>\n'
        + miniatury + "".join(instancje) + "  </plate>\n  <assemble>\n  </assemble>\n</config>\n")
    ust = dict(ustawienia)
    ust["filament_colour"] = [kolor]
    pliki["Metadata/project_settings.config"] = json.dumps(ust, indent=4, ensure_ascii=False)
    pliki["Metadata/filament_sequence.json"] = '{"plate_1":{"nozzle_sequence":[0],"optimal_assignment":[0],"sequence":[1]}}'
    rel_glowne = ['<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n',
                  ' <Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n']
    if miniatura:
        rel_glowne += [' <Relationship Target="/Metadata/plate_1.png" Id="rel-2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/thumbnail"/>\n',
                       ' <Relationship Target="/Metadata/plate_1.png" Id="rel-4" Type="http://schemas.bambulab.com/package/2021/cover-thumbnail-middle"/>\n',
                       ' <Relationship Target="/Metadata/plate_1_small.png" Id="rel-5" Type="http://schemas.bambulab.com/package/2021/cover-thumbnail-small"/>\n']
    pliki["_rels/.rels"] = "".join(rel_glowne) + "</Relationships>"
    pliki["[Content_Types].xml"] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">\n'
                                    ' <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>\n'
                                    ' <Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>\n'
                                    ' <Default Extension="png" ContentType="image/png"/>\n'
                                    ' <Default Extension="gcode" ContentType="text/x.gcode"/>\n</Types>')
    wyj = os.path.join(TU, nazwa + ".3mf")
    with zipfile.ZipFile(wyj, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", pliki.pop("[Content_Types].xml"))
        z.writestr("_rels/.rels", pliki.pop("_rels/.rels"))
        for k in sorted(pliki):
            z.writestr(k, pliki[k])
        if miniatura:
            z.write(miniatura[0], "Metadata/plate_1.png")
            z.write(miniatura[1], "Metadata/plate_1_small.png")
    return wyj, [(c, p) for c, p in zip(czesci, poz)]


if __name__ == "__main__":
    import sys
    ustawienia = json.loads(zipfile.ZipFile(WZOR).read("Metadata/project_settings.config"))
    for nazwa, tytul, kolor, czesci in PLYTY:
        mini = (os.path.join(TU, "miniatury", nazwa + ".png"), os.path.join(TU, "miniatury", nazwa + "_small.png"))
        mini = mini if all(os.path.exists(m) for m in mini) else None
        print(nazwa)
        wyj, poz = zrob(nazwa, tytul, kolor, czesci, ustawienia, mini)
        if "--uklad" in sys.argv:
            print(json.dumps({"plik": wyj, "czesci": poz}))
        print("  ->", os.path.relpath(wyj, TU), f"{os.path.getsize(wyj) / 1e6:.1f} MB", "z miniaturą" if mini else "bez miniatury")
