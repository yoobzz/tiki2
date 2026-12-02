# Tiki na nogach: robot kołowo-nożny z Tiki jako głową. CadQuery 2.x.
#   python robot.py            # STL do ../stl, STEP do robot_czesci.step
# Osie jak w Tiki 2: X w prawo, Y do tyłu, Z w górę. Wymiary w mm.
# SPRAWDŹ = wymiar przyjęty z typowych rysunków, nie zmierzony. Przed drukiem korpusu wydrukuj próbkę serwa (07).
import math
import os

import cadquery as cq
from cadquery import Vector

TU = os.path.dirname(os.path.abspath(__file__))
STL = os.path.join(TU, "..", "stl")

# ---------------------------------------------------------------- wymiary
# korpus (wanna, druk dnem na stole)
KW, KD, KH = 108.0, 78.0, 74.0         # zewnętrzne: szerokość X, głębokość Y, wysokość Z (bez pokrywy)
SC = 2.2                               # ścianka
DNO = SC                               # dno
FAZ_PION = 8.0                         # fazka pionowych krawędzi
FAZ_DOL = 4.0                          # fazka dolnych krawędzi
WX, WY = KW / 2 - SC, KD / 2 - SC      # wnętrze: połowa szerokości i głębokości

# serwo MG996R (SPRAWDŹ): wał wystaje z boku korpusu, długość serwa pionowo
SV_W, SV_L = 19.7, 40.7                # szerokość (Y), długość (Z)
SV_POD_USZY = 26.5                     # od dna serwa do spodu uszu (tyle serwa siedzi w korpusie)
SV_OTW_L, SV_OTW_W = 49.5, 10.0        # rozstaw otworów w uszach: wzdłuż (Z) i w poprzek (Y)
SV_OS = 10.15                          # wał przesunięty od środka serwa wzdłuż długości
SV_LUZ = 0.4
HIP_Z, HIP_Y = 33.0, 0.0               # oś biodra (wał serwa) nad dnem wanny
SV_ZC = HIP_Z + SV_OS                  # środek serwa (serwo idzie od wału w górę)
ORCZYK = 12.5                          # od ścianki do zewnętrznej powierzchni orczyka (SPRAWDŹ, wyrównasz podkładką)

# ogniwa 2 × 18650 bez koszyka: leżą wzdłuż X na dnie, styki to śruby M3 w sprężynujących języczkach
OG_R = 9.2
OG_Y = (-10.1, 10.1)
OG_ZC = DNO + 0.6 + OG_R
JEZ_X = 34.2                           # wewnętrzna powierzchnia języczka (między łbami śrub 64,4 mm na ogniwo 65 mm)
JEZ_T, JEZ_H, JEZ_W = 2.4, 18.0, 14.0

# płytki
NANO_Z0 = 46.0                         # dolna krawędź Arduino Nano (18 × 45), w szynach na przedniej ściance
NANO_ODST = 6.0                        # od ścianki do płytki (elementy Nano do ścianki, piny do środka)
MPU_Z0 = 26.0                          # GY-521 (21 × 16), dwa otwory przy dolnej krawędzi
MPU_OTW = 15.24
L298_ROZ = 37.5                        # L298N 43 × 43: rozstaw otworów (SPRAWDŹ, otwory słupków mają luz)
L298_ZC = 47.5

# pokrywa
LH, LFAZ = 10.0, 8.0                   # wysokość i fazka górnych krawędzi (pasek LED pod przednią fazką)
SLUPKI = [(sx * 45.0, sy * 30.0) for sx in (-1, 1) for sy in (-1, 1)]

# szyja: obrys spodu głowy Tiki 2 i jaskółczy ogon jak w kapsule (tiki2.csx: OGON_*)
T2_W, T2_WT, T2_D, T2_R = 66.0, 62.0, 27.0, 6.0
OGON_DOL, OGON_GORA, OGON_H = 9.0, 14.0, 2.5
SZ_H = 12.0

# noga: płytka z orczykiem u góry i silnikiem TT na dole
NOGA_L = 78.0                          # oś biodra -> oś koła
NOGA_T = 5.0
TT_W, TT_T = 22.3, 18.7                # silnik TT 1:48 (SPRAWDŹ): szerokość, grubość (wzdłuż wału)
TT_PRZOD, TT_DL = 11.5, 70.3           # wał od przedniego końca przekładni, długość z silnikiem
TT_OTW = (7.4, 24.9)                   # otwory M3 od wału w stronę silnika (SPRAWDŹ: w płytce są szczeliny ±4 mm)

# Tiki 2 (głowa): wymiary z tiki2.csx
T2_H, T2_ZPOD, T2_RGORA = 129.0, 34.0, 18.0

# nowa głowa: ekran 2,4" poziomo
GW, GD, GH = 93.0, 28.0, 72.0
G_SC, G_PODLOGA, G_FAZ = 2.0, 4.0, 4.0
G_PODZIAL = 20.0                       # przód y 0..20, plecy 20..28
PANEL_W, PANEL_H, PANEL_T = 60.26, 43.1, 3.5     # panel leży poziomo (dłuższy bok wzdłuż X)
AA_W, AA_H, AA_BOK = 48.96, 36.72, 3.3            # pole obrazu; 3,3 od prawej krawędzi szkła (w Tiki 2: od górnej)
SKORA, OKNO_ZAPAS = 1.4, 0.4
G_EZ = 31.0                            # środek obrazu nad spodem głowy
PL_W, PL_H = 65.0, 49.0                # płytka C3 poziomo
Y_PCB, PCB = 16.2, 1.6                 # płytka głosowa (piesek), elementami do przodu
P_ZC = 34.0                            # środek płytki pieska w Z (obrócona: długość 86 wzdłuż X)
GLOS_R, GLOS_T = 18.05, 4.6

LUZ = 0.25


# ---------------------------------------------------------------- narzędzia
def pudlo(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def walec(r, h, p, kier="Z"):
    d = {"X": (1, 0, 0), "Y": (0, 1, 0), "Z": (0, 0, 1)}[kier]
    return cq.Workplane("XY").add(cq.Solid.makeCylinder(r, h, Vector(*p), Vector(*d)))


def kula(r, p):
    return cq.Workplane("XY").add(cq.Solid.makeSphere(r, Vector(*p), angleDegrees1=-90, angleDegrees2=90))


def wielokat_yz(pts, x0, x1):
    """Wielokąt w płaszczyźnie YZ (punkty (y, z)) wyciągnięty wzdłuż X od x0 do x1."""
    return cq.Workplane("YZ", origin=(x0, 0, 0)).polyline(pts).close().extrude(x1 - x0)


def wielokat_xz(pts, y0, y1):
    """Wielokąt w XZ (punkty (x, z)) wyciągnięty wzdłuż Y od y0 do y1."""
    return cq.Workplane("XZ", origin=(0, y1, 0)).polyline(pts).close().extrude(y1 - y0)


def wielokat_xy(pts, z0, z1):
    return cq.Workplane("XY", origin=(0, 0, z0)).polyline(pts).close().extrude(z1 - z0)


def ogon(poszerz, z0, x0, x1, yc):
    d, g = OGON_DOL / 2 + poszerz, OGON_GORA / 2 + poszerz
    return wielokat_yz([(yc - d, z0), (yc + d, z0), (yc + g, z0 + OGON_H + poszerz), (yc - g, z0 + OGON_H + poszerz)], x0, x1)


def otwor_z_szczelina(os, a0, a1, u, z, r, dl):
    """Szczelina: otwór o promieniu r w osi os ('X' lub 'Y'), wydłużony w Z o ±dl. u = druga współrzędna pozioma."""
    if os == "X":
        c = pudlo(a0, a1, u - r, u + r, z - dl, z + dl)
        c = c.union(walec(r, a1 - a0, (a0, u, z - dl), "X")).union(walec(r, a1 - a0, (a0, u, z + dl), "X"))
    else:
        c = pudlo(u - r, u + r, a0, a1, z - dl, z + dl)
        c = c.union(walec(r, a1 - a0, (u, a0, z - dl), "Y")).union(walec(r, a1 - a0, (u, a0, z + dl), "Y"))
    return c


def zapisz(wp, nazwa, katalog=STL):
    os.makedirs(katalog, exist_ok=True)
    sciezka = os.path.join(katalog, nazwa + ".stl")
    cq.exporters.export(wp, sciezka, tolerance=0.02, angularTolerance=0.15)
    return sciezka


# ---------------------------------------------------------------- 01 korpus
def korpus():
    k = (cq.Workplane("XY").box(KW, KD, KH, centered=(True, True, False))
         .edges("|Z").chamfer(FAZ_PION)
         .faces("<Z").edges().chamfer(FAZ_DOL))
    k = k.faces(">Z").shell(-SC)

    for sx in (-1, 1):
        xw = sx * WX
        # wzmocnienie ścianki wokół serwa (3,2 mm od środka): śruby uszu mają 5,4 mm materiału
        ram = pudlo(min(xw, xw - sx * 3.2), max(xw, xw - sx * 3.2), HIP_Y - SV_W / 2 - 6, HIP_Y + SV_W / 2 + 6, DNO - 0.01, KH - 1.5)
        k = k.union(ram)
        # otwór na serwo
        x0, x1 = (WX - 4, KW / 2 + 1) if sx > 0 else (-KW / 2 - 1, -WX + 4)
        k = k.cut(pudlo(x0, x1, HIP_Y - SV_W / 2 - SV_LUZ, HIP_Y + SV_W / 2 + SV_LUZ,
                        SV_ZC - SV_L / 2 - SV_LUZ, SV_ZC + SV_L / 2 + SV_LUZ))
        # otwory na wkręty uszu: szczeliny ±1 mm w Z (rozstaw 48,5..50,5)
        for dz in (-SV_OTW_L / 2, SV_OTW_L / 2):
            for dy in (-SV_OTW_W / 2, SV_OTW_W / 2):
                k = k.cut(otwor_z_szczelina("X", x0, x1, HIP_Y + dy, SV_ZC + dz, 1.2, 1.0))
        # przewody silnika TT na zewnątrz (z tyłu, pod biodrem)
        x0, x1 = (WX - 1, KW / 2 + 1) if sx > 0 else (-KW / 2 - 1, -WX + 1)
        k = k.cut(walec(3.5, x1 - x0, (x0, 24.0, 28.0), "X"))

    # słupki pokrywy w górnych narożnikach (od dołu stożek 45°, druk bez podpór)
    for (x, y) in SLUPKI:
        s = walec(5.5, 20.0, (x, y, KH - 20.0)).union(
            cq.Workplane("XY").add(cq.Solid.makeCone(0.01, 5.5, 5.5, Vector(x, y, KH - 25.5), Vector(0, 0, 1))))
        s = s.intersect(cq.Workplane("XY").box(KW - 0.5, KD - 0.5, KH, centered=(True, True, False)).edges("|Z").chamfer(FAZ_PION))
        k = k.union(s).cut(walec(1.25, 14.0, (x, y, KH - 14.0)))

    # ogniwa: trzy żeberka z gniazdami i cztery sprężynujące języczki ze śrubami M3
    for x in (-20.0, 0.0, 20.0):
        z = pudlo(x - 1.0, x + 1.0, -21.0, 21.0, DNO - 0.01, OG_ZC + 1.5)
        for y in OG_Y:
            z = z.cut(walec(OG_R + 0.4, 4.0, (x - 2.0, y, OG_ZC), "X"))
        k = k.union(z)
    for sx in (-1, 1):
        for y in OG_Y:
            x0 = sx * JEZ_X if sx > 0 else -JEZ_X - JEZ_T
            j = pudlo(x0, x0 + JEZ_T, y - JEZ_W / 2, y + JEZ_W / 2, DNO - 0.01, DNO + JEZ_H)
            j = j.cut(walec(1.65, JEZ_T + 2, (x0 - 1, y, OG_ZC), "X"))
            k = k.union(j)

    # przednia ścianka od środka: szyny Arduino Nano, słupki GY-521
    yw = -WY
    yb = yw + NANO_ODST                                       # przednia powierzchnia płytki Nano
    for (z_kraw, gora) in ((NANO_Z0, False), (NANO_Z0 + 18.0, True)):
        if not gora:
            sz = pudlo(-20.0, 20.0, yw - 0.01, yb + 3.2, z_kraw - 3.0, z_kraw + 1.2)
            sz = sz.cut(pudlo(-21.0, 21.0, yb - 0.2, yb + 1.8, z_kraw - 0.1, z_kraw + 2.0))
            klin = wielokat_yz([(yw - 0.01, z_kraw - 3.0), (yb + 3.2, z_kraw - 3.0), (yw - 0.01, z_kraw - 3.0 - (yb + 3.2 - yw))], -20.0, 20.0)
        else:
            sz = pudlo(-20.0, 20.0, yw - 0.01, yb + 3.2, z_kraw - 1.2, z_kraw + 3.0)
            sz = sz.cut(pudlo(-21.0, 21.0, yb - 0.2, yb + 1.8, z_kraw - 2.0, z_kraw + 0.1))
            klin = wielokat_yz([(yw - 0.01, z_kraw - 1.2), (yb + 3.2, z_kraw - 1.2), (yw - 0.01, z_kraw - 1.2 - (yb + 3.2 - yw))], -20.0, 20.0)
        k = k.union(sz).union(klin)
    for x in (-MPU_OTW / 2, MPU_OTW / 2):
        p = walec(2.8, 5.0, (x, yw - 0.01, MPU_Z0 + 2.54), "Y")
        p = p.union(cq.Workplane("XY").add(cq.Solid.makeCone(4.5, 2.8, 2.0, Vector(x, yw - 0.01, MPU_Z0 + 2.54), Vector(0, 1, 0))))
        k = k.union(p).cut(walec(1.05, 8.0, (x, yw - 1, MPU_Z0 + 2.54), "Y"))

    # tylna ścianka od środka: słupki L298N
    for dx in (-L298_ROZ / 2, L298_ROZ / 2):
        for dz in (-L298_ROZ / 2, L298_ROZ / 2):
            z = L298_ZC + dz
            p = walec(3.2, 4.0, (dx, WY + 0.01, z), "Y").translate((0, -4.0, 0))
            p = p.union(cq.Workplane("XY").add(cq.Solid.makeCone(5.5, 3.2, 1.5, Vector(dx, WY + 0.01, z), Vector(0, -1, 0))))
            k = k.union(p)
            # otwór pod wkręt M3 z luzem ±0,9 mm w X (rozstaw otworów płytek bywa różny)
            k = k.cut(walec(1.25, 4.4, (dx - 0.9, WY - 4.5, z), "Y")).cut(walec(1.25, 4.4, (dx + 0.9, WY - 4.5, z), "Y"))
            k = k.cut(pudlo(dx - 0.9, dx + 0.9, WY - 4.5, WY - 0.1, z - 1.25, z + 1.25))

    # przód z zewnątrz: dwa okrągłe „porty” (ozdoba) i otwór na opcjonalny włącznik z tyłu (zaślepka 0,6 mm)
    for x in (-27.0, 27.0):
        k = k.cut(walec(8.0, 1.2, (x, -KD / 2 - 0.1, 16.0), "Y"))
    k = k.cut(pudlo(-7.5, 7.5, KD / 2 - SC + 0.6, KD / 2 + 1, 6.0, 27.0).translate((30.0, 0, 0)))
    return k


# ---------------------------------------------------------------- 07 próbka serwa (wycinek ścianki, ok. 15 min)
def probka_serwa():
    k = korpus()
    return k.intersect(pudlo(WX - 4.5, KW / 2 + 1, -18.0, 18.0, 12.0, KH - 1.0))


# ---------------------------------------------------------------- 02 pokrywa
def pokrywa():
    zew = (cq.Workplane("XY").box(KW, KD, LH, centered=(True, True, False))
           .edges("|Z").chamfer(FAZ_PION)
           .faces(">Z").edges().chamfer(LFAZ))
    p = zew.faces("<Z").shell(-SC)
    zew = zew.translate((0, 0, KH))
    p = p.translate((0, 0, KH))
    zt = KH + LH
    for (x, y) in SLUPKI:
        p = p.union(walec(5.0, LH - 0.01, (x, y, KH)).intersect(zew))
        p = p.cut(walec(1.7, LH + 2, (x, y, KH - 1))).cut(walec(3.3, 4.0, (x, y, zt - 3.0)))
    # szyja: dwie śruby M3 od środka i otwór na przewody
    for x in (-20.0, 20.0):
        p = p.cut(walec(1.7, 5.0, (x, 0.0, zt - 3.0)))
    p = p.cut(walec(4.0, 5.0, (0.0, 8.0, zt - 3.0)))
    # przednia faza: od środka ścieniona do 0,8 mm na pasek LED (świeci przez plastik)
    n = Vector(0, -1, 1).normalized()
    srodek = Vector(0, -KD / 2 + LFAZ / 2, KH + LH - LFAZ / 2)
    okno = (cq.Workplane("XY").box(84.0, LFAZ * math.sqrt(2) - 2.4, 3.0)
            .rotate((0, 0, 0), (1, 0, 0), 45)
            .translate(tuple(srodek - n * (0.8 + 1.5))))
    p = p.cut(okno)
    return p


# ---------------------------------------------------------------- 03 szyja (czerwona): Tiki 2 wsuwa się jak na kapsułę
def obrys_t2(z0, z1, odsun=0.0):
    pf, pt = T2_W / 2 - odsun, T2_WT / 2 - odsun
    y0, y1 = -T2_D / 2 + odsun, T2_D / 2 - odsun
    w = wielokat_xy([(-pf, y0), (pf, y0), (pt, y1), (-pt, y1)], z0, z1)
    return w.edges("|Z").fillet(max(T2_R - odsun, 0.5))


def szyja():
    z0 = KH + LH
    s = obrys_t2(z0, z0 + SZ_H)
    s = s.faces(">Z").edges().chamfer(0.8)
    s = s.union(ogon(0.0, z0 + SZ_H - 0.01, -T2_W / 2 + 2 + 1 + LUZ, T2_W / 2 - 3, 0.0))
    s = s.union(kula(0.9, (0.0, 0.0, z0 + SZ_H + OGON_H - 0.3)))
    # w środku pusto (ścianki 2 mm, góra 3 mm pod ogonem), zostają słupki śrub i kanał przewodów
    s = s.cut(obrys_t2(z0 - 0.01, z0 + SZ_H - 3.0, odsun=2.0))
    for x in (-20.0, 20.0):
        s = s.union(walec(3.5, SZ_H - 3.0, (x, 0.0, z0)))
    s = s.union(walec(5.0, SZ_H - 3.0, (0.0, 8.0, z0)).intersect(obrys_t2(z0, z0 + SZ_H)))
    for x in (-20.0, 20.0):
        s = s.cut(walec(1.25, 10.0, (x, 0.0, z0 - 0.01)))
    # kanał przewodów: z tyłu szyi w dół do pokrywy
    s = s.cut(walec(3.0, 7.0, (0.0, 8.0, z0 - 0.01))).cut(walec(3.0, 10.0, (0.0, 7.0, z0 + 6.0), "Y"))
    return s


# ---------------------------------------------------------------- 04 noga (2 sztuki, ta sama na obie strony)
def noga():
    """Układ lokalny do druku: płytka w XY, z=0 strona orczyka (do korpusu), z=NOGA_T strona silnika.
    Biodro w (0,0), oś koła w (0,-NOGA_L)."""
    L, T = NOGA_L, NOGA_T
    dol = L + TT_PRZOD + 2.0
    plyta = (cq.Workplane("XY").rect(30.0, dol).extrude(T).translate((0, -dol / 2, 0))
             .union(cq.Workplane("XY").circle(17.0).extrude(T)))
    plyta = plyta.edges("|Z").edges("<Y").fillet(5.0)
    # listwy trzymające silnik (po bokach przekładni)
    s0, s1 = -(L - (TT_DL - TT_PRZOD)) - 2.0, -(L + TT_PRZOD) + 1.0
    for sx in (-1, 1):
        x0 = sx * (TT_W / 2 + 0.3)
        plyta = plyta.union(pudlo(min(x0, x0 + sx * 3.0), max(x0, x0 + sx * 3.0), s1, s0, T - 0.01, T + 9.0)
                            .edges("|Y").chamfer(0.8))
    # orczyk: płytka okrągła Ø24,5 (1,8 mm) i krzyżak (3,2 mm), od strony korpusu
    plyta = plyta.cut(walec(12.25, 1.8, (0, 0, -0.01)))
    for kat in (0, 90):
        plyta = plyta.cut(cq.Workplane("XY").box(6.4, 32.0, 3.2, centered=(True, True, False)).rotate((0, 0, 0), (0, 0, 1), kat).translate((0, 0, -0.01)))
    plyta = plyta.cut(walec(5.5, 3.2, (0, 0, -0.01)))
    plyta = plyta.cut(walec(1.8, T + 2, (0, 0, -1))).cut(walec(3.75, 2.6, (0, 0, T - 2.6 + 0.01)))
    # wał silnika (wewnętrzny czop) i śruby M3 przez szczeliny ±4 mm
    plyta = plyta.cut(walec(4.5, T + 2, (0, -L, -1)))
    for d in TT_OTW:
        y = -L + d
        plyta = plyta.cut(pudlo(-1.7, 1.7, y - 4.0, y + 4.0, -1, T + 1)).cut(walec(1.7, T + 2, (0, y - 4.0, -1))).cut(walec(1.7, T + 2, (0, y + 4.0, -1)))
    # odciążenie między biodrem a silnikiem
    return plyta


# ---------------------------------------------------------------- 05 opaska z uszami na Tiki 2 (druk na płasko)
def uszy(xz_gora, dl, spad=2.0):
    """Dwa uszy (fazowane płetwy) na wysokości z=xz_gora, wyciągnięte wzdłuż Y na dl.
    spad: o ile podstawa schodzi w dół (na zaokrąglonej głowie więcej); część w głowie potem się wycina."""
    u = None
    for sx in (-1, 1):
        pts = [(10, 2.0 - spad), (28, 2.0 - spad), (37, 10), (40, 22), (31, 30), (16, 24)]
        pts = [(sx * x, xz_gora + z - 2.0) for (x, z) in pts]
        if sx < 0:
            pts = pts[::-1]
        e = wielokat_xz(pts, 0, dl).edges().chamfer(1.0)
        u = e if u is None else u.union(e)
    return u


def prostokat_xz(polw, z0, z1, r_gora, dl):
    w = wielokat_xz([(-polw, z0), (polw, z0), (polw, z1), (-polw, z1)], 0, dl)
    return w.edges("|Y").edges(">Z").fillet(r_gora)


def opaska_tiki2():
    # zakładana 6..11,5 mm od przodu głowy: za zaokrągleniem przednich narożników, przed USB-C pieska (y 12..16,8)
    dl, grub, glebia = 5.5, 2.4, 28.0
    pw = 32.45                                   # połowa szerokości Tiki 2 na tej głębokości (zwęża się do tyłu)
    zg = T2_H
    zew = prostokat_xz(pw + grub, zg - glebia, zg + grub, T2_RGORA + grub, dl)
    wew = prostokat_xz(pw, zg - glebia - 1, zg, T2_RGORA, dl)
    return zew.cut(wew).union(uszy(zg + grub, dl, spad=17.0)).cut(wew)


# ---------------------------------------------------------------- nowa głowa: ekran poziomo
def g_okno():
    # pole obrazu na środku przodu; szkło przesunięte w lewo, bo obraz leży 3,3 mm od prawej krawędzi szkła
    szk_x1 = AA_W / 2 + AA_BOK
    szk_x0 = szk_x1 - PANEL_W
    szk_z0, szk_z1 = G_EZ - PANEL_H / 2, G_EZ + PANEL_H / 2
    pl_x0, pl_x1 = szk_x0 + 1.06, szk_x1 + 5.8
    pl_z0, pl_z1 = szk_z0 - 1.3, szk_z1 + 4.6
    return szk_x0, szk_x1, szk_z0, szk_z1, pl_x0, pl_x1, pl_z0, pl_z1


def piesek_xz(u, v):
    """Płytka pieska obrócona: v (0..86, wzdłuż płytki) -> x od -43, u (±28) -> z wokół P_ZC."""
    return -43.0 + v, P_ZC + u


G_SLUPKI = [piesek_xz(u, v) for (u, v) in ((-26.0, 6.5), (26.0, 6.5), (-26.0, 79.6), (26.0, 79.6))]


def g_bryla():
    return (cq.Workplane("XY").box(GW, GD, GH, centered=(True, False, False)).edges().chamfer(G_FAZ))


def g_wnetrze():
    # fazki równoległe do zewnętrznych (fazka c przesunięta o grubość t: c - 0,586 t), więc narożniki mają pełną ściankę
    return pudlo(-GW / 2 + G_SC, GW / 2 - G_SC, G_SC, GD - G_SC, G_PODLOGA, GH - G_SC).edges().chamfer(G_FAZ - 0.586 * G_SC)


def glowa_przod():
    szk_x0, szk_x1, szk_z0, szk_z1, pl_x0, pl_x1, pl_z0, pl_z1 = g_okno()
    g = g_bryla().cut(g_wnetrze()).intersect(pudlo(-GW, GW, -1, G_PODZIAL, -1, GH + 1))
    # słupki śrub pleców (M2 × 8) i płytki pieska (M2 × 6)
    for (x, z) in G_SLUPKI:
        g = g.union(walec(2.6, G_PODZIAL - G_SC + 0.01, (x, G_SC - 0.01, z), "Y")).cut(walec(0.85, 10.0, (x, G_PODZIAL - 10.0 + 0.01, z), "Y"))
    for (u, v) in ((-2.0, 83.0), (0.5, 7.5)):
        x, z = piesek_xz(u, v)
        g = g.union(walec(2.5, Y_PCB - G_SC - 0.2 + 0.01, (x, G_SC - 0.01, z), "Y")).cut(walec(0.85, 7.0, (x, Y_PCB - 7.0, z), "Y"))
    # rowek na krawędź płytki pieska z lewej (v = 0)
    lx = -43.0
    g = g.union(pudlo(-GW / 2 + G_SC - 0.01, lx + 1.6, Y_PCB - 2.0, Y_PCB + PCB + 2.0, P_ZC - 16.0, P_ZC + 16.0)
                .cut(pudlo(-GW / 2 + G_SC, lx + 1.2, Y_PCB - 0.15, Y_PCB + PCB + 0.15, P_ZC - 17.0, P_ZC + 17.0)))
    # zatrzaski płytki C3: góra, dół, prawa (lewa wolna: tam szkło wystaje i taśma owija krawędź)
    yp = SKORA + PANEL_T + PCB                       # tył płytki C3
    for x in (-2.0, 22.0):
        g = g.union(pudlo(x - 3, x + 3, G_SC - 0.01, yp + 1.0, pl_z1 + 0.2, pl_z1 + 2.2))
        g = g.union(pudlo(x - 3, x + 3, yp + 0.1, yp + 1.0, pl_z1 - 0.4, pl_z1 + 0.2))
    for x in (-18.0, 18.0):
        g = g.union(pudlo(x - 3, x + 3, G_SC - 0.01, yp + 1.0, G_PODLOGA - 0.01, pl_z0 - 0.2))
        g = g.union(pudlo(x - 3, x + 3, yp + 0.1, yp + 1.0, pl_z0 - 0.2, pl_z0 + 0.4))
    for z in (G_EZ - 10.0, G_EZ + 10.0):
        g = g.union(pudlo(pl_x1 + 0.2, pl_x1 + 2.2, G_SC - 0.01, yp + 1.0, z - 3, z + 3))
        g = g.union(pudlo(pl_x1 - 0.4, pl_x1 + 0.2, yp + 0.1, yp + 1.0, z - 3, z + 3))
    # rurka mikrofonu (u=25, v=16) i tulejka światłowodu diody stanu (u=26,8, v=29)
    mx, mz = piesek_xz(25.0, 16.0)
    dx, dz = piesek_xz(26.8, 29.0)
    g = g.union(walec(1.8, Y_PCB - 4.4 - G_SC + 0.5, (mx, G_SC - 0.5, mz), "Y"))
    g = g.union(walec(2.3, 7.5, (dx, G_SC - 0.5, dz), "Y"))
    # kołyska mikroprzełącznika MÓW pod klawiszem na górze
    kx, ky = 14.0, 9.0
    g = g.union(pudlo(kx - 5, kx + 5, G_SC - 0.01, ky + 5, GH - G_SC - 7.5, GH - G_SC + 0.01)
                .cut(pudlo(kx - 3.15, kx + 3.15, ky - 3.15, ky + 3.15, GH - G_SC - 8, GH - G_SC - 2.2)))
    ciecia = [
        pudlo(-AA_W / 2 - OKNO_ZAPAS, AA_W / 2 + OKNO_ZAPAS, -1, G_SC + 1, G_EZ - AA_H / 2 - OKNO_ZAPAS, G_EZ + AA_H / 2 + OKNO_ZAPAS)
        .edges("|Y").fillet(1.2),
        pudlo(szk_x0 - 0.2, szk_x1 + 0.2, SKORA, G_SC + 0.6, szk_z0 - 0.2, szk_z1 + 0.2),
        walec(1.0, Y_PCB, (mx, -1, mz), "Y"),
        walec(1.6, 10.0, (dx, -1, dz), "Y"),
        pudlo(GW / 2 - G_SC - 1, GW / 2 + 1, Y_PCB - 4.2, Y_PCB + 0.6, P_ZC - 1.2 - 0.5, P_ZC + 9.8 + 0.5),   # USB-C pieska z prawej
        walec(3.4, G_SC + 2, (kx, ky, GH - G_SC - 1)),                                                        # klawisz MÓW
        walec(1.8, 3.0, (kx, ky, GH - G_SC - 2.3)),
        ogon(LUZ, -0.01, -GW / 2 + 16.5, GW / 2 + 1, 13.5),                                                  # rowek jak w Tiki 2
        walec(1.2, 1.4, (0.0, 13.5, OGON_H + LUZ - 0.2)),
    ]
    for c in ciecia:
        g = g.cut(c)
    return g


def glowa_plecy():
    g = g_bryla().cut(g_wnetrze()).intersect(pudlo(-GW, GW, G_PODZIAL, GD + 1, -1, GH + 1))
    gx, gz = piesek_xz(0.0, 31.5)                    # głośnik za płytką, jak w Tiki 2
    y_glos = GD - G_SC - GLOS_T
    pier = walec(GLOS_R + 1.4, GD - G_SC - y_glos - 1.2 + 0.01, (gx, y_glos + 1.2, gz), "Y")
    pier = pier.cut(walec(GLOS_R + 0.25, GLOS_T + 2, (gx, y_glos - 1, gz), "Y")).cut(pudlo(gx + 6, gx + 17, y_glos - 1, GD, gz + 10, gz + 22))
    g = g.union(pier)
    for rz in range(-4, 5):
        for k in range(-4, 5):
            x = k * 3.4 + (0 if rz % 2 == 0 else 1.7)
            z = rz * 2.95
            if x * x + z * z <= 13.5 * 13.5:
                g = g.cut(walec(1.1, G_SC + 2, (gx + x, GD - G_SC - 1, gz + z), "Y"))
    for (x, z) in G_SLUPKI:
        g = g.cut(walec(1.15, G_SC + 2, (x, GD - G_SC - 1, z), "Y"))
        g = g.cut(cq.Workplane("XY").add(cq.Solid.makeCone(1.15, 2.2, 1.05, Vector(x, GD - 1.05, z), Vector(0, 1, 0))))
    g = g.cut(walec(2.5, G_SC + 2, (22.0, GD - G_SC - 1, 9.0), "Y"))          # przewód do robota (UART + GND)
    g = g.cut(ogon(LUZ, -0.01, -GW / 2 + 16.5, GW / 2 + 1, 13.5))
    return g


def klawisz():
    return walec(3.1, 4.5, (0, 0, 0)).union(walec(4.6, 1.0, (0, 0, 0))).edges(">Z").chamfer(0.5)


def opaska_glowy():
    dl, grub, glebia = 10.0, 2.4, 26.0
    pw, zg = GW / 2 + 0.15, GH + 0.15
    def prof(p, z1, f):
        return wielokat_xz([(-p, zg - glebia), (p, zg - glebia), (p, z1 - f), (p - f, z1), (-p + f, z1), (-p, z1 - f)], 0, dl)
    wew = prof(pw, zg, G_FAZ)
    o = prof(pw + grub, zg + grub, G_FAZ + grub * 0.41).cut(wew)
    return o.union(uszy(zg + grub, dl)).cut(wew)


def probka_okna():
    szk_x0, szk_x1, szk_z0, szk_z1, pl_x0, pl_x1, pl_z0, pl_z1 = g_okno()
    return glowa_przod().intersect(pudlo(pl_x0 - 4, pl_x1 + 4, -1, 9.0, G_PODLOGA - 0.5, pl_z1 + 3.0))


# ---------------------------------------------------------------- eksport
def ustaw_do_druku(wp, nazwa):
    """Obraca części tak, jak leżą na stole (bez podpór)."""
    bb = wp.val().BoundingBox()
    if nazwa in ("02_pokrywa",):
        wp = wp.rotate((0, 0, 0), (1, 0, 0), 180)
    elif nazwa in ("03_szyja",):
        pass
    elif nazwa in ("10_glowa_przod", "13_probka_okna"):
        wp = wp.rotate((0, 0, 0), (1, 0, 0), 90)
    elif nazwa in ("11_glowa_plecy",):
        wp = wp.rotate((0, 0, 0), (1, 0, 0), -90)
    elif nazwa in ("05_opaska_tiki2", "12_opaska_glowy"):
        wp = wp.rotate((0, 0, 0), (1, 0, 0), 90)
    elif nazwa in ("07_probka_serwa",):
        wp = wp.rotate((0, 0, 0), (0, 1, 0), 90)
    bb = wp.val().BoundingBox()
    return wp.translate((-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))


CZESCI = [
    ("01_korpus", korpus),
    ("02_pokrywa", pokrywa),
    ("03_szyja", szyja),
    ("04_noga_x2", noga),
    ("05_opaska_tiki2", opaska_tiki2),
    ("07_probka_serwa", probka_serwa),
    ("10_glowa_przod", glowa_przod),
    ("11_glowa_plecy", glowa_plecy),
    ("12_opaska_glowy", opaska_glowy),
    ("13_probka_okna", probka_okna),
    ("14_klawisz_mow", klawisz),
]

if __name__ == "__main__":
    import sys
    wybor = sys.argv[1:]
    zlozenie = cq.Assembly()
    for nazwa, f in CZESCI:
        if wybor and not any(w in nazwa for w in wybor):
            continue
        wp = f()
        s = wp.val()
        print(f"{nazwa:18s} ok={s.isValid()} bryl={len(wp.solids().vals())} V={s.Volume() / 1000:.1f} cm3", flush=True)
        zapisz(ustaw_do_druku(wp, nazwa), nazwa)
        zapisz(wp, "zlozenie_" + nazwa, os.path.join(TU, "zlozenie"))
        zlozenie.add(wp, name=nazwa)
    if not wybor:
        zlozenie.save(os.path.join(TU, "robot_czesci.step"))
