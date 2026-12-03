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
KW, KD, KH = 108.0, 86.0, 74.0         # zewnętrzne: szerokość X, głębokość Y, wysokość Z (bez pokrywy)
SC = 2.2                               # ścianka
DNO = SC                               # dno
R_PION = 18.0                          # zaokrąglenie pionowych narożników
LUK = 9.0                              # przód wygięty w łuk: środek wysunięty o 9 mm przed narożniki
KIL_Z, KIL_W, R_KIL = 20.0, (8.0, 14.0, 0.0), 8.0   # kil: na dolnych 20 mm obrys zwęża się do dna o (przód, boki, tył)
POCHYL = 6.0                           # górna krawędź korpusu i pokrywa pochylone do przodu (°): z przodu niżej, z tyłu wyżej
TG = math.tan(math.radians(POCHYL))
PAS_Z, ROWEK_W, ROWEK_G = 22.0, 1.0, 0.7   # linia podziału dookoła korpusu nad kilem: szerokość, głębokość
BARK_W, BARK_T = 10.5, 8.0             # barki: dwie listwy obok serwa i mostek nad nim, wystają 8 mm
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
OG_Y = (-30.0, -9.8)                   # z przodu dna; z tyłu stoi Arduino Uno
OG_ZC = DNO + 0.6 + OG_R
JEZ_X = 34.2                           # wewnętrzna powierzchnia języczka (między łbami śrub 64,4 mm na ogniwo 65 mm)
JEZ_T, JEZ_H, JEZ_W = 2.4, 18.0, 14.0

# płytki
# Arduino Uno (68,6 × 53,3) z Sensor Shield v5 stoi pionowo na tylnej ściance, USB-B do góry, elementami do środka.
# Otwory Uno (od rogu przy USB, w mm): (13,97; 2,54) (15,24; 50,8) (66,04; 7,62) (66,04; 35,56).
UNO_L, UNO_W = 68.58, 53.34
UNO_GORA = 71.2                        # górna krawędź płytki (od strony USB)
UNO_ODST = 3.0                         # słupki od ścianki (piny od spodu Uno)
UNO_OTW = [(13.97, 2.54), (15.24, 50.8), (66.04, 7.62), (66.04, 35.56)]
MPU_Z0 = 26.0                          # GY-521 (21 × 16), dwa otwory przy dolnej krawędzi, na przedniej ściance
MPU_OTW = 15.24
L298_ROZ = 37.5                        # L298N 43 × 43 na zewnątrz pleców: rozstaw otworów (SPRAWDŹ, otwory mają luz)
L298_ZC = 47.5

# pokrywa
LH, LFAZ = 10.0, 8.0                  # wysokość i fazka górnych krawędzi boków i tyłu
MASKA_L, MASKA_Z0 = 22.0, 2.0          # przód pokrywy: pochyła „maska” od z=KH+2 do wierzchu na 22 mm (pasek LED pod nią)
LED_SZER = 70.0                        # okno paska LED: tylko na płaskim odcinku przedniej fazki
SLUPKI = [(sx * 40.0, sy * 29.0) for sx in (-1, 1) for sy in (-1, 1)]   # na płaskiej części pokrywy, łącznikiem do narożnika

# szyja: obrys spodu głowy Tiki 2 i jaskółczy ogon jak w kapsule (tiki2.csx: OGON_*)
T2_W, T2_WT, T2_D, T2_R = 66.0, 62.0, 27.0, 6.0
OGON_DOL, OGON_GORA, OGON_H = 9.0, 14.0, 2.5
SZ_H = 9.0                             # szyja: niska, rozchyla się pod 45° do szyny głowy
SZ_Y = -10.0                           # szyja (i głowa) przesunięta do przodu korpusu

# noga: czworobok, koło chodzi pionowo pod biodrem (geometria policzona w ../obliczenia/noga.py)
# Widok z boku względem osi biodra: v = y (do tyłu +), w = z (w górę +). Udo H-K siedzi na orczyku serwa,
# cięgno P-Q obraca się na śrubie w listwie barku, goleń K-Q-W niesie silnik TT (W = wał koła).
N4_UDO = 46.844                        # H -> K
N4_P = (15.775, 32.777)                # przegub cięgna na korpusie
N4_CIEGLO = 33.414                     # P -> Q
N4_KQ = 32.795                         # K -> Q (goleń)
N4_W = (-66.692, 42.016)               # oś koła w układzie goleni (oś x: K -> Q, oś y: 90° w lewo)
N4_GAL = -1                            # które z dwóch złożeń czworoboku
N4_KAT = (-27.788, 24.207)             # zakres kąta uda (°): 0 = udo poziomo do tyłu (środek serwa), + = kucanie
Z_UDO, T_UDO = ORCZYK, 5.0             # płaszczyzna uda i cięgna (od ścianki korpusu na zewnątrz), grubość
Z_GOL, T_GOL = Z_UDO + T_UDO + 0.5, 5.0   # płaszczyzna goleni (0,5 mm luzu, podkładka M3)
BUT_SC, BUT_LUZ = 2.0, 0.4             # rynna wokół przekładni i silnika TT, otwarta na zewnątrz (od koła)
TT_W, TT_T = 22.3, 18.7                # silnik TT 1:48 (SPRAWDŹ): szerokość, grubość (wzdłuż wału)
TT_PRZOD, TT_DL = 11.5, 70.3           # wał od przedniego końca przekładni, długość z silnikiem
TT_OSL = 35.0                          # osłona silnika od tej odległości od wału (koło ma R33)
TT_OTW = (7.4, 24.9)                   # otwory M3 od wału w stronę silnika (SPRAWDŹ: w goleni są szczeliny ±4 mm)
Z_KOLA = Z_GOL + T_GOL + TT_T + 1.0 + 13.0   # środek koła (szer. 26) od ścianki korpusu

# Tiki 2 (głowa): wymiary z tiki2.csx
T2_H, T2_ZPOD, T2_RGORA = 129.0, 34.0, 18.0

# nowa głowa: ekran 2,4" poziomo
GW, GD, GH = 93.0, 40.0, 72.0         # głębokość 40: z boku głowa wygląda jak hełm, nie jak tablet
G_SC, G_PODLOGA, G_FAZ = 2.0, 4.0, 3.0
G_FAZ_P = 6.0                          # przód głowy: fazka 6 mm dookoła („przyłbica”)
G_RG, G_RD = 14.0, 8.0                 # zaokrąglenie górnych i dolnych narożników przodu głowy
G_TYL = 14.0                           # górna tylna krawędź głowy ścięta 14 mm (klin w profilu)
KOLPAK_R = 21.5                        # kołpak na żółtą felgę TT (na taśmę dwustronną; SPRAWDŹ średnicę felgi)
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
LUK_R = (KW * KW / 4 + LUK * LUK) / (2 * LUK)     # promień łuku przodu
LUK_YC = -KD / 2 - LUK + LUK_R                      # środek łuku (y)


def obrys(wp=0.0, wb=0.0, wt=0.0, r=R_PION, sy=1.0):
    """Obrys w XY: KW × KD, przód łukiem (współśrodkowym, więc wcięcie wp to równa ścianka), narożniki r.
    wp, wb, wt: wcięcia przodu, boków i tyłu; sy: skala Y (pokrywa leży pochyło)."""
    xb = KW / 2 - wb
    rp = LUK_R - wp
    ym, ye = LUK_YC - rp, LUK_YC - math.sqrt(rp * rp - xb * xb)
    yt = KD / 2 - wt
    return (cq.Sketch().arc((-xb, ye * sy), (0, ym * sy), (xb, ye * sy))
            .segment((xb, ye * sy), (xb, yt * sy)).segment((-xb, yt * sy)).segment((-xb, ye * sy))
            .assemble().vertices().fillet(r))


def przod_y(x, d=0.0):
    """y przedniej ściany (łuku) w danym x, d = wcięcie."""
    return LUK_YC - math.sqrt((LUK_R - d) ** 2 - x * x)


def loft(*war):
    """Loft prostokreślny przez obrysy: war = (szkic, z), ..."""
    return cq.Workplane().placeSketch(*[sk.moved(cq.Location(Vector(0, 0, z))) for sk, z in war]).loft(ruled=True)


def nad_pokrywa(dz=0.0):
    """Wszystko nad pochyloną płaszczyzną z = KH + dz + y·tg(POCHYL) (górna krawędź korpusu)."""
    return wielokat_yz([(-200, KH + dz - 200 * TG), (200, KH + dz + 200 * TG), (200, KH + 300), (-200, KH + 300)], -KW, KW)


def bryla_korpusu(d=0.0):
    """Zewnętrzna bryła korpusu wcięta o d (d < 0: na zewnątrz): kil + ściany, ścięta pochyłą płaszczyzną."""
    w = KIL_W
    dol = obrys(w[0] + d * 1.08, w[1] + d * 1.22, w[2] + d, max(R_KIL - d, 1.0))
    gora = obrys(d, d, d, R_PION - d)
    b = loft((dol, 0.0), (gora, KIL_Z))
    b = b.union(cq.Workplane().placeSketch(gora).extrude(KH + 20 - KIL_Z).translate((0, 0, KIL_Z)))
    return b.cut(nad_pokrywa())


def wnetrze_korpusu():
    w, f = KIL_W, 1 - SC / (KIL_Z + 1.5)
    dol = obrys(w[0] * f + SC * 1.08, w[1] * f + SC * 1.22, w[2] * f + SC, max(R_KIL - SC, 1.0))
    gora = obrys(SC, SC, SC, R_PION - SC)
    b = loft((dol, DNO), (gora, KIL_Z + 1.5))
    return b.union(cq.Workplane().placeSketch(gora).extrude(KH + 30 - KIL_Z).translate((0, 0, KIL_Z + 1.5)))


def korpus():
    zew = bryla_korpusu()
    k = zew.cut(wnetrze_korpusu())

    # linia podziału: pas dookoła nad kilem
    pas = zew.cut(bryla_korpusu(ROWEK_G)).intersect(pudlo(-KW, KW, -KD, KD, PAS_Z - ROWEK_W / 2, PAS_Z + ROWEK_W / 2))
    k = k.cut(pas)
    # płyta pancerza na przodzie: wystaje 1,6 mm i idzie po łuku
    plyta = bryla_korpusu(-1.6).cut(zew).intersect(pudlo(-33.0, 33.0, -KD, -20.0, PAS_Z + 4.0, KH - 10.0).edges("|Y").fillet(6.0))
    k = k.union(plyta)
    zew = zew.union(plyta)

    for sx in (-1, 1):
        xw = sx * WX
        # wzmocnienie ścianki wokół serwa (3,2 mm od środka): śruby uszu mają 5,4 mm materiału
        ram = pudlo(min(xw, xw - sx * 3.2), max(xw, xw - sx * 3.2), HIP_Y - SV_W / 2 - 6, HIP_Y + SV_W / 2 + 6, KIL_Z, KH - 1.5)
        k = k.union(ram.intersect(zew))
        # otwór na serwo
        x0, x1 = (WX - 4, KW / 2 + 1) if sx > 0 else (-KW / 2 - 1, -WX + 4)
        k = k.cut(pudlo(x0, x1, HIP_Y - SV_W / 2 - SV_LUZ, HIP_Y + SV_W / 2 + SV_LUZ,
                        SV_ZC - SV_L / 2 - SV_LUZ, SV_ZC + SV_L / 2 + SV_LUZ))
        # barki: ramka wokół wierzchu serwa (dwie listwy i mostek nad uszami), druk bez podpór (fazki 45°)
        yb = SV_W / 2 + 0.6                                  # od środka do listwy (uszy mają szerokość serwa)
        zb0, zb1 = SV_ZC - SV_L / 2 - 7.0 - 1.0, KH + 8.0    # od spodu uszu do góry korpusu (ścina pochyła płaszczyzna)
        xa, xb = sx * (KW / 2 - 1.0), sx * (KW / 2 + BARK_T)
        rama = pudlo(min(xa, xb), max(xa, xb), -yb - BARK_W, yb + BARK_W, zb0, zb1)
        rama = rama.cut(pudlo(min(xa, xb) - 1, max(xa, xb) + 1, -yb, yb, zb0 - 1, SV_ZC + SV_L / 2 + 7.0 + 0.6))
        rama = rama.edges("|X").fillet(3.0)
        klin = wielokat_xz([(sx * (KW / 2 - 1.0), zb0 - 0.01), (sx * (KW / 2 + BARK_T + 0.5), zb0 - 0.01),
                            (sx * (KW / 2 + BARK_T + 0.5), zb0 + BARK_T + 1.5)][::sx], -KD, KD)
        k = k.union(rama.cut(klin))
        # otwory na wkręty uszu: szczeliny ±1 mm w Z (rozstaw 48,5..50,5)
        for dz in (-SV_OTW_L / 2, SV_OTW_L / 2):
            for dy in (-SV_OTW_W / 2, SV_OTW_W / 2):
                k = k.cut(otwor_z_szczelina("X", x0, x1, HIP_Y + dy, SV_ZC + dz, 1.2, 1.0))
        # przegub cięgna nogi: tulejka (kropla 45°, druk bez podpór) na listwie barku, śruba M3 × 30 na wylot,
        # nakrętka samokontrująca w środku korpusu
        yp, zp = HIP_Y + N4_P[0], HIP_Z + N4_P[1]
        r, q = 5.0, 5.0 * math.sqrt(0.5)
        xa, xb = sx * (KW / 2 + BARK_T - 1.0), sx * (KW / 2 + Z_UDO - 0.5)
        tul = walec(r, abs(xb - xa), (min(xa, xb), yp, zp), "X")
        tul = tul.union(wielokat_yz([(yp + q, zp - q), (yp, zp - r * math.sqrt(2)), (yp - q, zp - q), (yp, zp)], min(xa, xb), max(xa, xb)))
        k = k.union(tul)
        xi, xo = sx * (WX - 3.2 - 1.0), sx * (KW / 2 + Z_UDO + 1.0)
        k = k.cut(walec(1.65, abs(xo - xi), (min(xi, xo), yp, zp), "X"))

    # słupki pokrywy w górnych narożnikach (od dołu stożek 45°, druk bez podpór)
    for (x, y) in SLUPKI:
        xn, yn = (x + math.copysign(5.0, x), y + 5.0) if y > 0 else (x + math.copysign(8.5, x), y - 2.0)   # łącznik do ścianki
        s = kapsula((x, y), 5.5, (xn, yn), 5.5, 28.0, KH - 20.0)
        for (a, b) in ((x, y), (xn, yn)):
            s = s.union(cq.Workplane("XY").add(cq.Solid.makeCone(0.01, 5.5, 5.5, Vector(a, b, KH - 25.5), Vector(0, 0, 1))))
        s = s.intersect(zew)
        k = k.union(s).cut(walec(1.25, 22.0, (x, y, KH + y * TG - 14.0)))

    # ogniwa: trzy żeberka z gniazdami i cztery sprężynujące języczki ze śrubami M3
    for x in (-20.0, 0.0, 20.0):
        z = pudlo(x - 1.0, x + 1.0, -WY - 0.01, max(OG_Y) + 11.0, DNO - 0.01, OG_ZC + 1.5)
        for y in OG_Y:
            z = z.cut(walec(OG_R + 0.4, 4.0, (x - 2.0, y, OG_ZC), "X"))
        k = k.union(z.intersect(zew))
    for sx in (-1, 1):
        for y in OG_Y:
            x0 = sx * JEZ_X if sx > 0 else -JEZ_X - JEZ_T
            j = pudlo(x0, x0 + JEZ_T, y - JEZ_W / 2, y + JEZ_W / 2, DNO - 0.01, DNO + JEZ_H)
            j = j.cut(walec(1.65, JEZ_T + 2, (x0 - 1, y, OG_ZC), "X"))
            k = k.union(j)

    # przednia ścianka od środka: słupki GY-521 (przetwornica nad nim, na taśmie)
    yk = -WY + 5.0                                     # czoło słupków (GY-521 tam, gdzie był przy płaskiej ściance)
    for x in (-MPU_OTW / 2, MPU_OTW / 2):
        yw = przod_y(x, SC) - 0.5
        p = walec(2.8, yk - yw, (x, yw, MPU_Z0 + 2.54), "Y")
        p = p.union(cq.Workplane("XY").add(cq.Solid.makeCone(4.5, 2.8, 2.0, Vector(x, yw, MPU_Z0 + 2.54), Vector(0, 1, 0))))
        k = k.union(p.intersect(zew)).cut(walec(1.05, 8.0, (x, yk - 8.0, MPU_Z0 + 2.54), "Y"))

    # tylna ścianka od środka: słupki Arduino Uno (płytka pionowo, USB-B u góry)
    for (u, v) in UNO_OTW:
        x, z = v - UNO_W / 2, UNO_GORA - u
        p = walec(3.0, UNO_ODST + 0.01, (x, WY - UNO_ODST, z), "Y")
        p = p.union(cq.Workplane("XY").add(cq.Solid.makeCone(5.0, 3.0, 1.5, Vector(x, WY + 0.01, z), Vector(0, -1, 0))))
        k = k.union(p).cut(walec(1.25, UNO_ODST + 1.8, (x, WY - UNO_ODST - 0.01, z), "Y"))

    # tylna ścianka z zewnątrz: słupki L298N (radiatorem na zewnątrz) i przelot przewodów obok Uno
    yz = KD / 2
    for dx in (-L298_ROZ / 2, L298_ROZ / 2):
        for dz in (-L298_ROZ / 2, L298_ROZ / 2):
            z = L298_ZC + dz
            p = walec(3.2, 4.0, (dx, yz - 0.01, z), "Y")
            p = p.union(cq.Workplane("XY").add(cq.Solid.makeCone(5.5, 3.2, 1.5, Vector(dx, yz - 0.01, z), Vector(0, 1, 0))))
            k = k.union(p)
            # otwór pod wkręt M3 z luzem ±0,9 mm w X (rozstaw otworów płytek bywa różny)
            k = k.cut(walec(1.25, 4.4, (dx - 0.9, yz, z), "Y")).cut(walec(1.25, 4.4, (dx + 0.9, yz, z), "Y"))
            k = k.cut(pudlo(dx - 0.9, dx + 0.9, yz, yz + 4.4, z - 1.25, z + 1.25))
    k = k.cut(walec(4.5, SC + 2, (31.8, WY - 1, 20.0), "Y"))

    # kratka na kilu z przodu: pięć poziomych rowków po łuku
    skora = zew.cut(bryla_korpusu(0.8))
    for i in range(5):
        z = 9.5 + i * 2.2
        k = k.cut(skora.intersect(pudlo(-22.0, 22.0, -KD, -20.0, z - 0.55, z + 0.55)))
    # otwór na opcjonalny włącznik z tyłu (zaślepka 0,6 mm)
    k = k.cut(pudlo(-7.5, 7.5, KD / 2 - SC + 0.6, KD / 2 + 1, 6.0, 27.0).translate((-28.5, 0, 0)))
    return k.cut(nad_pokrywa())


# ---------------------------------------------------------------- 07 próbka serwa (wycinek ścianki, ok. 15 min)
def probka_serwa():
    k = korpus()
    return k.intersect(pudlo(WX - 4.5, KW / 2 + 1, -18.0, 18.0, 12.0, KH - 1.0))


# ---------------------------------------------------------------- 02 pokrywa
Z_POKR = KH + LH / math.cos(math.radians(POCHYL))   # wierzch pokrywy w y = 0 (z = Z_POKR + y·TG)
Z_GLOWY = Z_POKR + SZ_Y * TG + SZ_H                 # spód głowy (wierzch szyi, poziomy)


def pokrywa():
    """Pokrywa budowana płasko (oś y rozciągnięta 1/cos), potem obrócona o POCHYL wokół krawędzi y = 0, z = KH.
    Boki i tył ścięte ~51°, przód 45° po łuku (pasek LED świeci przez ściankę 0,8 mm). Otwory pionowe."""
    a = math.radians(POCHYL)
    sy = 1 / math.cos(a)
    fz, fb = LH, LFAZ                                   # wcięcia wierzchu: przód (45°), boki i tył
    zew = loft((obrys(sy=sy), 0.0), (obrys(fz, fb, fb, R_PION - fb, sy=sy), LH))
    t45, tb = SC * math.sqrt(2), SC * math.hypot(1, fb / LH)
    hw = LH - SC
    wew = loft((obrys(t45, tb, tb, R_PION - tb, sy=sy), -0.01),
               (obrys(fz * hw / LH + t45, fb * hw / LH + tb, fb * hw / LH + tb, R_PION - fb * hw / LH - tb, sy=sy), hw))
    p = zew.cut(wew)
    for (x, y) in SLUPKI:
        p = p.union(walec(5.0, LH - 0.01, (x, y * sy, 0)).intersect(zew))
    # rowek „klapy” na wierzchu (zaokrąglony prostokąt 70 × 46) między łbami śrub a szyją
    rk = (cq.Workplane("XY").box(70.0, 46.0, 0.7, centered=(True, True, False)).edges("|Z").fillet(6.0)
          .cut(cq.Workplane("XY").box(68.0, 44.0, 0.7, centered=(True, True, False)).edges("|Z").fillet(5.0)))
    p = p.cut(rk.translate((0, 2.0, LH - 0.6)))
    # przód: od środka ścieniony do 0,8 mm na pasek LED
    okno = zew.translate((0, 0, -0.8 * math.sqrt(2))).intersect(pudlo(-LED_SZER / 2, LED_SZER / 2, -KD, -42.0 * sy, 1.6, LH - 1.6))
    p = p.cut(okno)
    p = p.rotate((0, 0, 0), (1, 0, 0), POCHYL).translate((0, 0, KH))
    # otwory pionowo w układzie robota: wkręty pokrywy (łby z wierzchu), szyja (od środka), przewód Tiki
    for (x, y) in SLUPKI:
        zt = Z_POKR + y * TG
        p = p.cut(walec(1.7, 30.0, (x, y, KH - 10))).cut(walec(3.3, 10.0, (x, y, zt - 3.0)))
    for x in (-20.0, 20.0):
        p = p.cut(walec(1.7, 30.0, (x, SZ_Y, KH - 10)))
    p = p.cut(walec(4.0, 30.0, (0.0, SZ_Y + 7.0, KH - 10)))
    return p


# ---------------------------------------------------------------- 03 szyja (czerwona): Tiki 2 wsuwa się jak na kapsułę
def obrys_t2(z0, z1, odsun=0.0):
    pf, pt = T2_W / 2 - odsun, T2_WT / 2 - odsun
    y0, y1 = -T2_D / 2 + odsun, T2_D / 2 - odsun
    w = wielokat_xy([(-pf, y0), (pf, y0), (pt, y1), (-pt, y1)], z0, z1)
    return w.edges("|Z").fillet(max(T2_R - odsun, 0.5))


def szyja():
    """Niska szyja: od wąskiej podstawy (50 × 22) rozchyla się pod 45° do szyny głowy (66 × 27).
    Spód leży na pochyłej pokrywie, wierzch (szyna) poziomo. Stoi w SZ_Y."""
    z1 = Z_GLOWY
    zb = Z_POKR + SZ_Y * TG                       # wierzch pokrywy pod środkiem szyi
    z0 = zb - 4.0
    s = obrys_t2(z0, z1).faces(">Z").edges().chamfer(0.8)
    TW, TD = 25.0, 11.0
    for sx in (-1, 1):
        pts = [(sx * TW, zb - 0.01), (sx * (T2_W / 2 + 2), zb - 0.01), (sx * (T2_W / 2 + 2), zb + T2_W / 2 + 2 - TW)]
        s = s.cut(wielokat_xz(pts if sx > 0 else pts[::-1], -T2_D, T2_D))
        pts = [(sx * TD, zb - 0.01), (sx * (T2_D / 2 + 2), zb - 0.01), (sx * (T2_D / 2 + 2), zb + T2_D / 2 + 2 - TD)]
        s = s.cut(wielokat_yz(pts if sx > 0 else pts[::-1], -T2_W, T2_W))
    s = s.cut(pudlo(-T2_W, T2_W, -T2_D, T2_D, z0 - 1, zb - 0.01).cut(pudlo(-TW, TW, -TD, TD, z0 - 2, zb + 1)))
    s = s.union(ogon(0.0, z1 - 0.01, -T2_W / 2 + 2 + 1 + LUZ, T2_W / 2 - 3, 0.0))
    s = s.union(kula(0.9, (0.0, 0.0, z1 + OGON_H - 0.3)))
    # od spodu pusto (zostaje 3 mm pod ogonem), słupki śrub i kanał przewodów
    s = s.cut(cq.Workplane("XY").box(2 * TW - 4, 2 * TD - 4, z1 - 3.0 - z0 + 1, centered=(True, True, False)).edges("|Z").fillet(4.0).translate((0, 0, z0 - 1)))
    for x in (-20.0, 20.0):
        s = s.union(walec(3.5, z1 - 3.0 - z0, (x, 0.0, z0)))
        s = s.cut(walec(1.25, 9.0, (x, 0.0, zb - 1.5)))
    s = s.union(walec(4.6, z1 - 3.0 - z0, (0.0, 7.0, z0)).intersect(obrys_t2(z0, z1)))
    s = s.cut(walec(3.0, z1 - 4.0 - z0, (0.0, 7.0, z0 - 0.01))).cut(walec(2.6, 10.0, (0.0, 6.0, z1 - 6.1), "Y"))
    # spód po pochyłej pokrywie
    s = s.cut(wielokat_yz([(-60, zb - 60 * TG), (60, zb + 60 * TG), (60, zb - 30), (-60, zb - 30)], -T2_W, T2_W))
    return s.translate((0, SZ_Y, 0))


# ---------------------------------------------------------------- 04 noga: udo, cięgno, goleń (lewe i prawe lustrzane)
def kapsula(p1, r1, p2, r2, h, z0=0.0):
    """Zwężający się pręt: obwiednia dwóch kół (p1, r1) i (p2, r2) w XY, grubość h."""
    (x1, y1), (x2, y2) = p1, p2
    dx, dy = x2 - x1, y2 - y1
    d = math.hypot(dx, dy)
    ux, uy = dx / d, dy / d
    nx, ny = -uy, ux
    k = (r1 - r2) / d                       # styczne zewnętrzne dla różnych promieni
    c = math.sqrt(max(1 - k * k, 0.0))
    t1 = (k * ux + c * nx, k * uy + c * ny)
    t2 = (k * ux - c * nx, k * uy - c * ny)
    pts = [(x1 + r1 * t1[0], y1 + r1 * t1[1]), (x2 + r2 * t1[0], y2 + r2 * t1[1]),
           (x2 + r2 * t2[0], y2 + r2 * t2[1]), (x1 + r1 * t2[0], y1 + r1 * t2[1])]
    w = wielokat_xy(pts, z0, z0 + h)
    return w.union(walec(r1, h, (x1, y1, z0))).union(walec(r2, h, (x2, y2, z0)))


def noga4(kat):
    """Przeguby czworoboku dla kąta uda kat (°): K (kolano), Q (cięgno na goleni), W (oś koła), w układzie (v, w)."""
    a = math.radians(kat)
    K = (N4_UDO * math.cos(a), N4_UDO * math.sin(a))
    dx, dy = N4_P[0] - K[0], N4_P[1] - K[1]
    d = math.hypot(dx, dy)
    l = (N4_KQ ** 2 - N4_CIEGLO ** 2 + d * d) / (2 * d)
    h = math.sqrt(max(N4_KQ ** 2 - l * l, 0.0))
    ex, ey = dx / d, dy / d
    Q = (K[0] + l * ex - N4_GAL * h * ey, K[1] + l * ey + N4_GAL * h * ex)
    e1 = ((Q[0] - K[0]) / N4_KQ, (Q[1] - K[1]) / N4_KQ)
    e2 = (-e1[1], e1[0])
    W = (K[0] + N4_W[0] * e1[0] + N4_W[1] * e2[0], K[1] + N4_W[0] * e1[1] + N4_W[1] * e2[1])
    return K, Q, W


def ruch_czesci(kat):
    """Obrót (°) i przesunięcie (v, w) każdej części nogi względem jej położenia przy kącie uda 0."""
    K0, Q0, W0 = noga4(0.0)
    K, Q, W = noga4(kat)
    kat_c = lambda a, b: math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
    def sztywny(a0, b0, a1, b1):
        r = kat_c(a1, b1) - kat_c(a0, b0)
        c, s = math.cos(math.radians(r)), math.sin(math.radians(r))
        return r, (a1[0] - (c * a0[0] - s * a0[1]), a1[1] - (s * a0[0] + c * a0[1]))
    return {"udo": (kat, (0.0, 0.0)), "cieglo": sztywny(N4_P, Q0, N4_P, Q), "golen": sztywny(K0, Q0, K, Q)}


def os_tt():
    """Oś silnika TT na goleni (przy kącie 0): punkt W i kierunek od wału w stronę silnika (do kolana)."""
    K, Q, W = noga4(0.0)
    d = math.hypot(K[0] - W[0], K[1] - W[1])
    return W, ((K[0] - W[0]) / d, (K[1] - W[1]) / d)


def wzdluz(p, u, s, t):
    """Punkt p + s·u + t·(u obrócone o 90°)."""
    return (p[0] + s * u[0] - t * u[1], p[1] + s * u[1] + t * u[0])


def przegub(z0, h, p, leb):
    """Otwór M3 na śrubę-oś przegubu, z pogłębieniem na łeb (Ø6,6 × 2,6) od strony leb ('dol' = z0, 'gora' = z0+h)."""
    o = walec(1.65, h + 2, (p[0], p[1], z0 - 1))
    zl = z0 - 0.01 if leb == "dol" else z0 + h - 2.6
    return o.union(walec(3.3, 2.61, (p[0], p[1], zl)))


def udo():
    """Udo w układzie widoku z boku (X = v, Y = w, Z = od ścianki korpusu). Orczyk od strony korpusu (z = Z_UDO)."""
    K, Q, W = noga4(0.0)
    z0, h = Z_UDO, T_UDO
    u = kapsula((0, 0), 16.0, K, 7.5, h, z0)
    u = u.faces(">Z").edges().chamfer(0.8)
    # okno odciążające (wygląd ramy) między piastą a kolanem
    dl = math.hypot(*K)
    ux, uy = K[0] / dl, K[1] / dl
    u = u.cut(kapsula((ux * 21.0, uy * 21.0), 4.0, (ux * (dl - 13.0), uy * (dl - 13.0)), 2.6, h + 2, z0 - 1))
    # orczyk okrągły Ø24,5 (1,8 mm) i krzyżak (3,2 mm), środek orczyka Ø11
    u = u.cut(walec(12.25, 1.8, (0, 0, z0 - 0.01)))
    for k in (0, 90):
        u = u.cut(cq.Workplane("XY").box(6.4, 32.0, 3.2, centered=(True, True, False)).rotate((0, 0, 0), (0, 0, 1), k).translate((0, 0, z0 - 0.01)))
    u = u.cut(walec(5.5, 3.2, (0, 0, z0 - 0.01)))
    u = u.cut(walec(1.8, h + 2, (0, 0, z0 - 1))).cut(walec(3.75, 2.6, (0, 0, z0 + h - 2.6)))   # śruba orczyka, łeb od zewnątrz
    return u.cut(przegub(z0, h, K, "dol"))                                                     # kolano: łeb od strony korpusu


def cieglo():
    K, Q, W = noga4(0.0)
    z0, h = Z_UDO, T_UDO
    c = kapsula(N4_P, 6.5, Q, 6.0, h, z0).faces(">Z").edges().chamfer(0.8)
    c = c.cut(przegub(z0, h, N4_P, "gora"))          # P: łeb od zewnątrz, nakrętka w korpusie
    return c.cut(przegub(z0, h, Q, "dol"))           # Q: łeb od strony korpusu, nakrętka na goleni


def golen():
    """Goleń: płytka z rynną na silnik TT (otwarta od koła, puszka silnika pod osłoną), uszy przegubów K i Q.
    Druk płytką do stołu; osłona to most ok. 23 mm."""
    K, Q, W = noga4(0.0)
    W, u = os_tt()
    z0, h = Z_GOL, T_GOL
    zr = z0 + h + TT_T                              # krawędź rynny
    s0, s1 = -(TT_PRZOD + BUT_LUZ + BUT_SC), TT_DL - TT_PRZOD + BUT_LUZ + BUT_SC
    t = TT_W / 2 + BUT_LUZ + BUT_SC
    def prost(sa, sb, ta, z_a, z_b, r):
        pts = [wzdluz(W, u, sa, -ta), wzdluz(W, u, sb, -ta), wzdluz(W, u, sb, ta), wzdluz(W, u, sa, ta)]
        b = wielokat_xy(pts, z_a, z_b)
        return b.edges("|Z").fillet(r) if r else b
    rynna = prost(s0, s1, t, z0, zr, 6.0).faces(">Z").edges().chamfer(1.0)
    g = rynna
    # ucho kolana i ucho cięgna: od końca rynny przez K do Q
    koniec = wzdluz(W, u, s1 - 6.0, 0.0)
    g = g.union(kapsula(koniec, 11.0, K, 8.0, h, z0)).union(kapsula(K, 8.0, Q, 6.5, h, z0))
    g = g.union(kapsula(wzdluz(W, u, s1 - 6.0, 6.0), 6.0, Q, 6.5, h, z0))          # żebro: rama trójkąta
    # wnętrze rynny (przekładnia i silnik)
    g = g.cut(prost(s0 + BUT_SC, s1 - BUT_SC, t - BUT_SC, z0 + h, zr + 1, 2.0))
    # przewody silnika: wycięcie w ściance przy końcu silnika (w stronę kolana)
    g = g.cut(prost(s1 - BUT_SC - 1, s1 + 1, 4.0, z0 + h + 6.0, zr + 1, 0))
    # osłona puszki silnika od zewnątrz (poza obrysem koła R33): silnik wsuwa się pod nią wzdłuż goleni,
    # dlatego od strony koła nie ma ścianki, a w dnie jest szczelina na tylny czop wału
    pok = prost(s0, s1, t, zr - 0.01, zr + 2.0, 6.0).intersect(prost(TT_OSL, s1 + 5, t + 5, zr - 1, zr + 3, 0))
    g = g.union(pok.faces(">Z").edges().chamfer(0.8))
    g = g.cut(prost(s0 - 1, s0 + BUT_SC + 0.01, t - BUT_SC, z0 + h, zr + 1, 0))
    g = g.cut(kapsula(W, 4.5, wzdluz(W, u, s0 - 2.0, 0), 4.5, h + 2, z0 - 1))
    # odciążenie dna pod puszką silnika
    g = g.cut(prost(29.0, 44.0, 7.0, z0 - 1, z0 + h + 1, 3.0))
    # wał silnika i śruby M3 przez szczeliny ±4 mm (łby od strony uda, w pogłębieniu)
    g = g.cut(walec(4.5, h + 2, (W[0], W[1], z0 - 1)))
    for d in TT_OTW:
        for dz, r, hh in ((z0 - 1, 1.7, h + 2), (z0 - 0.01, 3.3, 2.61)):
            a, b = wzdluz(W, u, d - 4.0, 0), wzdluz(W, u, d + 4.0, 0)
            g = g.cut(kapsula(a, r, b, r, hh, dz))
    # przeguby: łby po stronie uda / cięgna, nakrętki z zewnątrz goleni
    for p in (K, Q):
        g = g.cut(walec(1.65, h + 2, (p[0], p[1], z0 - 1)))
    return g


def kat_dla_kola(w_cel):
    """Kąt uda (°), przy którym oś koła jest w_cel mm pod osią biodra (w < 0)."""
    a, b = N4_KAT
    for _ in range(60):
        m = (a + b) / 2
        if (noga4(m)[2][1] - w_cel) * (noga4(a)[2][1] - w_cel) <= 0:
            b = m
        else:
            a = m
    return (a + b) / 2


# pozy z firmware (tiki_nogi.ino): oś koła tyle mm pod biodrem
N4_POZY = {"wysoko": -86.0, "stoj": -76.0, "uklon": -60.0, "kucnij": -54.0, "parking": -49.0}


def pozy_nog():
    K0, Q0, W0 = noga4(0.0)
    p = {"_ref": {"K": K0, "Q": Q0, "W": W0}}
    for nazwa, w in N4_POZY.items():
        k = kat_dla_kola(w)
        p[nazwa] = {"kat_uda": k, "kat_firmware": -k, "W": noga4(k)[2], "ruch": ruch_czesci(k)}
    return p


def na_robota(wp, sx, ruch=None):
    """Część nogi z układu widoku z boku do układu robota: lewa (sx=+1) albo prawa (sx=-1, lustro), w danej pozie."""
    if ruch:
        r, (dv, dw) = ruch
        wp = wp.rotate((0, 0, 0), (0, 0, 1), r).translate((dv, dw, 0))
    wp = wp.rotate((0, 0, 0), (1, 1, 1), 120).translate((KW / 2, HIP_Y, HIP_Z))
    return wp if sx > 0 else wp.mirror("YZ")


def do_druku_nogi(wp, prawa=False):
    """Płasko na stole: strona od korpusu (najniższe z) do dołu; prawa = lustro lewej."""
    return wp.mirror("YZ") if prawa else wp


def udo_lewe(): return udo()
def udo_prawe(): return udo().mirror("YZ")
def cieglo_lewe(): return cieglo()
def cieglo_prawe(): return cieglo().mirror("YZ")
def golen_lewa(): return golen()
def golen_prawa(): return golen().mirror("YZ")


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


def g_ksztalt(b, rg, rd, faz, faz_p):
    b = b.edges("|Y and >Z").fillet(rg).edges("|Y and <Z").fillet(rd)
    return b.faces("<Y").edges().chamfer(faz_p).faces(">Y").edges().chamfer(faz)


def g_plyta_boku(sx):
    """Płyta pancerza na boku głowy: wystaje 1,4 mm, zaokrąglona, z fazką (druk bez podpór w obu połówkach)."""
    x0, x1 = (GW / 2 - 0.5, GW / 2 + 1.4) if sx > 0 else (-GW / 2 - 1.4, -GW / 2 + 0.5)
    p = pudlo(x0, x1, G_FAZ_P + 2.0, GD - G_FAZ - 2.0, 14.0, GH - 20.0).edges("|X").fillet(4.0)
    return p.faces(">X" if sx > 0 else "<X").edges().chamfer(0.9)


def g_bryla():
    b = g_ksztalt(cq.Workplane("XY").box(GW, GD, GH, centered=(True, False, False)), G_RG, G_RD, G_FAZ, G_FAZ_P)
    b = b.union(g_plyta_boku(1)).union(g_plyta_boku(-1))
    return b.cut(g_klin(0.0))


def g_klin(odsun):
    """Ścięcie górnej tylnej krawędzi głowy (płaszczyzna 45°), odsun > 0 dla wnętrza."""
    c = GD + GH - G_TYL - odsun * math.sqrt(2)
    return wielokat_yz([(c - GH - 5, GH + 5), (GD + 5, c - GD - 5), (GD + 5, GH + 5)], -GW, GW)


def g_wnetrze():
    # zaokrąglenia i fazki równoległe do zewnętrznych, więc narożniki mają pełną ściankę
    w = g_ksztalt(pudlo(-GW / 2 + G_SC, GW / 2 - G_SC, G_SC, GD - G_SC, G_PODLOGA, GH - G_SC),
                  G_RG - G_SC, max(G_RD - G_SC, 1.0), G_FAZ - 0.586 * G_SC, G_FAZ_P - 0.586 * G_SC)
    return w.cut(g_klin(G_SC))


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
        (cq.Workplane("XZ", origin=(0, SKORA, 0)).center(0, G_EZ).rect(AA_W + 2 * OKNO_ZAPAS, AA_H + 2 * OKNO_ZAPAS)   # fazka okna 45°
         .workplane(offset=SKORA + 0.01).rect(AA_W + 2 * OKNO_ZAPAS + 2 * SKORA + 0.02, AA_H + 2 * OKNO_ZAPAS + 2 * SKORA + 0.02).loft()),
        pudlo(szk_x0 - 0.2, szk_x1 + 0.2, SKORA, G_SC + 0.6, szk_z0 - 0.2, szk_z1 + 0.2),
        walec(1.0, Y_PCB, (mx, -1, mz), "Y"),
        walec(1.6, 10.0, (dx, -1, dz), "Y"),
        pudlo(GW / 2 - G_SC - 1, GW / 2 + 3, Y_PCB - 4.2, Y_PCB + 0.6, P_ZC - 1.2 - 0.5, P_ZC + 9.8 + 0.5),   # USB-C pieska z prawej
        pudlo(GW / 2 - 0.3, GW / 2 + 3, Y_PCB - 6.2, Y_PCB + 2.6, P_ZC - 3.7, P_ZC + 12.3).edges("|X").fillet(1.5),  # wtyczka w płycie boku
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
    # tuleje wkrętów M2 × 8 od tyłu: łeb siedzi 3 mm za podziałem, dostęp przez kanał w tulei
    zew = g_bryla()
    for (x, z) in G_SLUPKI:
        g = g.union(walec(3.2, GD - G_PODZIAL, (x, G_PODZIAL, z), "Y").intersect(zew))
        g = g.cut(walec(1.15, 4.0, (x, G_PODZIAL - 0.5, z), "Y")).cut(walec(2.3, GD, (x, G_PODZIAL + 3.0, z), "Y"))
    g = g.cut(walec(2.6, 10.0, (0.0, 31.0, -1.0)))                            # przewód do robota (UART + GND) w dnie, za szyją
    g = g.cut(ogon(LUZ, -0.01, -GW / 2 + 16.5, GW / 2 + 1, 13.5))
    return g


def kolpak():
    """Kołpak na żółtą felgę TT: dysk z łopatkami turbiny i otworem na śrubę koła. Druk płaskim spodem do stołu."""
    R, H = KOLPAK_R, 2.0
    k = walec(R, H, (0, 0, 0)).faces(">Z").edges().chamfer(0.8)
    k = k.union(walec(R - 3.0, 1.2, (0, 0, H - 0.01)).faces(">Z").edges().chamfer(0.6))
    for i in range(8):                                     # skośne szczeliny jak łopatki
        sz = cq.Workplane("XY").box(11.0, 2.2, 10.0).translate((R - 8.5, 0, 0)).rotate((0, 0, 0), (0, 0, 1), 18)
        k = k.cut(sz.rotate((0, 0, 0), (0, 0, 1), i * 45.0))
    k = k.union(walec(7.0, H + 2.4, (0, 0, 0)).faces(">Z").edges().chamfer(1.0))
    k = k.cut(walec(3.2, 10.0, (0, 0, -1)))
    return k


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
        wp = wp.rotate((0, 0, 0), (1, 0, 0), -POCHYL).rotate((0, 0, 0), (1, 0, 0), 180)   # wierzch płasko na stole
    elif nazwa in ("03_szyja",):
        wp = wp.rotate((0, 0, 0), (1, 0, 0), -90)          # na plecach: spód jest pochyły, szyna z fazkami 45°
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
    ("04_udo_lewe", udo_lewe),
    ("04_udo_prawe", udo_prawe),
    ("05_cieglo_lewe", cieglo_lewe),
    ("05_cieglo_prawe", cieglo_prawe),
    ("06_golen_lewa", golen_lewa),
    ("06_golen_prawa", golen_prawa),
    ("07_probka_serwa", probka_serwa),
    ("10_glowa_przod", glowa_przod),
    ("11_glowa_plecy", glowa_plecy),
    ("13_probka_okna", probka_okna),
    ("14_klawisz_mow", klawisz),
    ("15_kolpak", kolpak),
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
    import json
    with open(os.path.join(TU, "zlozenie", "noga_pozy.json"), "w") as f:
        json.dump(pozy_nog(), f, indent=1)
