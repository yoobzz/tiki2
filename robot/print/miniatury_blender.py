# Miniatury płyt do projektów .3mf (MakerWorld pokazuje je przy profilu wydruku).
#   python miniatury_blender.py      (pakiet bpy albo: blender -b -P miniatury_blender.py)
# Układ części bierze z zrob_3mf.py (ta sama funkcja układania), potem uruchom zrob_3mf.py jeszcze raz.
import math
import os
import sys

import bpy
from mathutils import Vector

TU = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TU)
import zrob_3mf as Z  # noqa: E402

S = 0.001
WYJ = os.path.join(TU, "miniatury")
os.makedirs(WYJ, exist_ok=True)


def material(nazwa, kolor_hex, rough=0.45):
    h = kolor_hex.lstrip("#")
    rgb = [((int(h[i:i + 2], 16) / 255.0) ** 2.2) for i in (0, 2, 4)]
    m = bpy.data.materials.new(nazwa)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*rgb, 1)
    p.inputs["Roughness"].default_value = rough
    return m


for nazwa, tytul, kolor, czesci in Z.PLYTY:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 24
    sc.cycles.use_denoising = True
    sc.render.resolution_x = sc.render.resolution_y = 512
    sc.render.film_transparent = True
    sc.view_settings.view_transform = "Standard"
    rozm, obj = [], []
    for c in czesci:
        bpy.ops.wm.stl_import(filepath=os.path.join(Z.STL, c + ".stl"))
        ob = bpy.context.selected_objects[0]
        ob.scale = (S, S, S)
        bb = [Vector(v) for v in ob.bound_box]
        mn = Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
        mx = Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
        rozm.append((mx.x - mn.x, mx.y - mn.y))
        obj.append((ob, mn, mx))
        ob.data.materials.append(material("plastik", kolor))
    poz = Z.uloz(rozm)
    for (ob, mn, mx), (px, py) in zip(obj, poz):
        ob.location = ((px - (mn.x + mx.x) / 2) * S, (py - (mn.y + mx.y) / 2) * S, -mn.z * S)
    # płyta PEI
    bpy.ops.mesh.primitive_plane_add(size=Z.STOL * S, location=(Z.STOL / 2 * S, Z.STOL / 2 * S, -0.0002))
    bpy.context.active_object.data.materials.append(material("płyta", "#2B2B2E", 0.8))
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.9
    sl = bpy.data.objects.new("słońce", bpy.data.lights.new("s", "SUN")); sc.collection.objects.link(sl)
    sl.data.energy = 2.5; sl.rotation_euler = (math.radians(35), 0, math.radians(30))
    cam = bpy.data.objects.new("kamera", bpy.data.cameras.new("kamera")); sc.collection.objects.link(cam); sc.camera = cam
    srodek = Vector((Z.STOL / 2 * S, Z.STOL / 2 * S, 0.0))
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
