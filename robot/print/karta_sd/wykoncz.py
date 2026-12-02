# Dokłada do plików .gcode.3mf miniatury (png/), kolor filamentu i kod modelu drukarki A1 (N2S).
# G-code zostaje bajt w bajt ten sam, więc suma MD5 w pliku dalej się zgadza.
#   python3 wykoncz.py
import glob
import hashlib
import json
import os
import re
import zipfile

TU = os.path.dirname(os.path.abspath(__file__))
JASNY, CZERWONY = "#E4E4E2", "#C0281E"
REL = ('<Relationship Target="/Metadata/plate_1.png" Id="rel-2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/thumbnail"/>\n'
       ' <Relationship Target="/Metadata/plate_1.png" Id="rel-4" Type="http://schemas.bambulab.com/package/2021/cover-thumbnail-middle"/>\n'
       ' <Relationship Target="/Metadata/plate_1_small.png" Id="rel-5" Type="http://schemas.bambulab.com/package/2021/cover-thumbnail-small"/>\n')

for plik in sorted(glob.glob(os.path.join(TU, "*.gcode.3mf"))):
    nazwa = os.path.basename(plik)[:-len(".gcode.3mf")]
    kolor = CZERWONY if "czerwon" in nazwa else JASNY
    with zipfile.ZipFile(plik) as z:
        pliki = {i.filename: z.read(i.filename) for i in z.infolist()}
    g = pliki["Metadata/plate_1.gcode"]
    assert hashlib.md5(g).hexdigest().upper() == pliki["Metadata/plate_1.gcode.md5"].decode().strip().upper(), nazwa
    for k in [k for k in pliki if k.endswith(".png")]:
        del pliki[k]
    mini = os.path.join(TU, "png", nazwa)
    pliki["Metadata/plate_1.png"] = open(mini + ".png", "rb").read()
    pliki["Metadata/plate_1_small.png"] = open(mini + "_small.png", "rb").read()

    ms = pliki["Metadata/model_settings.config"].decode()
    if "thumbnail_file" not in ms:
        ms = ms.replace('<metadata key="gcode_file" value="Metadata/plate_1.gcode"/>',
                        '<metadata key="gcode_file" value="Metadata/plate_1.gcode"/>\n'
                        '    <metadata key="thumbnail_file" value="Metadata/plate_1.png"/>', 1)
    pliki["Metadata/model_settings.config"] = ms.encode()

    rels = pliki["_rels/.rels"].decode()
    if "plate_1.png" not in rels:
        rels = rels.replace("</Relationships>", " " + REL + "</Relationships>")
    pliki["_rels/.rels"] = rels.encode()

    si = pliki["Metadata/slice_info.config"].decode()
    si = si.replace('<metadata key="printer_model_id" value=""/>', '<metadata key="printer_model_id" value="N2S"/>')
    si = re.sub(r'(<filament id="1"[^>]*?color=")#[0-9A-Fa-f]{6}', r"\g<1>" + kolor, si)
    pliki["Metadata/slice_info.config"] = si.encode()

    ps = json.loads(pliki["Metadata/project_settings.config"])
    ps["filament_colour"] = [kolor]
    ps["printable_area"] = ["0x0", "256x0", "256x256", "0x256"]   # tnij.sh układa z marginesem 2 mm
    pliki["Metadata/project_settings.config"] = json.dumps(ps, indent=4, ensure_ascii=False).encode()

    pj = json.loads(pliki["Metadata/plate_1.json"])
    pj["filament_colors"] = [kolor]
    pliki["Metadata/plate_1.json"] = json.dumps(pj).encode()

    tmp = plik + ".tmp"
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", pliki.pop("[Content_Types].xml"))
        for k, v in pliki.items():
            z.writestr(k, v)
    os.replace(tmp, plik)
    print(f"{nazwa}: miniatura, kolor {kolor}, {os.path.getsize(plik) / 1e6:.1f} MB")
