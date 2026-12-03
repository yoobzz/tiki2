# Rendery kolejnych kroków składania (instrukcja). Nowe części w danym kroku są odsunięte
# w kierunku montażu, a pomarańczowa strzałka pokazuje, dokąd idą.
#   python kroki_blender.py -- <krok 1-9> <wyjscie.png> [probki] [szer] [wys]
# Wymiary z robot.py, części z zlozenie/*.stl i ../../enclosure/stl (Tiki 2). Wszystkie wydruki białe.
import bpy, math, os, sys
from mathutils import Matrix, Vector

TU = os.path.dirname(os.path.abspath(__file__))
W = {}
for linia in open(os.path.join(TU, "robot.py"), encoding="utf-8"):
    if linia[:1] in (" ", "\t"):
        continue
    t = linia.split("#")[0].strip()
    if not t or t.startswith(("def ", "import ", "from ", "class ", "@")) or "=" not in t:
        continue
    try:
        exec(t, {"math": math}, W)
    except Exception:
        pass
for k_, v_ in list(W.items()):
    globals()[k_] = v_

arg = sys.argv[sys.argv.index("--") + 1:]
KROK, WYJ = int(arg[0]), arg[1]
PROBKI = int(arg[2]) if len(arg) > 2 else 32
RX = int(arg[3]) if len(arg) > 3 else 900
RY = int(arg[4]) if len(arg) > 4 else 900
S = 0.001
R = math.radians
STL = os.path.join(TU, "zlozenie")
T2 = os.path.join(TU, "..", "..", "enclosure", "stl")

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = PROBKI
sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = RX, RY
sc.view_settings.view_transform = "AgX"


def mat(nazwa, kolor, rough=0.45, metal=0.0, emis=None, img=None):
    m = bpy.data.materials.new(nazwa)
    m.use_nodes = True
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*kolor, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    if emis is not None:
        p.inputs["Emission Color"].default_value = (*emis[0], 1)
        p.inputs["Emission Strength"].default_value = emis[1]
    if img:
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(img)
        nt.links.new(t.outputs["Color"], p.inputs["Emission Color"])
        nt.links.new(t.outputs["Color"], p.inputs["Base Color"])
        p.inputs["Emission Strength"].default_value = 2.0
        p.inputs["Roughness"].default_value = 0.08
    return m


M = {
    "petg": mat("PETG jasny", (0.72, 0.72, 0.71)),
    "biel": mat("PETG biały", (0.86, 0.86, 0.84), 0.4),
    "czerwony": mat("PETG czerwony", (0.55, 0.035, 0.035)),
    "serwo": mat("serwo", (0.02, 0.02, 0.022), 0.5),
    "tt": mat("TT żółty", (0.85, 0.6, 0.03), 0.45),
    "guma": mat("guma", (0.025, 0.025, 0.025), 0.85),
    "felga": mat("felga", (0.85, 0.62, 0.04), 0.45),
    "ogniwo": mat("ogniwo", (0.08, 0.25, 0.75), 0.35),
    "pcb_r": mat("L298N", (0.55, 0.03, 0.04), 0.35),
    "pcb_n": mat("PCB niebieska", (0.03, 0.10, 0.45), 0.35),
    "czarny": mat("czarny", (0.015, 0.015, 0.017), 0.4),
    "zacisk": mat("zacisk", (0.05, 0.25, 0.85), 0.4),
    "stal": mat("stal", (0.7, 0.7, 0.72), 0.3, 1.0),
    "kabel_r": mat("kabel czerwony", (0.65, 0.02, 0.02), 0.35),
    "kabel_c": mat("kabel czarny", (0.02, 0.02, 0.02), 0.35),
    "led": mat("LED", (0.5, 0.9, 1.0), 0.3, emis=((0.4, 0.85, 1.0), 6.0)),
    "strzalka": mat("strzałka", (1.0, 0.35, 0.02), 0.4, emis=((1.0, 0.35, 0.02), 1.5)),
}
M["petg"] = M["biel"]
M["czerwony"] = M["biel"]

ROBOT = bpy.data.objects.new("robot", None)
sc.collection.objects.link(ROBOT)


ODS = {}          # krok -> odsunięcie (mm, układ robota) dla części z tego kroku
STRZALKI = []


def widoczne(krok):
    return krok <= KROK


def przesun(ob, krok, ods=None):
    if krok == KROK:
        o = ods if ods is not None else ODS.get(krok, (0, 0, 0))
        ob.matrix_basis = Matrix.Translation(Vector(o) * S) @ ob.matrix_basis


def stl(sciezka, material, macierz=Matrix.Identity(4), rodzic=ROBOT, krok=0, ods=None):
    if not widoczne(krok):
        return None
    bpy.ops.wm.stl_import(filepath=sciezka)
    ob = bpy.context.selected_objects[0]
    ob.data.materials.clear()
    ob.data.materials.append(M[material] if isinstance(material, str) else material)
    ob.matrix_world = Matrix.Scale(S, 4) if macierz is None else macierz @ Matrix.Scale(S, 4)
    for pl in ob.data.polygons:
        pl.use_smooth = False
    przesun(ob, krok, ods)
    ob.parent = rodzic
    return ob


def pudlo(x0, x1, y0, y1, z0, z1, material, rodzic=ROBOT, macierz=None, krok=0, ods=None):
    if not widoczne(krok):
        return None
    bpy.ops.mesh.primitive_cube_add(size=1)
    ob = bpy.context.active_object
    ob.scale = ((x1 - x0) * S, (y1 - y0) * S, (z1 - z0) * S)
    ob.location = ((x0 + x1) / 2 * S, (y0 + y1) / 2 * S, (z0 + z1) / 2 * S)
    if macierz is not None:
        ob.matrix_world = macierz @ Matrix.LocRotScale(ob.location, None, ob.scale)
    ob.data.materials.append(M[material])
    przesun(ob, krok, ods)
    ob.parent = rodzic
    return ob


def walec(r, h, srodek, os_, material, rodzic=ROBOT, macierz=None, n=48, krok=0, ods=None):
    if not widoczne(krok):
        return None
    rot = {"X": (0, R(90), 0), "Y": (R(90), 0, 0), "Z": (0, 0, 0)}[os_]
    bpy.ops.mesh.primitive_cylinder_add(vertices=n, radius=r * S, depth=h * S, location=tuple(c * S for c in srodek), rotation=rot)
    ob = bpy.context.active_object
    if macierz is not None:
        ob.matrix_world = macierz @ Matrix.LocRotScale(ob.location, ob.rotation_euler, ob.scale)
    ob.data.materials.append(M[material])
    bpy.ops.object.shade_smooth()
    przesun(ob, krok, ods)
    ob.parent = rodzic
    return ob


def plaszczyzna(szer, wys, srodek, img, krok=0, ods=None):
    if not widoczne(krok):
        return None
    bpy.ops.mesh.primitive_plane_add(size=1, location=tuple(c * S for c in srodek), rotation=(R(90), 0, 0))
    ob = bpy.context.active_object
    ob.scale = (szer * S, wys * S, 1)
    ob.data.materials.append(mat("ekran", (0, 0, 0), img=img))
    przesun(ob, krok, ods)
    ob.parent = ROBOT
    return ob


def strzalka(od, do, krok):
    """Pomarańczowa strzałka (mm, układ robota) rysowana tylko w swoim kroku."""
    if krok == KROK:
        STRZALKI.append((Vector(od), Vector(do)))


# ---------------------------------------------------------------- noga: macierz układu lokalnego nogi -> korpus
KAT_NOGI = -8.0


def macierz_nogi(sx, kat=KAT_NOGI):
    a = R(kat)
    c, s = math.cos(a), math.sin(a)
    ez = Vector((sx, 0, 0))
    ey = Vector((0, -s, c))
    ex = ey.cross(ez)
    biodro = Vector((sx * (KW / 2 + ORCZYK), HIP_Y, HIP_Z)) * S
    m = Matrix.Identity(4)
    for i in range(3):
        m[i][0], m[i][1], m[i][2] = ex[i], ey[i], ez[i]
    m.translation = biodro
    return m


# ---------------------------------------------------------------- kroki
# 1 ogniwa, 2 Uno + Sensor Shield, 3 L298N, 4 GY-521 + przetwornica, 5 serwa,
# 6 nogi, 7 silniki TT + koła, 8 pokrywa + LED + szyja, 9 głowa (Tiki 2)
ODS.update({1: (0, 0, 90), 2: (0, 0, 80), 3: (0, 45, 0), 4: (0, 0, 80), 8: (0, 0, 45), 9: (95, 0, 0)})

stl(os.path.join(STL, "zlozenie_01_korpus.stl"), "petg")
stl(os.path.join(STL, "zlozenie_02_pokrywa.stl"), "petg", krok=8)
stl(os.path.join(STL, "zlozenie_03_szyja.stl"), "czerwony", krok=8)
led = pudlo(-40, 40, -KD / 2 + 3.4, -KD / 2 + 3.9, KH + 5.2, KH + 5.8, "led", krok=8)
if led:
    led.rotation_euler = (R(-45), 0, 0)
strzalka((KW / 2 - 8, -KD / 2 + 14, KH + LH + 85), (KW / 2 - 8, -KD / 2 + 14, KH + LH + 22), 8)

for sx in (-1, 1):
    xw = sx * KW / 2
    o5 = (sx * 40, 0, 0)
    pudlo(min(xw, xw - sx * SV_POD_USZY), max(xw, xw - sx * SV_POD_USZY), -SV_W / 2, SV_W / 2, SV_ZC - SV_L / 2, SV_ZC + SV_L / 2, "serwo", krok=5, ods=o5)
    pudlo(min(xw, xw + sx * 2.5), max(xw, xw + sx * 2.5), -SV_W / 2, SV_W / 2, SV_ZC - 27, SV_ZC + 27, "serwo", krok=5, ods=o5)
    pudlo(min(xw, xw + sx * 7.5), max(xw, xw + sx * 7.5), -SV_W / 2, SV_W / 2, SV_ZC - SV_L / 2, SV_ZC + SV_L / 2, "serwo", krok=5, ods=o5)
    strzalka((sx * (KW / 2 + 85), -SV_W / 2 - 12, SV_ZC), (sx * (KW / 2 + 12), -SV_W / 2 - 12, SV_ZC), 5)
    o6 = (sx * 40, 0, 0)
    walec(12.0, 2.0, (sx * (KW / 2 + ORCZYK - 1.0), HIP_Y, HIP_Z), "X", "biel", krok=6, ods=o6)
    mn = macierz_nogi(sx)
    stl(os.path.join(STL, "zlozenie_04_noga_x2.stl"), "petg", mn, krok=6, ods=o6)
    strzalka((sx * (KW / 2 + ORCZYK + 80), -28, HIP_Z + 10), (sx * (KW / 2 + ORCZYK + 22), -28, HIP_Z + 10), 6)
    L, T = NOGA_L, NOGA_T
    o7 = (sx * 45, 0, 0)
    pudlo(-TT_W / 2, TT_W / 2, -L - TT_PRZOD, -L + 36.5, T, T + TT_T, "tt", macierz=mn, krok=7, ods=o7)
    walec(9.8, 22.0, (0, -L + 47.0, T + TT_T / 2), "Y", "stal", macierz=mn, krok=7, ods=o7)
    xk = T + TT_T + 1.0 + 13.0
    for r_, h_, m_, n_ in ((32.5, 26.0, "guma", 64), (22.0, 26.6, "felga", 48), (6.0, 28.0, "felga", 24)):
        walec(r_, h_, (0, -L, xk), "Z", m_, macierz=mn, n=n_, krok=7, ods=o7)
    kolo = mn @ Vector((0, -L * S, xk * S)) / S
    strzalka((kolo.x + sx * 110, kolo.y - 45, kolo.z + 10), (kolo.x + sx * 40, kolo.y - 45, kolo.z + 10), 7)

# ogniwa 18650 i styki
for y in OG_Y:
    walec(9.2, 65.0, (0, y, OG_ZC), "X", "ogniwo", krok=1)
    for sx in (-1, 1):
        walec(2.6, 2.0, (sx * (JEZ_X - 1.0), y, OG_ZC), "X", "stal", krok=1)
strzalka((0, -20, OG_ZC + 165), (0, -20, OG_ZC + 105), 1)
# L298N na zewnątrz pleców
yl = KD / 2 + 4.0
pudlo(-21.5, 21.5, yl, yl + 1.6, L298_ZC - 21.5, L298_ZC + 21.5, "pcb_r", krok=3)
pudlo(-11.5, 11.5, yl + 1.6, yl + 26.0, L298_ZC + 6.0, L298_ZC + 21.5, "czarny", krok=3)
for sx in (-1, 1):
    pudlo(sx * 21.5 - (10 if sx > 0 else 0), sx * 21.5 + (0 if sx > 0 else 10), yl + 1.6, yl + 11.0, L298_ZC - 8.0, L298_ZC + 2.0, "zacisk", krok=3)
strzalka((34, yl + 95, L298_ZC), (34, yl + 12, L298_ZC), 3)
# Arduino Uno + Sensor Shield pionowo na tylnej ściance
yu = WY - UNO_ODST
z0u = UNO_GORA - UNO_L
pudlo(-UNO_W / 2, UNO_W / 2, yu - 1.6, yu, z0u, UNO_GORA, "pcb_n", krok=2)
pudlo(-6.0, 6.0, yu - 12.6, yu - 1.6, UNO_GORA - 16.0, UNO_GORA + 6.0, "stal", krok=2)
pudlo(-UNO_W / 2, UNO_W / 2, yu - 13.0, yu - 11.4, z0u, UNO_GORA - 2.0, "pcb_n", krok=2)
for i in range(14):
    pudlo(UNO_W / 2 - 8.5, UNO_W / 2 - 0.5, yu - 19.0, yu - 13.0, z0u + 6.0 + i * 2.54, z0u + 7.6 + i * 2.54, "czarny", krok=2)
for i in range(6):
    pudlo(-UNO_W / 2 + 8.0, -UNO_W / 2 + 16.0, yu - 19.0, yu - 13.0, z0u + 6.0 + i * 2.54, z0u + 7.6 + i * 2.54, "czarny", krok=2)
strzalka((UNO_W / 2 + 8, yu - 10, UNO_GORA + 150), (UNO_W / 2 + 8, yu - 10, UNO_GORA + 85), 2)
# GY-521 i przetwornica na przedniej ściance
pudlo(-10.5, 10.5, -WY + 5.0, -WY + 6.6, MPU_Z0, MPU_Z0 + 16.0, "pcb_n", krok=4)
pudlo(-21.5, 21.5, -WY + 0.5, -WY + 2.1, 44.0, 65.0, "pcb_n", krok=4)
pudlo(-8.0, 8.0, -WY + 2.1, -WY + 14.0, 48.0, 61.0, "czarny", krok=4)
strzalka((30, -WY + 8, 65 + 150), (30, -WY + 8, 65 + 85), 4)

# ---------------------------------------------------------------- głowa: Tiki 2 wsuwa się na ogon szyi od strony +X
Z_SZYI = KH + LH + SZ_H


def macierz_tiki2_przod():
    return Matrix(((1, 0, 0, -32.54), (0, 0, 1, 0), (0, -1, 0, 129.0), (0, 0, 0, 1)))


def macierz_tiki2_plecy():
    return Matrix(((1, 0, 0, -31.45), (0, 0, -1, 27.0), (0, 1, 0, 34.0), (0, 0, 0, 1)))


def do_robota(m_glowy, dy, dz):
    t = Matrix.Translation(Vector((0, dy, dz)) * S)
    return t @ Matrix.Scale(S, 4) @ m_glowy @ Matrix.Scale(1 / S, 4)


dy, dz = -T2_D / 2, Z_SZYI - T2_ZPOD
stl(os.path.join(T2, "01_glowa_przod.stl"), "biel", do_robota(macierz_tiki2_przod(), dy, dz), krok=9)
stl(os.path.join(T2, "02_glowa_plecy.stl"), "biel", do_robota(macierz_tiki2_plecy(), dy, dz), krok=9)
stl(os.path.join(STL, "zlozenie_05_opaska_tiki2.stl"), "czerwony", Matrix.Translation(Vector((0, dy + 6.0, dz)) * S), krok=9)
plaszczyzna(36.7, 49.0, (0, dy + 1.3, 88.0 + dz), os.path.join(TU, "twarz_pion.png"), krok=9)
strzalka((165, dy - 16, Z_SZYI - 8), (48, dy - 16, Z_SZYI - 8), 9)

# ---------------------------------------------------------------- postawa
bpy.context.view_layer.update()
if KROK >= 6:      # z nogami: koła na podłodze
    os_kola = (macierz_nogi(1) @ Vector((0, -NOGA_L * S, 0)))
    ROBOT.location = (0, -os_kola.y, 0.0325 - os_kola.z)
else:              # sam korpus stoi na podłodze
    ROBOT.location = (0, 0, 0.0)
bpy.context.view_layer.update()
ZB = Vector(ROBOT.location)


def rysuj_strzalke(od, do):
    a, b = ZB + od * S, ZB + do * S
    d = b - a
    dl = d.length
    kier = d.normalized()
    rot = kier.to_track_quat("Z", "Y").to_euler()
    grot = 0.016
    trzon = dl - grot
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.0034, depth=trzon, location=a + kier * (trzon / 2), rotation=rot)
    bpy.context.active_object.data.materials.append(M["strzalka"])
    bpy.ops.mesh.primitive_cone_add(vertices=32, radius1=0.0095, radius2=0.0, depth=grot, location=b - kier * (grot / 2), rotation=rot)
    bpy.context.active_object.data.materials.append(M["strzalka"])


for od, do in STRZALKI:
    rysuj_strzalke(od, do)

# ---------------------------------------------------------------- scena
w = bpy.data.worlds.new("świat"); sc.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (0.6, 0.61, 0.63, 1)
w.node_tree.nodes["Background"].inputs[1].default_value = 0.25
bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
bpy.context.active_object.data.materials.append(mat("podłoga", (0.5, 0.5, 0.5), 0.7))


def lampa(loc, moc, rozm):
    ld = bpy.data.lights.new("l", "AREA"); ld.energy = moc; ld.size = rozm
    ob = bpy.data.objects.new("l", ld); sc.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = (Vector((0, 0, 0.12)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


lampa((-0.6, -0.7, 0.9), 45, 0.9)
lampa((0.8, -0.4, 0.4), 16, 1.2)
lampa((0.3, 0.8, 0.6), 30, 0.6)
lampa((-0.2, 0.2, 1.0), 25, 0.8)
KAMERY = {   # (położenie, cel, ogniskowa mm); metry względem spodu korpusu
    1: ((0.20, -0.30, 0.40), (0, -0.01, 0.07), 85),
    2: ((0.16, -0.36, 0.40), (0, 0.02, 0.10), 80),
    3: ((0.38, 0.56, 0.24), (0, 0.07, 0.05), 80),
    4: ((-0.16, 0.36, 0.40), (0, -0.02, 0.09), 80),
    5: ((-0.45, -0.52, 0.26), (0, 0, 0.045), 85),
    6: ((-0.50, -0.60, 0.24), (0, 0, 0.0), 75),
    7: ((-0.52, -0.64, 0.25), (0, 0, -0.005), 65),
    8: ((-0.48, -0.64, 0.34), (0, 0, 0.06), 70),
    9: ((-0.36, -0.82, 0.36), (0.045, 0, 0.11), 62),
}
cam = bpy.data.objects.new("kamera", bpy.data.cameras.new("kamera")); sc.collection.objects.link(cam); sc.camera = cam
poz, cel, cam.data.lens = KAMERY[KROK]
cam.location = ZB + Vector(poz)
cam.rotation_euler = (ZB + Vector(cel) - cam.location).to_track_quat("-Z", "Y").to_euler()
sc.view_settings.exposure = -0.3
sc.render.filepath = WYJ
bpy.ops.render.render(write_still=True)
print("ZAPISANO", WYJ)
