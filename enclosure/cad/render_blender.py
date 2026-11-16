# Rendery Tiki 2 do MakerWorld: Blender Cycles, części z Rhino (OBJ w mm, układ złożony).
# blender -b -P scena.py -- <ujecie> <wyjscie.png> [probki]
import bpy, bmesh, sys, os, math
from mathutils import Vector

KAT = os.path.dirname(os.path.abspath(__file__))
CZ = os.path.join(KAT, "czesci")
TWARZ = os.path.join(KAT, "twarz.png")
arg = sys.argv[sys.argv.index("--") + 1:]
UJECIE, WYJ = arg[0], arg[1]
SKALA_SWIATLA = float(os.environ.get("SKALA", "26"))
PROBKI = int(arg[2]) if len(arg) > 2 else 256

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.device = "GPU"
prefs = bpy.context.preferences.addons["cycles"].preferences
prefs.compute_device_type = "METAL"
prefs.get_devices()
for dv in prefs.devices:
    dv.use = True
sc.cycles.samples = PROBKI
sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 2000, 1500
sc.render.film_transparent = False
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "AgX - Medium High Contrast"
sc.unit_settings.scale_length = 0.001

# --- materiały -------------------------------------------------------------
def principled(nazwa, kolor, rough=0.5, metal=0.0, sss=0.0, trans=0.0, ior=1.5, coat=0.0):
    m = bpy.data.materials.new(nazwa)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    p = nt.nodes.new("ShaderNodeBsdfPrincipled"); p.name = "Principled BSDF"
    nt.links.new(p.outputs[0], out.inputs["Surface"])
    p.inputs["Base Color"].default_value = (*kolor, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    p.inputs["IOR"].default_value = ior
    if sss:
        p.inputs["Subsurface Weight"].default_value = sss
        p.inputs["Subsurface Radius"].default_value = (1.2, 1.0, 0.8)
        p.inputs["Subsurface Scale"].default_value = 0.6
    if trans:
        p.inputs["Transmission Weight"].default_value = trans
    if coat:
        p.inputs["Coat Weight"].default_value = coat
    return m

def petg():
    m = principled("PETG biały", (0.86, 0.86, 0.84), rough=0.38, sss=0.35, coat=0.15)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    # delikatne warstwy druku: fala wzdłuż Z obiektu, bardzo płytka
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    mul = nt.nodes.new("ShaderNodeMath"); mul.operation = "MULTIPLY"; mul.inputs[1].default_value = math.tau / 0.2
    sin = nt.nodes.new("ShaderNodeMath"); sin.operation = "SINE"
    bump = nt.nodes.new("ShaderNodeBump"); bump.inputs["Strength"].default_value = 0.05; bump.inputs["Distance"].default_value = 0.02
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    nt.links.new(sep.outputs["Z"], mul.inputs[0])
    nt.links.new(mul.outputs[0], sin.inputs[0])
    nt.links.new(sin.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs[0], p.inputs["Normal"])
    return m

def ekran():
    m = bpy.data.materials.new("obraz")
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(TWARZ)
    em = nt.nodes.new("ShaderNodeEmission"); em.inputs["Strength"].default_value = 2.2
    gl = nt.nodes.new("ShaderNodeBsdfGlossy"); gl.inputs["Roughness"].default_value = 0.04
    gl.inputs["Color"].default_value = (1, 1, 1, 1)
    fr = nt.nodes.new("ShaderNodeFresnel"); fr.inputs["IOR"].default_value = 1.5
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(img.outputs["Color"], em.inputs["Color"])
    nt.links.new(fr.outputs[0], mix.inputs[0])
    nt.links.new(em.outputs[0], mix.inputs[1])
    nt.links.new(gl.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs["Surface"])
    return m

MAT = {
    "petg": petg(),
    "tpu": principled("TPU przezroczysty", (0.95, 0.97, 1.0), rough=0.25, trans=0.9, ior=1.45),
    "szklo": principled("szkło panelu", (0.01, 0.01, 0.012), rough=0.05, coat=1.0),
    "pcb_zielona": principled("PCB zielona", (0.05, 0.22, 0.09), rough=0.35, coat=0.5),
    "pcb_ciemna": principled("PCB ciemna", (0.03, 0.04, 0.08), rough=0.35, coat=0.5),
    "metal": principled("metal", (0.75, 0.75, 0.76), rough=0.25, metal=1.0),
    "czarny": principled("czarny plastik", (0.02, 0.02, 0.02), rough=0.5),
    "zolty": principled("złącze", (0.75, 0.6, 0.05), rough=0.45),
    "led": principled("LED", (0.95, 0.95, 0.92), rough=0.2),
    "pasek": principled("pasek LED", (0.9, 0.9, 0.88), rough=0.4),
    "obraz": ekran(),
}

def material_dla(nazwa):
    n = nazwa
    if n.startswith("światłowód"): return "tpu"
    if n.startswith(("klawisz", "klapka", "kapsuła", "głowa")): return "petg"
    if n.startswith("pole obrazu"): return "obraz"
    if n.startswith("panel"): return "szklo"
    if n.startswith("płytka pieska"): return "pcb_zielona"
    if n.startswith("płytka ekranu"): return "pcb_ciemna"
    if n.startswith(("moduł ESP32", "gniazdo USB", "bateria", "kondensator")): return "metal"
    if n.startswith(("głośnik", "mikroprzełącznik", "mikrofon", "popychacz")): return "czarny"
    if n.startswith("złącze serwa"): return "zolty"
    if n.startswith(("dioda",)): return "led"
    if n.startswith("pasek"): return "pasek"
    return "czarny"

# --- import części -----------------------------------------------------------
CZESCI = []
for wiersz in open(os.path.join(CZ, "lista.tsv"), encoding="utf-8"):
    nr, warstwa, kolor, nazwa = wiersz.rstrip("\n").split("\t")
    bpy.ops.wm.obj_import(filepath=os.path.join(CZ, nr + ".obj"), forward_axis="Y", up_axis="Z")
    ob = bpy.context.selected_objects[0]
    ob.name = nazwa[:60]
    ob["nazwa"] = nazwa
    ob["elektronika"] = warstwa == "elektronika"
    bpy.ops.object.shade_auto_smooth(angle=math.radians(35))
    ob.data.materials.clear()
    ob.data.materials.append(MAT[material_dla(nazwa)])
    CZESCI.append(ob)

def znajdz(*prefiksy):
    return [o for o in CZESCI if o["nazwa"].startswith(prefiksy)]

# UV obrazu: rzut frontowy na prostokąt pola obrazu (odwrócone w poziomie nie, patrzymy od -Y)
for o in znajdz("pole obrazu"):
    me = o.data
    xs = [v.co.x for v in me.vertices]; zs = [v.co.z for v in me.vertices]
    x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    uv = me.uv_layers.new(name="UV")
    for poly in me.polygons:
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((co.x - x0) / (x1 - x0), (co.z - z0) / (z1 - z0))

# --- studio --------------------------------------------------------------------
def tlo(kolor=(0.92, 0.915, 0.95)):
    bpy.ops.mesh.primitive_plane_add(size=1)
    p = bpy.context.object
    me = p.data
    bm = bmesh.new()
    # cyklorama: podłoga + łuk + ściana z tyłu (oś -Y to przód)
    R, L, W, H = 250, 3000, 5000, 2500
    prof = [(-L, 0)]
    for i in range(0, 17):
        a = math.radians(90 * i / 16)
        prof.append((R - R * math.cos(a) + 300 - R, R - R * math.cos(a) if False else 0))
    prof = [(-L, 0), (300 - R, 0)]
    for i in range(1, 17):
        a = math.radians(90 * i / 16)
        prof.append((300 - R + R * math.sin(a), R - R * math.cos(a)))
    prof.append((300, H))
    rzedy = []
    for (y, z) in prof:
        rzedy.append((bm.verts.new((-W / 2, y, z)), bm.verts.new((W / 2, y, z))))
    for a, b in zip(rzedy, rzedy[1:]):
        bm.faces.new((a[0], a[1], b[1], b[0]))
    bm.to_mesh(me); bm.free()
    for poly in me.polygons:
        poly.use_smooth = True
    m = principled("tło", kolor, rough=0.9)
    me.materials.clear(); me.materials.append(m)
    p.name = "tło"
    return p

def swiatlo(nazwa, pos, cel, moc, rozmiar, kolor=(1, 1, 1)):
    d = bpy.data.lights.new(nazwa, "AREA")
    d.energy = moc * SKALA_SWIATLA; d.size = rozmiar; d.color = kolor; d.shape = "DISK"
    o = bpy.data.objects.new(nazwa, d)
    sc.collection.objects.link(o)
    o.location = pos
    kier = Vector(cel) - Vector(pos)
    o.rotation_euler = kier.to_track_quat("-Z", "Y").to_euler()
    return o

def kamera(pos, cel, ogn=85):
    c = bpy.data.cameras.new("kamera"); c.lens = ogn; c.clip_start = 5; c.clip_end = 10000
    c.dof.use_dof = True; c.dof.aperture_fstop = 11
    o = bpy.data.objects.new("kamera", c)
    sc.collection.objects.link(o)
    o.location = pos
    kier = Vector(cel) - Vector(pos)
    o.rotation_euler = kier.to_track_quat("-Z", "Y").to_euler()
    c.dof.focus_distance = kier.length
    sc.camera = o
    return o

def kadruj(kier, ogn=70, zapas=1.12):
    pts = []
    for o in CZESCI:
        if o.hide_render: continue
        pts += [o.matrix_world @ Vector(c) for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    cel = (lo + hi) / 2
    r = (hi - lo).length / 2
    fov = 2 * math.atan(13.5 / ogn)   # matryca 36 mm w poziomie, kadr 4:3 -> 27 mm w pionie
    k = Vector(kier).normalized()
    return kamera(tuple(cel + k * (r / math.tan(fov / 2) * zapas)), tuple(cel), ogn)

def ukryj(obiekty):
    for o in obiekty:
        o.hide_render = True

def przesun(obiekty, wektor):
    for o in obiekty:
        o.location = Vector(o.location) + Vector(wektor)
    bpy.context.view_layer.update()

def obroc_z(obiekty, kat, srodek):
    from mathutils import Matrix
    M = Matrix.Translation(srodek) @ Matrix.Rotation(math.radians(kat), 4, "Z") @ Matrix.Translation(-Vector(srodek))
    bpy.context.view_layer.update()
    for o in obiekty:
        o.matrix_world = M @ o.matrix_world
    bpy.context.view_layer.update()

def swiat(moc=0.35):
    w = bpy.data.worlds.new("świat"); sc.world = w
    w.use_nodes = True
    nt = w.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (1, 1, 1, 1)
    bg.inputs["Strength"].default_value = moc
    nt.links.new(bg.outputs[0], out.inputs["Surface"])

swiat(0.06)
ELEKTRONIKA = [o for o in CZESCI if o["elektronika"]]
WIDOCZNA_ELEKTR = znajdz("pole obrazu", "panel", "dioda lampki", "dioda stanu")
SRODEK = Vector((0, 13.5, 64.5))

def swiatla_studyjne(skala=1.0):
    swiatlo("klucz", (-260, -320, 330), (0, 13, 60), 90000 * skala, 260)
    swiatlo("wypełnienie", (320, -260, 140), (0, 13, 60), 30000 * skala, 320)
    swiatlo("kontra", (120, 380, 300), (0, 13, 80), 60000 * skala, 200)

if UJECIE == "przod":
    ukryj([o for o in ELEKTRONIKA if o not in WIDOCZNA_ELEKTR])
    obroc_z(CZESCI, 35, SRODEK)
    tlo(); swiatla_studyjne()
    kamera((-60, -470, 150), (0, 10, 63), 75)
elif UJECIE == "przod_prosto":
    ukryj([o for o in ELEKTRONIKA if o not in WIDOCZNA_ELEKTR])
    tlo(); swiatla_studyjne()
    kamera((0, -520, 75), (0, 10, 64.5), 85)
elif UJECIE == "tyl":
    ukryj([o for o in ELEKTRONIKA if o not in WIDOCZNA_ELEKTR])
    obroc_z(CZESCI, 180 + 30, SRODEK)
    tlo(); swiatla_studyjne()
    kamera((-50, -470, 160), (0, 10, 63), 75)
elif UJECIE == "bok":
    ukryj([o for o in ELEKTRONIKA if o not in WIDOCZNA_ELEKTR])
    obroc_z(CZESCI, 72, SRODEK)
    tlo(); swiatla_studyjne()
    kamera((-30, -480, 110), (0, 10, 63), 75)
elif UJECIE == "rozlozenie":
    Y = Vector((0, 1, 0)); X = Vector((1, 0, 0)); Z = Vector((0, 0, 1))
    przesun(znajdz("głowa – przód"), -Y * 70)
    przesun(znajdz("klawisz MÓW"), -Y * 70 - X * 28)
    przesun(znajdz("światłowód"), -Y * 82)
    przesun(znajdz("pasek LED"), -Y * 48)
    przesun(znajdz("panel", "pole obrazu"), -Y * 40)
    przesun(znajdz("płytka ekranu"), -Y * 22)
    przesun(znajdz("mikroprzełącznik", "popychacz"), Y * 22 - X * 22)
    przesun(znajdz("głośnik"), Y * 22)
    przesun(znajdz("głowa – plecy"), Y * 50)
    przesun(znajdz("kapsuła"), -Z * 45 - Y * 70)
    przesun(znajdz("klapka"), -Z * 45 - Y * 95)
    przesun(CZESCI, Z * 45)       # kapsuła stoi na podłodze, głowa nad nią
    tlo(); swiatla_studyjne(1.1)
    kadruj((-1, -0.75, 0.5), 70, 1.0)
elif UJECIE == "kapsula":
    ukryj([o for o in CZESCI if not o["nazwa"].startswith(("kapsuła", "klapka"))])
    # klapki 1 i 3 uchylone na zawiasie (oś X przy górze klapki, z tyłu lica)
    for o in znajdz("klapka 1", "klapka 3"):
        from mathutils import Matrix
        piv = Vector((0, 1.8, 5.0))   # oś zawiasu klapki (ZAW_Y, ZAW_Z w tiki2.csx)
        o.matrix_world = Matrix.Translation(piv) @ Matrix.Rotation(math.radians(80), 4, "X") @ Matrix.Translation(-piv) @ o.matrix_world
    obroc_z(CZESCI, -25, Vector((0, 13.5, 18)))
    tlo(); swiatla_studyjne(0.8)
    kamera((-40, -330, 160), (0, 8, 16), 75)
else:
    raise SystemExit("nieznane ujęcie " + UJECIE)

sc.render.filepath = WYJ
bpy.ops.render.render(write_still=True)
print("ZAPISANO", WYJ)
