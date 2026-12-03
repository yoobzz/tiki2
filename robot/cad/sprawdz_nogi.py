# Sprawdzenie nogi na bryłach z CAD: kolizje w całym zakresie ruchu (lewa strona, prawa to lustro),
# dojście śrubokrętem do wkrętów uszu serwa. Uruchom: python sprawdz_nogi.py  (wynik: KOLIZJE: 0)
import os, sys, math, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cadquery as cq
import robot as R

def vol(a, b):
    try:
        x = a.intersect(b)
        return sum(s.Volume() for s in x.solids().vals())
    except Exception as e:
        return float("nan")

kor = R.korpus()
U, C, G = R.udo(), R.cieglo(), R.golen()
W0, u = R.os_tt()
ang = math.degrees(math.atan2(u[1], u[0]))
zt = R.Z_GOL + R.T_GOL
tt = (R.pudlo(-R.TT_PRZOD, 36.5, -R.TT_W / 2, R.TT_W / 2, zt, zt + R.TT_T)
      .union(R.walec(9.8, 22.0, (36.5, 0, zt + R.TT_T / 2), "X"))
      .rotate((0, 0, 0), (0, 0, 1), ang).translate((W0[0], W0[1], 0)))
kolo = R.walec(33.0, 26.0, (W0[0], W0[1], R.Z_KOLA - 13.0))
K0, Q0, _ = R.noga4(0.0)
nakretki = R.walec(3.3, 4.0, (K0[0], K0[1], R.Z_GOL + R.T_GOL)).union(R.walec(3.3, 4.0, (Q0[0], Q0[1], R.Z_GOL + R.T_GOL)))
G_all = G.union(tt).union(nakretki)
# serwo wystające z korpusu (góra 7,5 mm i uszy 2,5 mm) w układzie widoku z boku
sv = (R.pudlo(-R.SV_W / 2, R.SV_W / 2, R.SV_ZC - R.SV_L / 2 - R.HIP_Z, R.SV_ZC + R.SV_L / 2 - R.HIP_Z, 0, 7.5)
      .union(R.pudlo(-R.SV_W / 2, R.SV_W / 2, R.SV_ZC - 27 - R.HIP_Z, R.SV_ZC + 27 - R.HIP_Z, 0, 2.5)))
sv_w = sv.rotate((0, 0, 0), (1, 1, 1), 120).translate((R.KW / 2, R.HIP_Y, R.HIP_Z))
kor_sv = kor.union(sv_w)
th0, th1 = R.N4_KAT
wyniki = []
for i in range(9):
    kat = th0 + (th1 - th0) * i / 8
    ruch = R.ruch_czesci(kat)
    u_ = R.na_robota(U, 1, ruch["udo"]); c_ = R.na_robota(C, 1, ruch["cieglo"]); g_ = R.na_robota(G_all, 1, ruch["golen"])
    k_ = R.na_robota(kolo, 1, ruch["golen"])
    w = {"kat": round(kat, 1),
         "udo-cieglo": vol(u_, c_), "udo-golen": vol(u_, g_), "cieglo-golen": vol(c_, g_),
         "korpus-udo": vol(kor_sv, u_), "korpus-cieglo": vol(kor_sv, c_), "korpus-golen": vol(kor_sv, g_), "korpus-kolo": vol(kor_sv, k_),
         "kolo-golen": vol(k_, g_)}
    bb = g_.val().BoundingBox(); bk = k_.val().BoundingBox()
    w["golen_nad_ziemia"] = round(bb.zmin - (bk.zmin + 0.5), 1)
    wyniki.append(w)
    print(json.dumps({k: (round(v, 2) if isinstance(v, float) else v) for k, v in w.items()}), flush=True)
zle = [w for w in wyniki if any(isinstance(v, float) and k != "kat" and k != "golen_nad_ziemia" and (v != v or v > 0.01) for k, v in w.items())]
print("KOLIZJE:", len(zle))
# dojście śrubokrętem do wkrętów uszu serwa (wzdłuż X, od ucha na zewnątrz): nic z korpusu nie może zasłaniać
dojscie = 0.0
for dz in (-R.SV_OTW_L / 2, R.SV_OTW_L / 2):
    for dy in (-R.SV_OTW_W / 2, R.SV_OTW_W / 2):
        sr = R.walec(2.8, 40.0, (R.KW / 2 + 2.6, R.HIP_Y + dy, R.SV_ZC + dz), "X")
        dojscie += vol(kor, sr)
print("WKRETY_USZU_ZASLONIETE_MM3:", round(dojscie, 2))
# odstęp tulejki P od łbów wkrętów (widok z boku)
P = R.N4_P
print("P_DO_WKRETU_MM:", round(min(math.hypot(P[0] - dy, P[1] - (R.SV_ZC + R.SV_OTW_L / 2 - R.HIP_Z)) for dy in (-5, 5)), 2))
