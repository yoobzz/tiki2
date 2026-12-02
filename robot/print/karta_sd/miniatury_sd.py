# Miniatury do gotowych plików .gcode.3mf (ekran drukarki A1 pokazuje je przy wyborze pliku).
#   python miniatury_sd.py  (pakiet bpy)  -> png/<plik>.png i png/<plik>_small.png
# Części stoją tam, gdzie ułożył je slicer: siatki i macierze czyta z samego .gcode.3mf.
import glob
import math
import os
import xml.etree.ElementTree as ET
import zipfile

import bpy
from mathutils import Matrix, Vector

TU = os.path.dirname(os.path.abspath(__file__))
WYJ = os.path.join(TU, "png")
os.makedirs(WYJ, exist_ok=True)
NS = {"m": "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"}
P = "{http://schemas.microsoft.com/3dmanufacturing/production/2015/06}path"
S, STOL = 0.001, 256.0
JASNY, CZERWONY = "#E4E4E2", "#C0281E"


def macierz(t):
    v = [float(a) for a in t.split()] if t else [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]
    return Matrix(((v[0], v[3], v[6], v[9]), (v[1], v[4], v[7], v[10]), (v[2], v[5], v[8], v[11]), (0, 0, 0, 1)))


def material(nazwa, kolor_hex, rough=0.45):
    h = kolor_hex.lstrip("#")
    rgb = [((int(h[i:i + 2], 16) / 255.0) ** 2.2) for i in (0, 2, 4)]
    m = bpy.data.materials.new(nazwa)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*rgb, 1)
    p.inputs["Roughness"].default_value = rough
    return m


for plik in sorted(glob.glob(os.path.join(TU, "*.gcode.3mf"))):
    nazwa = os.path.basename(plik)[:-len(".gcode.3mf")]
    z = zipfile.ZipFile(plik)
    glowny = ET.fromstring(z.read("3D/3dmodel.model"))
    obiekty = {o.get("id"): o for o in glowny.find("m:resources", NS)}
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 24
    sc.cycles.use_denoising = True
    sc.render.resolution_x = sc.render.resolution_y = 512
    sc.render.film_transparent = True
    sc.view_settings.view_transform = "Standard"
    mat = material("plastik", CZERWONY if "czerwon" in nazwa else JASNY)
    for item in glowny.find("m:build", NS):
        M_item = macierz(item.get("transform"))
        for kom in obiekty[item.get("objectid")].find("m:components", NS):
            czesc = ET.fromstring(z.read(kom.get(P).lstrip("/")))
            siatka = czesc.find(".//m:mesh", NS)
            v = [(float(a.get("x")), float(a.get("y")), float(a.get("z"))) for a in siatka.find("m:vertices", NS)]
            t = [(int(a.get("v1")), int(a.get("v2")), int(a.get("v3"))) for a in siatka.find("m:triangles", NS)]
            me = bpy.data.meshes.new("czesc")
            me.from_pydata(v, [], t)
            ob = bpy.data.objects.new("czesc", me)
            sc.collection.objects.link(ob)
            ob.matrix_world = Matrix.Scale(S, 4) @ M_item @ macierz(kom.get("transform"))
            ob.data.materials.append(mat)
    bpy.ops.mesh.primitive_plane_add(size=STOL * S, location=(STOL / 2 * S, STOL / 2 * S, -0.0002))
    bpy.context.active_object.data.materials.append(material("płyta", "#2B2B2E", 0.8))
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.9
    sl = bpy.data.objects.new("słońce", bpy.data.lights.new("s", "SUN")); sc.collection.objects.link(sl)
    sl.data.energy = 2.5; sl.rotation_euler = (math.radians(35), 0, math.radians(30))
    cam = bpy.data.objects.new("kamera", bpy.data.cameras.new("kamera")); sc.collection.objects.link(cam); sc.camera = cam
    srodek = Vector((STOL / 2 * S, STOL / 2 * S, 0.0))
    cam.location = srodek + Vector((0.0, -0.36, 0.40))
    cam.data.lens = 42
    cam.rotation_euler = (srodek - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(WYJ, nazwa + ".png")
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(sc.render.filepath)
    img.scale(128, 128)
    img.filepath_raw = os.path.join(WYJ, nazwa + "_small.png")
    img.file_format = "PNG"
    img.save()
    print("miniatura:", nazwa)
