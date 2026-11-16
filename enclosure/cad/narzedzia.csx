// Wspólne narzędzia skryptów Tikiego (robot.csx, kapsuly.csx). Ładowane przez #load.
using System.Drawing;
using System.IO;

RhinoDoc DOC;
var ZROBIONE = new List<string>();
var DO_DRUKU = new List<(string plik, Brep b, Transform t)>();

// ---------- narzędzia ----------
RhinoDoc ZnajdzDokument(string znacznik)
{
    foreach (var d in RhinoDoc.OpenDocuments())
        if (d.Strings.GetValue("tiki") == znacznik) return d;
    return null;
}

int Warstwa(string nazwa, Color kolor)
{
    int gi = DOC.Layers.FindByFullPath("ROBOT", -1);
    if (gi < 0) gi = DOC.Layers.Add(new Layer { Name = "ROBOT", Color = Color.Black });
    int li = DOC.Layers.FindByFullPath("ROBOT::" + nazwa, -1);
    if (li < 0) li = DOC.Layers.Add(new Layer { Name = nazwa, Color = kolor, ParentLayerId = DOC.Layers[gi].Id });
    return li;
}

void Dodaj(Brep b, string nazwa, string warstwa, Color kolor)
{
    if (b != null && !b.IsValid) { var k = b.DuplicateBrep(); if (k.Repair(0.01) && k.IsValid) b = k; }
    if (b == null || !b.IsValid) { ZROBIONE.Add("BŁĄD: " + nazwa); return; }
    var a = new ObjectAttributes { Name = nazwa, LayerIndex = Warstwa(warstwa, kolor), ObjectColor = kolor, ColorSource = ObjectColorSource.ColorFromObject };
    DOC.Objects.AddBrep(b, a);
    ZROBIONE.Add(nazwa);
}

void Druk(Brep b, string nazwa, string plik, Color kolor, Transform ulozenie)
{
    Dodaj(b, nazwa, "druk", kolor);
    if (b != null && b.IsValid) DO_DRUKU.Add((plik, b, ulozenie));
}

void Etykieta(string tekst, double x, double y, double z)
{
    var a = new ObjectAttributes { Name = tekst, LayerIndex = Warstwa("opisy", Color.DimGray) };
    DOC.Objects.AddTextDot(new TextDot(tekst, new Point3d(x, y, z)), a);
}

Brep Pudlo(double x0, double x1, double y0, double y1, double z0, double z1) =>
    new BoundingBox(Math.Min(x0, x1), Math.Min(y0, y1), Math.Min(z0, z1), Math.Max(x0, x1), Math.Max(y0, y1), Math.Max(z0, z1)).ToBrep();

Brep Walec(Point3d p0, Vector3d os, double r, double dl) => new Cylinder(new Circle(new Plane(p0, os), r), dl).ToBrep(true, true);

Brep Rura(Point3d p0, Vector3d os, double rz, double rw, double dl) => Odejmij(Walec(p0, os, rz, dl), new[] { Walec(p0 - os * 0.5, os, rw, dl + 1) });

Brep Odejmij(Brep a, IEnumerable<Brep> b)
{
    var lista = b.Where(x => x != null).ToArray();
    if (lista.Length == 0) return a;
    var w = Brep.CreateBooleanDifference(new[] { a }, lista, 0.01);
    if (w != null && w.Length > 0) return w.OrderByDescending(x => x.GetVolume()).First();
    ZROBIONE.Add("BŁĄD odejmowania");
    return a;
}

// drobne przesunięcia noża: Rhino czasem psuje bryłę (niezamknięta) przy stykających się ścianach
Vector3d[] DRGNIECIA = { Vector3d.Zero, new Vector3d(0.02, 0.03, 0.01), new Vector3d(-0.03, 0.02, 0.02), new Vector3d(0.01, -0.02, -0.03), new Vector3d(0.04, 0.04, -0.02) };

Brep Najwieksza(Brep[] w) => w != null && w.Length > 0 ? w.OrderByDescending(x => x.GetVolume()).First() : null;

// odejmowanie po jednym nożu, z kontrolą zamknięcia bryły po każdym kroku
Brep OdejmijPoKolei(Brep a, IEnumerable<Brep> b, string nazwa = "")
{
    var wynik = a;
    int i = 0;
    foreach (var n in b.Where(x => x != null))
    {
        i++;
        if (!BoundingBox.Intersection(wynik.GetBoundingBox(true), n.GetBoundingBox(true)).IsValid) continue;
        Brep dobry = null;
        foreach (var d in DRGNIECIA)
        {
            var k = n.DuplicateBrep(); if (!d.IsZero) k.Translate(d);
            var w = Najwieksza(Brep.CreateBooleanDifference(wynik, k, 0.01));
            if (w != null && w.IsSolid && w.IsValid) { dobry = w; break; }
        }
        if (dobry != null) wynik = dobry; else ZROBIONE.Add("BŁĄD odejmowania " + nazwa + " nóż " + i);
    }
    return wynik;
}

Brep Polacz(IEnumerable<Brep> b)
{
    var lista = b.Where(x => x != null).ToArray();
    var w0 = Najwieksza(Brep.CreateBooleanUnion(lista, 0.01));
    if (w0 != null && w0.IsSolid) return w0;
    // zapas: łączymy po kolei, z drgnięciem przy porażce albo niezamkniętej bryle
    var wynik = lista[0];
    for (int i = 1; i < lista.Length; i++)
    {
        Brep dobry = null;
        foreach (var d in DRGNIECIA)
        {
            var k = lista[i].DuplicateBrep(); if (!d.IsZero) k.Translate(d);
            var w = Najwieksza(Brep.CreateBooleanUnion(new[] { wynik, k }, 0.01));
            if (w != null && w.IsSolid && w.IsValid) { dobry = w; break; }
        }
        if (dobry != null) wynik = dobry; else ZROBIONE.Add("BŁĄD sumy (część " + i + " pominięta)");
    }
    return wynik;
}

Brep Przetnij(Brep a, Brep b)
{
    var w = Brep.CreateBooleanIntersection(a, b, 0.01);
    if (w != null && w.Length > 0) return w.OrderByDescending(x => x.GetVolume()).First();
    ZROBIONE.Add("BŁĄD przecięcia " + (a == null ? "(pusta pierwsza bryła)" : a.GetBoundingBox(true).ToString()) + " z " + (b?.GetBoundingBox(true).ToString() ?? "null"));
    return null;
}

// zamknięta płaska krzywa → bryła wyciągnięta wzdłuż osi (0 = X, 1 = Y, 2 = Z) na zakres [od, doo]
Brep Wyciagnij(Curve c, int os, double od, double doo)
{
    var e = Extrusion.Create(c, doo - od, true)?.ToBrep();
    if (e == null) { ZROBIONE.Add("BŁĄD wyciągnięcia"); return null; }
    var bb = e.GetBoundingBox(true);
    var v = os == 0 ? new Vector3d(od - bb.Min.X, 0, 0) : os == 1 ? new Vector3d(0, od - bb.Min.Y, 0) : new Vector3d(0, 0, od - bb.Min.Z);
    e.Translate(v);
    if (e.SolidOrientation == BrepSolidOrientation.Inward) e.Flip();
    return e;
}

// prostokąt z różnymi promieniami narożników w płaszczyźnie (a, b); naroza: [a0b0, a1b0, a1b1, a0b1]
Curve Prostokat(double a0, double a1, double b0, double b1, double[] r, Func<double, double, Point3d> naPunkt)
{
    var pc = new PolyCurve();
    double[][] srodki = { new[] { a0 + r[0], b0 + r[0] }, new[] { a1 - r[1], b0 + r[1] }, new[] { a1 - r[2], b1 - r[2] }, new[] { a0 + r[3], b1 - r[3] } };
    double[] start = { Math.PI, 1.5 * Math.PI, 0, 0.5 * Math.PI };
    Point3d? poprz = null;
    for (int i = 0; i < 4; i++)
    {
        // prawdziwy łuk (gładka powierzchnia w druku, pewniejsze operacje logiczne niż łamana)
        Func<double, Point3d> p = t => naPunkt(srodki[i][0] + r[i] * Math.Cos(t), srodki[i][1] + r[i] * Math.Sin(t));
        var p0 = p(start[i]); var p1 = p(start[i] + Math.PI / 4); var p2 = p(start[i] + Math.PI / 2);
        if (poprz.HasValue && poprz.Value.DistanceTo(p0) > 1e-6) pc.Append(new LineCurve(poprz.Value, p0));
        pc.Append(new ArcCurve(new Arc(p0, p1, p2)));
        poprz = p2;
    }
    if (poprz.Value.DistanceTo(pc.PointAtStart) > 1e-6) pc.Append(new LineCurve(poprz.Value, pc.PointAtStart));
    return pc;
}

Curve ProstokatXY(double x0, double x1, double y0, double y1, double r) =>
    Prostokat(x0, x1, y0, y1, new[] { r, r, r, r }, (a, b) => new Point3d(a, b, 0));

Curve ProstokatXZ(double x0, double x1, double z0, double z1, double rDol, double rGora) =>
    Prostokat(x0, x1, z0, z1, new[] { rDol, rDol, rGora, rGora }, (a, b) => new Point3d(a, 0, b));

// profil koła zębatego ewolwentowego (kąt przyporu 20°) w płaszczyźnie YZ, środek (y, z)
Curve ProfilZebatki(int z, double m, double x, double cy, double cz, double faza = 0)
{
    double r = m * z / 2, ra = r + m, rf = r - 1.25 * m, rb = r * Math.Cos(Math.PI / 9);
    Func<double, double> inv = a => Math.Tan(a) - a;
    double invp = inv(Math.PI / 9), luzBoczny = 0.08;
    Func<double, double> psi = rho => Math.PI / (2 * z) + invp - inv(Math.Acos(rb / Math.Max(rho, rb))) - luzBoczny / rho;
    var pts = new List<Point3d>();
    const int N = 6;
    for (int k = 0; k < z; k++)
    {
        double ck = 2 * Math.PI * k / z + faza;
        for (int s = 0; s <= N; s++) { double rho = rf + (ra - rf) * s / N, a = ck - psi(rho); pts.Add(new Point3d(x, cy + rho * Math.Cos(a), cz + rho * Math.Sin(a))); }
        for (int s = N; s >= 0; s--) { double rho = rf + (ra - rf) * s / N, a = ck + psi(rho); pts.Add(new Point3d(x, cy + rho * Math.Cos(a), cz + rho * Math.Sin(a))); }
    }
    pts.Add(pts[0]);
    return new PolylineCurve(pts);
}

Transform Ulozenie(string jak)
{
    switch (jak)
    {
        case "przod_na_stol": return Transform.Rotation(Math.PI / 2, Vector3d.XAxis, Point3d.Origin);      // y=min → spód
        case "tyl_na_stol": return Transform.Rotation(-Math.PI / 2, Vector3d.XAxis, Point3d.Origin);       // y=max → spód
        case "prawy_na_stol": return Transform.Rotation(Math.PI / 2, Vector3d.YAxis, Point3d.Origin);      // x=max → spód
        default: return Transform.Identity;
    }
}

// ---------- STL ----------
void ZapiszStl(string sciezka, Brep b, Transform t)
{
    var kopia = b.DuplicateBrep();
    kopia.Transform(t);
    var bb = kopia.GetBoundingBox(true);
    kopia.Translate(-bb.Min.X, -bb.Min.Y, -bb.Min.Z);
    var mp = MeshingParameters.QualityRenderMesh; mp.MinimumEdgeLength = 0.05; mp.MaximumEdgeLength = 3;
    var m = new Mesh();
    foreach (var x in Mesh.CreateFromBrep(kopia, mp)) m.Append(x);
    m.Faces.ConvertQuadsToTriangles();
    m.FaceNormals.ComputeFaceNormals();
    using (var w = new BinaryWriter(File.Create(sciezka)))
    {
        w.Write(new byte[80]);
        w.Write((uint)m.Faces.Count);
        for (int i = 0; i < m.Faces.Count; i++)
        {
            var f = m.Faces[i]; var n = m.FaceNormals[i];
            w.Write(n.X); w.Write(n.Y); w.Write(n.Z);
            foreach (var vi in new[] { f.A, f.B, f.C }) { var p = m.Vertices[vi]; w.Write(p.X); w.Write(p.Y); w.Write(p.Z); }
            w.Write((ushort)0);
        }
    }
}

