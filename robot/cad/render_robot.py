# Rendery złożenia z plików STL (Blender 4.2+ / pakiet bpy, Cycles CPU).
#   python render_robot.py -- <ujecie> <wyjscie.png> [probki] [szer] [wys]
# ujęcia: tiki2 (z gotowym Tiki 2), nowa (nowa głowa), srodek (bez pokrywy, widać elektronikę), tyl (L298N na plecach)
# Wymiary bierze z robot.py (ten sam katalog), części z zlozenie/*.stl i ../../enclosure/stl (Tiki 2).
import bpy, math, os, sys
from mathutils import Matrix, Vector

TU = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TU)
# robot.py importuje cadquery; tutaj potrzebne są tylko stałe z poziomu modułu, więc czytamy je bez wykonywania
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
UJ, WYJ = arg[0], arg[1]
PROBKI = int(arg[2]) if len(arg) > 2 else 64
RX = int(arg[3]) if len(arg) > 3 else 1200
RY = int(arg[4]) if len(arg) > 4 else 1200
S = 0.001
R = math.radians
STL = os.path.join(TU, "zlozenie")       # części w układzie robota (robot.py zapisuje je obok STL do druku)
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
}

ROBOT = bpy.data.objects.new("robot", None)
sc.collection.objects.link(ROBOT)


def stl(sciezka, material, macierz=Matrix.Identity(4), rodzic=ROBOT):
    bpy.ops.wm.stl_import(filepath=sciezka)
    ob = bpy.context.selected_objects[0]
    ob.data.materials.clear()
    ob.data.materials.append(M[material] if isinstance(material, str) else material)
    ob.matrix_world = Matrix.Scale(S, 4) if macierz is None else macierz @ Matrix.Scale(S, 4)
    for pl in ob.data.polygons:
        pl.use_smooth = False
    ob.parent = rodzic
    return ob


def pudlo(x0, x1, y0, y1, z0, z1, material, rodzic=ROBOT, macierz=None):
    bpy.ops.mesh.primitive_cube_add(size=1)
    ob = bpy.context.active_object
    ob.scale = ((x1 - x0) * S, (y1 - y0) * S, (z1 - z0) * S)
    ob.location = ((x0 + x1) / 2 * S, (y0 + y1) / 2 * S, (z0 + z1) / 2 * S)
    if macierz is not None:
        ob.matrix_world = macierz @ Matrix.LocRotScale(ob.location, None, ob.scale)
    ob.data.materials.append(M[material])
    ob.parent = rodzic
    return ob


def walec(r, h, srodek, os_, material, rodzic=ROBOT, macierz=None, n=48):
    rot = {"X": (0, R(90), 0), "Y": (R(90), 0, 0), "Z": (0, 0, 0)}[os_]
    bpy.ops.mesh.primitive_cylinder_add(vertices=n, radius=r * S, depth=h * S, location=tuple(c * S for c in srodek), rotation=rot)
    ob = bpy.context.active_object
    if macierz is not None:
        ob.matrix_world = macierz @ Matrix.LocRotScale(ob.location, ob.rotation_euler, ob.scale)
    ob.data.materials.append(M[material])
    bpy.ops.object.shade_smooth()
    ob.parent = rodzic
    return ob


def plaszczyzna(szer, wys, srodek, img):
    bpy.ops.mesh.primitive_plane_add(size=1, location=tuple(c * S for c in srodek), rotation=(R(90), 0, 0))
    ob = bpy.context.active_object
    ob.scale = (szer * S, wys * S, 1)
    ob.data.materials.append(mat("ekran", (0, 0, 0), img=img))
    ob.parent = ROBOT
    return ob


# ---------------------------------------------------------------- przewody: skręcona para wzdłuż krzywej Catmulla-Roma
def krzywa(pts, n=20):
    P = [Vector(p) for p in pts]
    P = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]
    out = []
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t * t * t))
    out.append(P[-2])
    return out


def skretka(pts, macierz, materialy=("kabel_r", "kabel_c"), r=0.72, skok=6.5, gr=0.62):
    c = krzywa(pts)
    T_ = [(c[min(i + 1, len(c) - 1)] - c[max(i - 1, 0)]).normalized() for i in range(len(c))]
    n = T_[0].orthogonal().normalized()
    N = []
    for t in T_:
        n = (n - t * n.dot(t)).normalized()
        N.append(n)
    dl, s_ = [0.0], 0.0
    for i in range(1, len(c)):
        s_ += (c[i] - c[i - 1]).length
        dl.append(s_)
    for j, m in enumerate(materialy):
        cu = bpy.data.curves.new("kabel", "CURVE")
        cu.dimensions = "3D"
        cu.bevel_depth = gr * S
        cu.bevel_resolution = 3
        sp = cu.splines.new("POLY")
        sp.points.add(len(c) - 1)
        for i, (p, t, nn) in enumerate(zip(c, T_, N)):
            f = 2 * math.pi * dl[i] / skok + j * math.pi
            q = p + (nn * math.cos(f) + t.cross(nn) * math.sin(f)) * r
            w = macierz @ (q * S)
            sp.points[i].co = (w.x, w.y, w.z, 1.0)
        ob = bpy.data.objects.new("kabel", cu)
        sc.collection.objects.link(ob)
        ob.data.materials.append(M[m])
        ob.parent = ROBOT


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


# ---------------------------------------------------------------- składanie
bez_pokrywy = UJ == "srodek"
stl(os.path.join(STL, "zlozenie_01_korpus.stl"), "biel")
if not bez_pokrywy:
    stl(os.path.join(STL, "zlozenie_02_pokrywa.stl"), "biel")
    stl(os.path.join(STL, "zlozenie_03_szyja.stl"), "biel")
    # pasek LED pod przednią fazą pokrywy: odcinki po łuku, w układzie pokrywy (obróconej o POCHYL)
    sy_ = 1 / math.cos(R(POCHYL))
    m_p = Matrix.Translation(Vector((0, 0, KH)) * S) @ Matrix.Rotation(R(POCHYL), 4, "X")
    for i in range(-4, 5):
        xl = i * 7.5
        rp = LUK_R - LH / 2
        yl = (LUK_YC - math.sqrt(rp * rp - xl * xl)) * sy_ + 3.2 * 0.7071
        zl = LH / 2 - 3.2 * 0.7071
        yaw = math.asin(xl / rp)
        m = m_p @ Matrix.Translation(Vector((xl, yl, zl)) * S) @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Rotation(R(-45), 4, "X")
        pudlo(-3.9, 3.9, -0.25, 0.25, -2.5, 2.5, "led", macierz=m)

# serwa, orczyki, nogi, silniki TT, koła
for sx in (-1, 1):
    xw = sx * KW / 2
    pudlo(min(xw, xw - sx * SV_POD_USZY), max(xw, xw - sx * SV_POD_USZY), -SV_W / 2, SV_W / 2, SV_ZC - SV_L / 2, SV_ZC + SV_L / 2, "serwo")
    pudlo(min(xw, xw + sx * 2.5), max(xw, xw + sx * 2.5), -SV_W / 2, SV_W / 2, SV_ZC - 27, SV_ZC + 27, "serwo")
    pudlo(min(xw, xw + sx * 7.5), max(xw, xw + sx * 7.5), -SV_W / 2, SV_W / 2, SV_ZC - SV_L / 2, SV_ZC + SV_L / 2, "serwo")
    walec(12.0, 2.0, (sx * (KW / 2 + ORCZYK - 1.0), HIP_Y, HIP_Z), "X", "biel")
    mn = macierz_nogi(sx)
    stl(os.path.join(STL, "zlozenie_04_noga_lewa.stl" if sx > 0 else "zlozenie_04_noga_prawa.stl"), "biel", mn)
    L, T = NOGA_L, NOGA_T
    st = 1 if sx > 0 else -1
    g = -st                           # przekładnia TT leży poziomo, do przodu robota (w „bucie”)
    # silnik TT na zewnętrznej stronie nogi: przekładnia + silnik (puszka)
    pudlo(min(-g * TT_PRZOD, g * 36.5), max(-g * TT_PRZOD, g * 36.5), -L - TT_W / 2, -L + TT_W / 2, T, T + TT_T, "tt", macierz=mn)
    walec(9.8, 22.0, (g * 47.5, -L, T + TT_T / 2), "X", "stal", macierz=mn)
    # skręcona para przewodów silnika: z czubka buta, przez uszka i spinki po nodze, za biodrem do korpusu
    kx, ky = KOLANO[0] * st, KOLANO[1]
    yw = -L + TT_W / 2 + BUT_LUZ + BUT_SC
    u1 = TT_DL - TT_PRZOD + BUT_LUZ + BUT_SC
    skretka([(g * (u1 - 7), -L + 2, T + 9), (g * (u1 + 2.5), -L + 2, T + 13), (g * (u1 + 1.5), yw + 1.6, 7.0),
             (g * 40, yw + 1.1, 4.3), (g * 16, yw + 1.1, 4.3), (g * 3, yw + 5.0, T + 1.6),
             (kx * 0.55 + g * 2.0, (ky + yw) / 2, T + 1.3), (kx * 0.55, ky * 0.5, T + 3.9),
             (kx * 0.2, -12.0, T + 4.0), (kx * 0.1, 8.0, T + 3.0), (kx * 0.15, 23.0, -3.0), (kx * 0.15, 26.0, -14.0)], mn)
    # koło TT 65 mm
    xk = T + TT_T + 1.0 + 13.0
    walec(32.5, 26.0, (0, -L, xk), "Z", "guma", macierz=mn, n=64)
    walec(22.0, 26.6, (0, -L, xk), "Z", "felga", macierz=mn, n=48)
    walec(6.0, 28.0, (0, -L, xk), "Z", "felga", macierz=mn, n=24)
    stl(os.path.join(STL, "zlozenie_15_kolpak.stl"), "biel", mn @ Matrix.Translation(Vector((0, -L, xk + 13.3)) * S))

# ogniwa 18650
for y in OG_Y:
    walec(9.2, 65.0, (0, y, OG_ZC), "X", "ogniwo")
    for sx in (-1, 1):
        walec(2.6, 2.0, (sx * (JEZ_X - 1.0), y, OG_ZC), "X", "stal")
# L298N na zewnątrz pleców, radiatorem na zewnątrz
yl = KD / 2 + 4.0
pudlo(-21.5, 21.5, yl, yl + 1.6, L298_ZC - 21.5, L298_ZC + 21.5, "pcb_r")
pudlo(-11.5, 11.5, yl + 1.6, yl + 26.0, L298_ZC + 6.0, L298_ZC + 21.5, "czarny")
for sx in (-1, 1):
    pudlo(sx * 21.5 - (10 if sx > 0 else 0), sx * 21.5 + (0 if sx > 0 else 10), yl + 1.6, yl + 11.0, L298_ZC - 8.0, L298_ZC + 2.0, "zacisk")
# Arduino Uno + Sensor Shield v5 pionowo na tylnej ściance (USB-B u góry), elementami do środka
yu = WY - UNO_ODST
z0u = UNO_GORA - UNO_L
pudlo(-UNO_W / 2, UNO_W / 2, yu - 1.6, yu, z0u, UNO_GORA, "pcb_n")
pudlo(-6.0, 6.0, yu - 12.6, yu - 1.6, UNO_GORA - 16.0, UNO_GORA + 6.0, "stal")            # USB-B
pudlo(-UNO_W / 2, UNO_W / 2, yu - 13.0, yu - 11.4, z0u, UNO_GORA - 2.0, "pcb_n")          # Sensor Shield
for i in range(14):
    pudlo(UNO_W / 2 - 8.5, UNO_W / 2 - 0.5, yu - 19.0, yu - 13.0, z0u + 6.0 + i * 2.54, z0u + 7.6 + i * 2.54, "czarny")
for i in range(6):
    pudlo(-UNO_W / 2 + 8.0, -UNO_W / 2 + 16.0, yu - 19.0, yu - 13.0, z0u + 6.0 + i * 2.54, z0u + 7.6 + i * 2.54, "czarny")
# GY-521 i przetwornica na przedniej ściance
pudlo(-10.5, 10.5, -WY + 5.0, -WY + 6.6, MPU_Z0, MPU_Z0 + 16.0, "pcb_n")
pudlo(-21.5, 21.5, -WY + 0.5, -WY + 2.1, 44.0, 65.0, "pcb_n")
pudlo(-8.0, 8.0, -WY + 2.1, -WY + 14.0, 48.0, 61.0, "czarny")

# ---------------------------------------------------------------- głowa
Z_SZYI = Z_GLOWY


def macierz_tiki2_przod():
    # STL (druk przodem na stole) -> głowa: x_h = x_s - 32,54; y_h = z_s; z_h = 129 - y_s
    m = Matrix(((1, 0, 0, -32.54), (0, 0, 1, 0), (0, -1, 0, 129.0), (0, 0, 0, 1)))
    return m


def macierz_tiki2_plecy():
    m = Matrix(((1, 0, 0, -31.45), (0, 0, -1, 27.0), (0, 1, 0, 34.0), (0, 0, 0, 1)))
    return m


def do_robota(m_glowy, dy, dz):
    t = Matrix.Translation(Vector((0, dy, dz)) * S)
    return t @ Matrix.Scale(S, 4) @ m_glowy @ Matrix.Scale(1 / S, 4)


if UJ in ("tiki2", "tiki2_hero"):
    dy, dz = -T2_D / 2 + SZ_Y, Z_SZYI - T2_ZPOD
    stl(os.path.join(T2, "01_glowa_przod.stl"), "biel", do_robota(macierz_tiki2_przod(), dy, dz))
    stl(os.path.join(T2, "02_glowa_plecy.stl"), "biel", do_robota(macierz_tiki2_plecy(), dy, dz))
    # obraz 36,7 × 49 mm, środek ok. 88 mm nad spodem kapsuły
    plaszczyzna(36.7, 49.0, (0, dy + 1.3, 88.0 + dz), os.path.join(TU, "twarz_pion.png"))
elif UJ in ("nowa", "hero", "przod", "bok", "tyl"):
    dy, dz = -13.5 + SZ_Y, Z_SZYI
    stl(os.path.join(STL, "zlozenie_10_glowa_przod.stl"), "biel", Matrix.Translation(Vector((0, dy, dz)) * S))
    stl(os.path.join(STL, "zlozenie_11_glowa_plecy.stl"), "biel", Matrix.Translation(Vector((0, dy, dz)) * S))
    plaszczyzna(AA_W, AA_H, (0, dy + 1.3, G_EZ + dz), os.path.join(TU, "twarz_spokoj.png"))

# ---------------------------------------------------------------- postawa: koła na podłodze
bpy.context.view_layer.update()
os_kola = (macierz_nogi(1) @ Vector((0, -NOGA_L * S, 0)))
ROBOT.location = (0, -os_kola.y, 0.0325 - os_kola.z)

# ---------------------------------------------------------------- scena
w = bpy.data.worlds.new("świat"); sc.world = w; w.use_nodes = True
CIEMNO = len(arg) > 5 and arg[5] == "ciemno"
w.node_tree.nodes["Background"].inputs[0].default_value = (0.02, 0.021, 0.024, 1) if CIEMNO else (0.6, 0.61, 0.63, 1)
w.node_tree.nodes["Background"].inputs[1].default_value = 0.25
bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
bpy.context.active_object.data.materials.append(mat("podłoga", (0.035, 0.036, 0.04), 0.22) if CIEMNO else mat("podłoga", (0.5, 0.5, 0.5), 0.7))


def lampa(loc, moc, rozm):
    ld = bpy.data.lights.new("l", "AREA"); ld.energy = moc; ld.size = rozm
    ob = bpy.data.objects.new("l", ld); sc.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = (Vector((0, 0, 0.12)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


if CIEMNO:
    lampa((-0.7, -0.6, 0.8), 55, 0.7)
    lampa((0.9, -0.2, 0.35), 22, 0.9)
    lampa((0.2, 0.9, 0.5), 70, 0.4)      # kontra od tyłu: obrys
    lampa((-0.5, 0.6, 0.2), 25, 0.4)
else:
    lampa((-0.6, -0.7, 0.9), 45, 0.9)
    lampa((0.8, -0.4, 0.4), 16, 1.2)
    lampa((0.3, 0.8, 0.6), 30, 0.6)
cam = bpy.data.objects.new("kamera", bpy.data.cameras.new("kamera")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.lens = 55
if UJ == "srodek":
    cam.location = (0.38, -0.30, 0.42)
    cel = (0, 0.0, 0.10)
elif UJ in ("hero", "tiki2_hero"):
    cam.location = (-0.44, -0.60, 0.085)
    cel = (0.0, -0.01, 0.13)
    cam.data.lens = 58
elif UJ == "przod":
    cam.location = (0.0, -0.95, 0.16)
    cel = (0.0, 0.0, 0.125)
elif UJ == "bok":
    cam.location = (-0.95, -0.05, 0.15)
    cel = (0.0, -0.01, 0.125)
elif UJ == "tyl":
    cam.location = (0.42, 0.62, 0.30)
    cel = (0, 0.02, 0.13)
else:
    cam.location = (-0.50, -0.70, 0.30)
    cel = (0, 0, 0.13)
cam.rotation_euler = (Vector(cel) - cam.location).to_track_quat("-Z", "Y").to_euler()
sc.view_settings.exposure = -0.4
sc.render.filepath = WYJ
bpy.ops.render.render(write_still=True)
print("ZAPISANO", WYJ)
