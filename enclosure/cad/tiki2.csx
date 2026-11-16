// Tiki 2: płaska forma ze spotu po zmianie głośnika i ekranu (16.11).
// Na podstawie anim.csx. Zmiany względem wydrukowanej wersji:
//  - głośnik KS36 (Ø36,1 × 4,6) zamiast skrzynki 40×43×19, więc bryła ma 27 mm grubości zamiast 46;
//  - ekran 2,4″ (płytka C3 49×65): panel wyjęty z ramki i wklejony szkłem w kieszeń przedniej ścianki
//    (okno w ściance, bez czarnej ramki); płytka C3 leży tuż za nim jak w module, taśma owija jej dolną krawędź;
//  - klawisz MÓW na lewym boku na wysokości ekranu; mikroprzełącznik w kołysce na plecach;
//  - świecąca kreska nad komorami bez szczeliny: od środka ścianka ma tylko 0,6 mm (biały PETG prześwituje);
//    tak samo lampka z tyłu;
//  - bez kamery; kapsuła węższa (nowe 7 sztuk).
// Uruchamianie (MCP rhino):
//   #load "<repo>/enclosure/cad/tiki2.csx"
//   output.AppendLine(Buduj(true));      // true = STL do robot/druk_tiki2/
// Pracuje TYLKO na dokumencie oznaczonym tiki=tiki2. Osie: X prawo, Y w tył, Z w górę.
// SPRAWDŹ = wymiar przyjęty, niezmierzony.
#load "narzedzia.csx"   // jeśli Rhino nie znajdzie: pełna ścieżka do enclosure/cad/narzedzia.csx
using System.Drawing;
using System.IO;

// ---------- wymiary (mm) ----------
const double W = 66, D = 27, SC = 2;
const double R_KRAWEDZ = 6, R_GORA = 18, R_DOL = 12;
const double W_TYL = 62;
const double Z_POD = 34;                            // podział kapsuła / głowa
const double PODLOGA = 4;
const double ZB0 = Z_POD + PODLOGA + 2.5;          // dolna krawędź płytki pieska
const double H = ZB0 + 86 + 0.5 + SC;              // ok. 129
const double Y_PODZIAL = D - R_KRAWEDZ, Y_TYL = D - SC;
const double LUZ = 0.25, ROWEK = 1.0;
// płytka pieska: przód (bateria 5 mm) za płytką ekranu, za nią głośnik
const double Y_PCB = 16.2, PCB = 1.6;
const double OTW1_U = -2, OTW1_V = 83, OTW2_U = 0.5, OTW2_V = 7.5;
// głośnik KS36 (zmierzony): membraną do pleców
const double GLOS_R = 18.05, GLOS_T = 4.6;
// ekran: panel 2,4″ wklejony w kieszeń ścianki, płytka C3 za nim
const double PANEL_W = 43.1, PANEL_H = 60.26, PANEL_T = 3.5;           // szerokość zmierzona; długość i grubość SPRAWDŹ (standard 2,4″)
const double AA_W = 36.72, AA_H = 48.96, AA_GORA = 3.3;               // pole obrazu i odstęp od górnej krawędzi szkła – SPRAWDŹ (próbka 03)
const double OKNO_ZAPAS = 0.4;                                        // okno większe od obrazu o tyle z każdej strony
const double SKORA = 1.4;                                             // ścianka przed szkłem (kieszeń 0,6)
const double PL_W = 49.0, PL_H = 65.0, PL_LEWY = 4.6, PL_GORNY = 5.8; // płytka C3 i jej brzegi poza panelem (lewy, górny)
const double MODUL_T = 9.0;                                           // panel + płytka C3 z USB-C
const double PL_Z1 = 121.6;                                           // górna krawędź płytki C3 (lewy górny róg mieści się w zaokrągleniu)
// klawisz MÓW na lewym boku
const double MOW_Y = 14, MOW_Z = 86, KLAW_D = 6, KLAW_H = 16;
// kapsuła: 4 komory, klapki w kształcie łuku
double[] KX = { -21.9, -7.3, 7.3, 21.9 };
const double KOM_W = 13.4, DRZ_W = 12.4, DRZ_Z0 = 3.5, DRZ_Z1 = 27.7, DRZ_T = 2;
const double ZAW_Y = 1.8, ZAW_Z = 5.0;
const double OGON_Y = D / 2, OGON_DOL = 9, OGON_GORA = 14, OGON_H = 2.5;
// słupki pleców (śruby M2×6) tam, gdzie płytka pieska jest wąska: {x, z, początek słupka y, wewnętrzna krawędź x}
// dół: przed słupkiem tylko pasek LED (y ≤ 4,5); góra: nad szyną płytki pieska, obok diod lampki (x ≤ 24,5), za płytką C3 (y ≥ 11)
double[][] SLUPKI = { new[] { -26.0, 47.0, 5.0, 23.5 }, new[] { 26.0, 47.0, 5.0, 23.5 }, new[] { -26.0, 120.1, 11.0, 24.6 }, new[] { 26.0, 120.1, 11.0, 24.6 } };
// świecąca kreska nad komorami: pasek WS2812 96/m (5 diod, 52 mm) na wewnętrznej stronie przodu
const double LIN_Z0 = 41.5, LIN_Z1 = 45.0, LIN_Y = 10, CIENKO = 0.6;
const double PASEK_Z0 = 38.3, PASEK_Z1 = 48.3;
// mikrofon i dioda stanu
const double MIKRO_X = 25.0, DIODA_X = 26.8;

double PL_X0 => -PANEL_W / 2 - PL_LEWY;
double PL_X1 => PL_X0 + PL_W;
double PL_Z0 => PL_Z1 - PL_H;
double PAN_Z1 => PL_Z1 - PL_GORNY;
double PAN_Z0 => PAN_Z1 - PANEL_H;
double AA_Z1 => PAN_Z1 - AA_GORA;
double AA_Z0 => AA_Z1 - AA_H;
double EZ => (AA_Z0 + AA_Z1) / 2;
double TYL_PCB => Y_PCB + PCB;
double GZ => ZB0 + 31.5;                            // środek głośnika
double MIKRO_Z => ZB0 + 16;
double Y_GLOS => Y_TYL - GLOS_T;                    // przód głośnika

Curve ProstokatYZ(double y0, double y1, double z0, double z1, double r) =>
    Prostokat(y0, y1, z0, z1, new[] { r, r, r, r }, (a, b) => new Point3d(0, a, b));

var PAMIEC = new Dictionary<string, Brep>();
Brep Bryla(double odsun, double yOd, double yDo, double zOd, double zDo)
{
    string klucz = $"{odsun}|{yOd}|{yDo}|{zOd}|{zDo}";
    if (PAMIEC.TryGetValue(klucz, out var gotowa)) return gotowa?.DuplicateBrep();
    var wynik = BrylaLicz(odsun, yOd, yDo, zOd, zDo);
    PAMIEC[klucz] = wynik;
    return wynik?.DuplicateBrep();
}

Brep BrylaLicz(double odsun, double yOd, double yDo, double zOd, double zDo)
{
    if (!(zOd <= 0 && zDo >= H)) { var pelna = Bryla(odsun, yOd, yDo, -1, H + 1); return pelna == null ? null : Przetnij(pelna, Pudlo(-W, W, yOd - 1, yDo + 1, zOd <= 0 ? -1 : zOd, zDo >= H ? H + 1 : zDo)); }
    double rk = Math.Max(R_KRAWEDZ - odsun, 0.5);
    double pf = W / 2 - odsun, pt = W_TYL / 2 - odsun;
    var trapez = new Polyline(new[] { new Point3d(-pf, odsun, 0), new Point3d(pf, odsun, 0), new Point3d(pt, D - odsun, 0), new Point3d(-pt, D - odsun, 0), new Point3d(-pf, odsun, 0) }).ToPolylineCurve();
    var a = Wyciagnij(Curve.CreateFilletCornersCurve(trapez, rk, 0.001, 0.001) ?? trapez, 2, -1, H + 1);
    var b = Wyciagnij(ProstokatXZ(-W / 2 + odsun, W / 2 - odsun, odsun, H - odsun, R_DOL - odsun, R_GORA - odsun), 1, yOd, yDo);
    var c = Wyciagnij(ProstokatYZ(odsun, D - odsun, odsun, H - odsun, rk), 0, -W, W);
    var ab = Przetnij(a, b);
    var abc = Przetnij(ab, c);
    if (abc == null) return null;
    if (zOd <= 0 && zDo >= H) return abc;
    return Przetnij(abc, Pudlo(-W, W, yOd - 1, yDo + 1, zOd <= 0 ? -1 : zOd, zDo >= H ? H + 1 : zDo));
}

// zewnętrzna połowa szerokości bryły na głębokości y (rzut z góry: trapez)
double PolSzer(double y) => W / 2 - (W - W_TYL) / 2 * y / D;

Brep Rowek(double z0, double z1)
{
    var pas = Przetnij(Bryla(0, -1, D + 1, z0, z1), Pudlo(-W, W, -2, D + 2, z0, z1));
    var srodek = Bryla(ROWEK, -1, D + 1, z0 - 1, z1 + 1);
    if (srodek == null) { ZROBIONE.Add("BŁĄD rowka – pominięty"); return null; }
    return Odejmij(pas, new[] { srodek });
}

Curve Luk(double x, double polW, double z0, double z1)
{
    var pts = new List<Point3d> { new Point3d(x - polW, 0, z0), new Point3d(x + polW, 0, z0) };
    double zc = z1 - polW;
    for (int k = 0; k <= 12; k++) { double t = k * Math.PI / 12; pts.Add(new Point3d(x + polW * Math.Cos(t), 0, zc + polW * Math.Sin(t))); }
    pts.Add(new Point3d(x - polW, 0, z0));
    return new PolylineCurve(pts);
}

Brep Ogon(double poszerz, double z0, double x0, double x1)
{
    double d = OGON_DOL / 2 + poszerz, g = OGON_GORA / 2 + poszerz;
    var pts = new[] { new Point3d(0, OGON_Y - d, z0), new Point3d(0, OGON_Y + d, z0), new Point3d(0, OGON_Y + g, z0 + OGON_H + poszerz), new Point3d(0, OGON_Y - g, z0 + OGON_H + poszerz), new Point3d(0, OGON_Y - d, z0) };
    return Wyciagnij(new PolylineCurve(pts), 0, x0, x1);
}

// ---------- elektronika (odniesienie) ----------
Brep PlytkaPieska()
{
    double[,] o = { { -17, 86 }, { 17, 86 }, { 17, 77 }, { 28, 77 }, { 28, 55 }, { 18, 55 }, { 18, 33 }, { 28, 33 }, { 28, 10 }, { 18, 10 }, { 18, 0 },
                    { -18, 0 }, { -18, 10 }, { -28, 10 }, { -28, 33 }, { -18, 33 }, { -18, 55 }, { -28, 55 }, { -28, 77 }, { -17, 77 }, { -17, 86 } };
    var pts = new List<Point3d>();
    for (int i = 0; i < o.GetLength(0); i++) pts.Add(new Point3d(o[i, 0], Y_PCB, ZB0 + o[i, 1]));
    var b = Wyciagnij(new PolylineCurve(pts), 1, Y_PCB, TYL_PCB);
    var ciecia = new List<Brep> { Pudlo(-13, 13, Y_PCB - 1, TYL_PCB + 1, ZB0 + 9.5, ZB0 + 53.5) };
    foreach (var (u, v) in new[] { (OTW1_U, OTW1_V), (OTW2_U, OTW2_V) })
        ciecia.Add(Walec(new Point3d(u, Y_PCB - 1, ZB0 + v), Vector3d.YAxis, 1.2, PCB + 2));
    return Odejmij(b, ciecia);
}

// mikroprzełącznik 6×6×5 leży poziomo, popychacz w lewo (do klawisza)
double XW_KLAW => -(PolSzer(MOW_Y + KLAW_D / 2 + 1.2) - SC) + 0.15;   // wewnętrzna płaszczyzna ścianki pod kołnierzem (bok jest skośny)
double MIKRO_TIP => XW_KLAW + 1.0 + 0.6 + 0.05;                        // czubek popychacza = koniec trzpienia klawisza
double MIKRO_BAZA => MIKRO_TIP + 1.5;                          // od tej płaszczyzny korpus 3,5 mm
double KOLYSKA_X => MIKRO_BAZA + 3.5;                          // oparcie korpusu

void Elektronika()
{
    Dodaj(PlytkaPieska(), "płytka pieska 小星VQ2", "elektronika", Color.FromArgb(58, 125, 68));
    Dodaj(Pudlo(-29, -3.5, Y_PCB - 3.2, Y_PCB, ZB0 + 57, ZB0 + 75), "moduł ESP32-S3 (antena po lewej)", "elektronika", Color.Silver);
    Dodaj(Pudlo(-0.2, 8.8, Y_PCB - 3.2, Y_PCB, ZB0 + 79, ZB0 + 86.5), "gniazdo USB-C pieska", "elektronika", Color.Gray);
    Dodaj(Pudlo(18, 28, Y_PCB - 4, Y_PCB, ZB0 + 10, ZB0 + 22), "mikrofon", "elektronika", Color.FromArgb(30, 30, 30));
    Dodaj(Pudlo(22, 27, Y_PCB - 1.6, Y_PCB, ZB0 + 26.5, ZB0 + 31.5), "dioda stanu GPIO48", "elektronika", Color.White);
    foreach (var u in new[] { -15.0, -7.0, 14.0 })
        Dodaj(Walec(new Point3d(u, Y_PCB, ZB0 + 1.5), -Vector3d.YAxis, 3.15, 7.7), "kondensator 220 µF", "elektronika", Color.LightGray);
    foreach (var u in new[] { -18.5, 18.5 })
        foreach (var v in new[] { 35.0, 46.0 })
            Dodaj(Pudlo(u - 1.3, u + 1.3, Y_PCB - 2.5, Y_PCB, ZB0 + v, ZB0 + v + 7.6), "złącze serwa (piny przycięte)", "elektronika", Color.Gold);
    Dodaj(Pudlo(-12.5, 12.5, Y_PCB - 5, Y_PCB, ZB0 + 10.5, ZB0 + 52.5), "bateria płaska (zakładana 25×42×5) – SPRAWDŹ", "elektronika", Color.FromArgb(200, 200, 210));
    Dodaj(Walec(new Point3d(0, Y_GLOS, GZ), Vector3d.YAxis, GLOS_R, GLOS_T), "głośnik KS36 Ø36×4,6 (membraną do pleców)", "elektronika", Color.FromArgb(25, 25, 25));
    foreach (var u in new[] { -20.0, 22.0 })
        Dodaj(Pudlo(u - 2.5, u + 2.5, TYL_PCB, TYL_PCB + 1.6, ZB0 + 74.5, ZB0 + 79.5), "dioda lampki WS2812", "elektronika", Color.White);
    Dodaj(Pudlo(-PANEL_W / 2, PANEL_W / 2, SKORA, SKORA + PANEL_T, PAN_Z0, PAN_Z1), "panel 2,4″ (szkło wklejone w kieszeń)", "elektronika", Color.FromArgb(15, 15, 25));
    Dodaj(Pudlo(-AA_W / 2, AA_W / 2, SKORA - 0.01, SKORA + 0.2, AA_Z0, AA_Z1), "pole obrazu 36,72×48,96", "elektronika", Color.FromArgb(70, 90, 160));
    Dodaj(Pudlo(PL_X0, PL_X1, SKORA + PANEL_T + 0.2, SKORA + MODUL_T, PL_Z0, PL_Z1), "płytka ekranu ESP32-C3 49×65 (za panelem, taśma na dolnej krawędzi)", "elektronika", Color.FromArgb(30, 50, 110));
    Dodaj(Pudlo(-26, 26, SC, SC + 2.5, PASEK_Z0, PASEK_Z1), "pasek LED WS2812 96/m, 5 diod = 52 mm, diodami do przodu (przewody do złącza serwa 4, lutowane od tyłu płytki)", "elektronika", Color.FromArgb(240, 240, 240));
    Dodaj(Pudlo(MIKRO_BAZA, KOLYSKA_X, MOW_Y - 3, MOW_Y + 3, MOW_Z - 3, MOW_Z + 3), "mikroprzełącznik MÓW 6×6×5", "elektronika", Color.FromArgb(30, 30, 30));
    Dodaj(Walec(new Point3d(MIKRO_BAZA, MOW_Y, MOW_Z), -Vector3d.XAxis, 1.75, 1.5), "popychacz mikroprzełącznika", "elektronika", Color.FromArgb(60, 60, 60));
}

// płytka C3: pionowe prowadnice przy czterech rogach z ząbkami 0,4 (zatrzask); poziome tylko u góry (u dołu panel wystaje poniżej płytki)
List<Brep> Prowadnice(Func<Brep, Brep> przytnij)
{
    var w = new List<Brep>();
    double lz = 0.4, yb = SKORA + MODUL_T + 0.4;
    foreach (var sx in new[] { -1, 1 })
        foreach (var sz in new[] { -1, 1 })
        {
            double xk = sx < 0 ? PL_X0 - lz : PL_X1 + lz, zk = sz > 0 ? PL_Z1 + lz : PL_Z0 - lz;
            w.Add(przytnij(Pudlo(xk, xk + sx * 1.2, SC - 0.5, yb, zk, zk - sz * 9)));
            if (sz > 0) w.Add(przytnij(Pudlo(xk + sx * 1.2, xk - sx * 9, SC - 0.5, yb, zk, zk + sz * 1.2)));
            w.Add(Pudlo(xk, xk - sx * 0.4, yb - 0.4, yb, zk - sz * 1.5, zk - sz * 7));
        }
    return w;
}

// ---------- głowa: przód (druk przodem na stole, bez podpór) ----------
Brep GlowaPrzod()
{
    double zp = Z_POD + PODLOGA;
    var zew = Bryla(0, -0.01, Y_PODZIAL, Z_POD, H + 1);
    var wew = Przetnij(Bryla(SC, SC, D + 5, 0, H + 1), Pudlo(-W, W, -1, D + 6, zp, H + 1));
    var skorupa = Odejmij(zew, new[] { wew });
    double yk = Y_TYL - 0.2;
    var wnetrze = Polacz(new[] { Przetnij(Bryla(SC - 0.6, SC - 0.6, Y_PODZIAL, 0, H + 1), Pudlo(-W, W, -1, D, zp - 0.6, H + 1)),
                                 Przetnij(Bryla(SC, Y_PODZIAL - 0.05, yk, 0, H + 1), Pudlo(-W, W, -1, D, zp, H + 1)) });
    Func<Brep, Brep> wSrodku = b => { var w = Brep.CreateBooleanIntersection(b, wnetrze, 0.01); return w != null && w.Length > 0 ? w.OrderByDescending(x => x.GetVolume()).First() : b; };

    var dodatki = new List<Brep>();
    dodatki.AddRange(Prowadnice(wSrodku));
    dodatki.Add(Walec(new Point3d(OTW1_U, SC - 0.5, ZB0 + OTW1_V), Vector3d.YAxis, 1.8, Y_PCB - SC + 0.5));
    // dolna krawędź płytki pieska: między ząbkami z przodu a listwą z tyłu
    // (16.11) przy druku przodem na stole były to półki 5,5 mm w powietrzu: ząbki mają teraz skos 45° od przodu,
    // a pod listwą klin 45° do 0,2 mm pod krawędzią płytki (omija kondensatory: przy Y_PCB ma 38,55 < 38,85)
    double zg = ZB0 + 2.5, z0 = zp - 0.5, yz = Y_PCB - 0.15;
    Brep KlinYZ(double x0, double x1, params (double y, double z)[] p) =>
        Wyciagnij(new PolylineCurve(p.Concat(new[] { p[0] }).Select(q => new Point3d(0, q.y, q.z))), 0, x0, x1);
    dodatki.Add(KlinYZ(-3.4, 3.4, (yz, z0), (yz, zg), (yz - (zg - z0), z0)));
    dodatki.Add(KlinYZ(5.5, 9.5, (yz, z0), (yz, zg), (yz - (zg - z0), z0)));
    dodatki.Add(Pudlo(-16, 16, TYL_PCB + 0.15, TYL_PCB + 3, z0, zg));
    double ys = TYL_PCB + 0.15, zs = ZB0 - 0.2;
    dodatki.Add(KlinYZ(-16, 16, (ys, z0), (ys, zs), (ys - (zs - z0), z0)));
    // słupki pleców: pryzmaty przy bocznych ściankach, ze skosem 45° od przodu (druk bez podpór)
    foreach (var s in SLUPKI)
    {
        double sg = Math.Sign(s[0]), xs = 30.8, xw = s[3], ys0 = s[2];
        var pts = new[] { new Point3d(sg * xs, ys0, 0), new Point3d(sg * xs, yk, 0), new Point3d(sg * xw, yk, 0), new Point3d(sg * xw, ys0 + (xs - xw), 0), new Point3d(sg * xs, ys0, 0) };
        dodatki.Add(wSrodku(Wyciagnij(new PolylineCurve(pts), 2, s[1] - 2.5, s[1] + 2.5)));
    }
    // tulejka światłowodu i rurka mikrofonu
    dodatki.Add(Walec(new Point3d(DIODA_X, SC - 0.5, ZB0 + 29), Vector3d.YAxis, 2.3, 7.5));
    dodatki.Add(Walec(new Point3d(MIKRO_X, SC - 0.5, MIKRO_Z - 2.5), Vector3d.YAxis, 1.8, Y_PCB - 4.4 - SC + 0.5));
    skorupa = Polacz(new[] { skorupa }.Concat(dodatki));

    double xs0 = -PolSzer(MOW_Y);
    var ciecia = new List<Brep>
    {
        // okno ekranu (obraz + zapas) i kieszeń szkła od środka (u dołu 1,2 zapasu na długość panelu)
        Wyciagnij(ProstokatXZ(-AA_W / 2 - OKNO_ZAPAS, AA_W / 2 + OKNO_ZAPAS, AA_Z0 - OKNO_ZAPAS, AA_Z1 + OKNO_ZAPAS, 1.2, 1.2), 1, -1, SC + 1),
        Pudlo(-PANEL_W / 2 - 0.2, PANEL_W / 2 + 0.2, SKORA, SC + 0.6, PAN_Z0 - 1.2, PAN_Z1 + 0.3),
        Walec(new Point3d(DIODA_X, -1, ZB0 + 29), Vector3d.YAxis, 1.6, 10),
        Walec(new Point3d(MIKRO_X, -1, MIKRO_Z - 2.5), Vector3d.YAxis, 1.0, Y_PCB),
        Walec(new Point3d(MIKRO_X, Y_PCB - 6.5, MIKRO_Z - 2.5), Vector3d.YAxis, 1.6, 3),     // poszerzenie przed mikrofonem
        Pudlo(-1.2, 9.8, Y_PCB - 4.2, Y_PCB + 0.6, H - SC - 1, H + 2),                       // USB-C pieska u góry
        // klawisz MÓW: otwór w lewym boku
        Pudlo(xs0 - 3, xs0 + SC + 0.5, MOW_Y - KLAW_D / 2 - LUZ, MOW_Y + KLAW_D / 2 + LUZ, MOW_Z - KLAW_H / 2 - LUZ, MOW_Z + KLAW_H / 2 + LUZ),
        Polacz(new[] { Ogon(LUZ, Z_POD - 0.01, -W / 2 + SC + 1, W / 2 + 1),
                       Walec(new Point3d(0, OGON_Y, Z_POD + OGON_H + LUZ - 0.2), Vector3d.ZAxis, 1.2, 1.4) }),
        Rowek(Z_POD, Z_POD + ROWEK),
    };
    ciecia.Add(Walec(new Point3d(OTW1_U, Y_PCB - 6, ZB0 + OTW1_V), Vector3d.YAxis, 0.8, 7));
    // świecąca kreska: ścianka ścieniona od środka do 0,6 mm (przód i zawinięcie na boki)
    var pas = Bryla(CIENKO, -1, LIN_Y, LIN_Z0, LIN_Z1);
    ciecia.Add(pas == null ? null : Odejmij(pas, new[] { Bryla(SC + 0.05, -5, D + 5, LIN_Z0 - 1, LIN_Z1 + 1) }));
    foreach (var s in SLUPKI)
        ciecia.Add(Walec(new Point3d(s[0], yk - 8, s[1]), Vector3d.YAxis, 0.85, 9));
    return OdejmijPoKolei(skorupa, ciecia, "głowa przód");
}

// ---------- głowa: plecy (druk plecami na stole) ----------
Brep GlowaTyl()
{
    double zp = Z_POD + PODLOGA;
    var zew = Bryla(0, Y_PODZIAL, D + 0.01, Z_POD, H + 1);
    var wew = Przetnij(Bryla(SC, -5, Y_TYL, 0, H + 1), Pudlo(-W, W, -6, D, zp, H + 1));
    var plecy = Odejmij(zew, new[] { wew });
    // pierścień głośnika (z przerwą na kabelki) i kołyska mikroprzełącznika MÓW
    var pierscien = Odejmij(Walec(new Point3d(0, Y_GLOS + 1.2, GZ), Vector3d.YAxis, GLOS_R + 1.4, Y_TYL - Y_GLOS - 1.2 + 0.5),
        new[] { Walec(new Point3d(0, Y_GLOS, GZ), Vector3d.YAxis, GLOS_R + 0.25, GLOS_T + 2), Pudlo(6, 17, Y_GLOS, Y_TYL + 0.1, GZ + 10, GZ + 22) });
    double kx0 = MIKRO_BAZA - 0.3, kx1 = KOLYSKA_X + 2.2;
    var kolyska = Odejmij(Pudlo(kx0 + 0.3, kx1, MOW_Y - 3.3, Y_TYL + 0.5, MOW_Z - 5, MOW_Z + 5),
        new[] { Pudlo(kx0 - 1, KOLYSKA_X + 0.1, MOW_Y - 4, MOW_Y + 3.2, MOW_Z - 3.15, MOW_Z + 3.15) });
    var tyl = Polacz(new[] { plecy, pierscien, kolyska });
    var ciecia = new List<Brep> { Pudlo(-24.2, 24.2, Y_TYL - 1, D - CIENKO, ZB0 + 73.3, ZB0 + 80.7), Rowek(Z_POD, Z_POD + ROWEK) };
    // kratka głośnika: siatka sześciokątna w kole r 13,5
    for (int rz = -4; rz <= 4; rz++)
        for (int k = -4; k <= 4; k++)
        {
            double x = k * 3.4 + (rz % 2 == 0 ? 0 : 1.7), z = rz * 2.95;
            if (x * x + z * z > 13.5 * 13.5) continue;
            ciecia.Add(Walec(new Point3d(x, Y_TYL - 1, GZ + z), Vector3d.YAxis, 1.1, SC + 2));
        }
    foreach (var s in SLUPKI)
    {
        ciecia.Add(Walec(new Point3d(s[0], Y_TYL - 1, s[1]), Vector3d.YAxis, 1.2, SC + 2));
        ciecia.Add(new Cone(new Plane(new Point3d(s[0], D - 2.2, s[1]), Vector3d.YAxis), 2.2, 2.2).ToBrep(true));
    }
    return OdejmijPoKolei(tyl, ciecia, "plecy");
}

// ---------- kapsuła (druk dnem na stole) ----------
Brep Kapsula()
{
    var k = Bryla(0, -0.01, D + 0.01, 0, Z_POD);
    var ciecia = new List<Brep> { Rowek(Z_POD - ROWEK, Z_POD) };
    double ky0 = DRZ_T + 1.5, ky1 = D - SC, kz0 = SC, kz1 = Z_POD - SC;
    foreach (var x in KX)
    {
        ciecia.Add(Polacz(new[] {
            Pudlo(x - KOM_W / 2, x + KOM_W / 2, ky0, ky1, kz0, kz1),
            Wyciagnij(Luk(x, DRZ_W / 2 - 1.2, DRZ_Z0 - 1, DRZ_Z1 - 1.2), 1, DRZ_T - 0.1, ky0 + 0.3),
            Wyciagnij(Luk(x, DRZ_W / 2 + LUZ, DRZ_Z0 - 0.3, DRZ_Z1 + LUZ), 1, -1, DRZ_T + 0.05) }));
        ciecia.Add(Pudlo(x - DRZ_W / 2 - LUZ, x + DRZ_W / 2 + LUZ, -1, ky0 + 0.1, DRZ_Z0 - 0.3, ZAW_Z + 1.9));
        ciecia.Add(Pudlo(x - 3, x + 3, -1, 0.9, DRZ_Z1 + LUZ - 0.1, DRZ_Z1 + 2.6));
    }
    ciecia.Add(Walec(new Point3d(-W / 2 + 1.5, ZAW_Y, ZAW_Z), Vector3d.XAxis, 0.95, W));
    k = OdejmijPoKolei(k, ciecia, "kapsuła");
    double y0 = ky0 + 6.5;
    var kliny = KX.Select(x => Wyciagnij(new PolylineCurve(new[] { new Point3d(0, y0, kz0 - 0.3), new Point3d(0, ky1 + 0.3, kz0 - 0.3), new Point3d(0, ky1 + 0.3, 14), new Point3d(0, y0, kz0 - 0.3) }), 0, x - KOM_W / 2 - 0.3, x + KOM_W / 2 + 0.3));
    k = Polacz(new[] { k }.Concat(kliny));
    var ogon = Ogon(0, Z_POD - 0.01, -W / 2 + SC + 1 + LUZ, W / 2 - 3);
    var zatrzask = new Sphere(new Point3d(0, OGON_Y, Z_POD + OGON_H - 0.3), 0.9).ToBrep();
    return Polacz(new[] { k, ogon, zatrzask });
}

Brep Klapka(double x)
{
    var plyta = Wyciagnij(Luk(x, DRZ_W / 2, DRZ_Z0, DRZ_Z1), 1, 0, DRZ_T);
    var tarcza = Przetnij(plyta, Bryla(0, -1, D, 0, Z_POD));
    var zawias = Walec(new Point3d(x - DRZ_W / 2 + 0.3, ZAW_Y, ZAW_Z), Vector3d.XAxis, 1.5, DRZ_W - 0.6);
    var zab = Pudlo(x - 1.5, x + 1.5, DRZ_T - 0.6, DRZ_T, DRZ_Z1 - 0.2, DRZ_Z1 + 0.45);
    var b = Polacz(new[] { tarcza ?? plyta, zawias, zab });
    return Odejmij(b, new[] { Walec(new Point3d(x - DRZ_W, ZAW_Y, ZAW_Z), Vector3d.XAxis, 1.0, 2 * DRZ_W) });
}

// klawisz MÓW: czapka wystaje 0,8 mm z boku, kołnierz za ścianką, trzpień do popychacza
Brep Klawisz()
{
    double xs0 = -PolSzer(MOW_Y), xw = XW_KLAW;
    var czapka = Wyciagnij(Prostokat(MOW_Y - KLAW_D / 2, MOW_Y + KLAW_D / 2, MOW_Z - KLAW_H / 2, MOW_Z + KLAW_H / 2, new[] { 2.0, 2.0, 2.0, 2.0 }, (a, b) => new Point3d(0, a, b)), 0, xs0 - 0.8, xw);
    var kolnierz = Pudlo(xw, xw + 1.0, MOW_Y - KLAW_D / 2 - 1.2, MOW_Y + KLAW_D / 2 + 1.2, MOW_Z - KLAW_H / 2 - 1.2, MOW_Z + KLAW_H / 2 + 1.2);
    var trzpien = Walec(new Point3d(xw + 0.9, MOW_Y, MOW_Z), Vector3d.XAxis, 1.5, 0.7);
    return Polacz(new[] { czapka, kolnierz, trzpien });
}

// próbka okna: wycinek przedniej ścianki z oknem, kieszenią szkła, zatrzaskami płytki C3 i rurkami mikrofonu i diody
// (ok. 20 min druku) – wklej panel, wciśnij płytkę C3 i sprawdź taśmę, zanim wydrukujesz głowę
Brep ProbkaOkna()
{
    var p = Pudlo(-30, 30, 0, SC, MIKRO_Z - 5.5, PL_Z1 + 2.2);
    var czesci = new List<Brep> { p };
    czesci.AddRange(Prowadnice(b => b));
    czesci.Add(Walec(new Point3d(DIODA_X, SC - 0.5, ZB0 + 29), Vector3d.YAxis, 2.3, 7.5));
    czesci.Add(Walec(new Point3d(MIKRO_X, SC - 0.5, MIKRO_Z - 2.5), Vector3d.YAxis, 1.8, Y_PCB - 4.4 - SC + 0.5));
    return OdejmijPoKolei(Polacz(czesci), new[] {
        Wyciagnij(ProstokatXZ(-AA_W / 2 - OKNO_ZAPAS, AA_W / 2 + OKNO_ZAPAS, AA_Z0 - OKNO_ZAPAS, AA_Z1 + OKNO_ZAPAS, 1.2, 1.2), 1, -1, SC + 1),
        Pudlo(-PANEL_W / 2 - 0.2, PANEL_W / 2 + 0.2, SKORA, SC + 0.6, PAN_Z0 - 1.2, PAN_Z1 + 0.3),
        Walec(new Point3d(DIODA_X, -1, ZB0 + 29), Vector3d.YAxis, 1.6, 12),
        Walec(new Point3d(MIKRO_X, -1, MIKRO_Z - 2.5), Vector3d.YAxis, 1.0, Y_PCB) }, "próbka");
}

void CzesciDruku()
{
    var biel = Color.FromArgb(246, 246, 243);
    var tpu = Color.FromArgb(200, 225, 235);
    Druk(GlowaPrzod(), "głowa – przód (PETG biały, przodem na stole)", "01_glowa_przod", biel, Ulozenie("przod_na_stol"));
    Druk(GlowaTyl(), "głowa – plecy (PETG biały, plecami na stole)", "02_glowa_plecy", biel, Ulozenie("tyl_na_stol"));
    Druk(ProbkaOkna(), "próbka okna i płytki C3 (najpierw, ok. 20 min)", "03_probka_okna", biel, Ulozenie("przod_na_stol"));
    Druk(Kapsula(), "kapsuła dzienna (biała, dnem na stole) – 7 sztuk", "04_kapsula_x7", biel, Transform.Identity);
    for (int i = 0; i < 4; i++)
        Druk(Klapka(KX[i]), "klapka " + (i + 1) + " (licem na stole)", "05_klapka_" + (i + 1) + "_x7", biel, Ulozenie("przod_na_stol"));
    Druk(Klawisz(), "klawisz MÓW (biały, czapką na stole)", "06_klawisz_mow", biel, Transform.Rotation(-Math.PI / 2, Vector3d.YAxis, Point3d.Origin));
    var swiatlowod = Polacz(new[] { Walec(new Point3d(DIODA_X, 0, ZB0 + 29), Vector3d.YAxis, 1.45, Y_PCB - 1.6 - 0.2), Walec(new Point3d(DIODA_X, SC + 7.6, ZB0 + 29), Vector3d.YAxis, 2.1, 1) });
    Druk(swiatlowod, "światłowód diody stanu (przezroczysty TPU)", "07_swiatlowod_tpu", tpu, Ulozenie("przod_na_stol"));
}

void Opisy()
{
    Etykieta("okno ekranu w ściance", 0, -6, EZ);
    Etykieta("MÓW (lewy bok)", -W / 2 - 8, MOW_Y, MOW_Z);
    Etykieta("USB-C", 4.3, Y_PCB - 2, H + 4);
    Etykieta("mikrofon", MIKRO_X, -6, MIKRO_Z - 2.5);
    Etykieta("kreska nad komorami", 0, -6, (LIN_Z0 + LIN_Z1) / 2);
    Etykieta("kapsuła: wsuwana z prawej", W / 2 + 10, OGON_Y, Z_POD - 6);
    Etykieta("filament 1,75 = oś klapek", W / 2 + 10, ZAW_Y, ZAW_Z);
}

string Buduj(bool stl)
{
    DOC = ZnajdzDokument("tiki2");
    if (DOC == null) return "Brak dokumentu oznaczonego tiki=tiki2 – nic nie zrobiłem.";
    int gi = DOC.Layers.FindByFullPath("ROBOT", -1);
    if (gi >= 0)
    {
        var id = DOC.Layers[gi].Id;
        foreach (var l in DOC.Layers.Where(l => !l.IsDeleted && (l.Id == id || l.IsChildOf(id))).ToList())
            foreach (var o in DOC.Objects.FindByLayer(l) ?? new RhinoObject[0]) DOC.Objects.Delete(o, true);
    }
    ZROBIONE.Clear(); DO_DRUKU.Clear(); PAMIEC.Clear();
    Elektronika();
    CzesciDruku();
    Opisy();
    DOC.Views.Redraw();
    string raport = $"Tiki 2 {W}×{D}×{H:F1} mm, ekran: obraz z {AA_Z0:F1}..{AA_Z1:F1}, MÓW x {-PolSzer(MOW_Y):F1}, obiektów: {ZROBIONE.Count}, do druku: {DO_DRUKU.Count}";
    if (stl)
    {
        string kat = System.IO.Path.Combine(System.Environment.GetFolderPath(System.Environment.SpecialFolder.Desktop), "tiki2_stl") + "/";
        Directory.CreateDirectory(kat);
        var juz = new HashSet<string>();
        foreach (var (plik, b, t) in DO_DRUKU) if (juz.Add(plik)) ZapiszStl(kat + plik + ".stl", b, t);
        raport += "\nSTL zapisane w " + kat;
    }
    var bledy = ZROBIONE.Where(z => z.StartsWith("BŁĄD")).ToList();
    return raport + (bledy.Count > 0 ? "\n" + string.Join("\n", bledy) : "");
}
