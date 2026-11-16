// Podgląd Tiki 2 do akceptacji: złożenie z przodu i z tyłu, rozłożenie części.
// Uruchamianie (MCP rhino), po Buduj z tiki2.csx:
//   #load ".../robot/model/podglad_tiki2.csx"   output.AppendLine(Podglad());
// Pracuje na dokumencie tiki=tiki2; obiekty pomocnicze kładzie na warstwę PODGLAD i usuwa po zrzucie.
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using Rhino.Display;

static string PG_KAT = System.IO.Path.Combine(System.Environment.GetFolderPath(System.Environment.SpecialFolder.Desktop), "tiki2_podglad") + "/";
RhinoDoc PG;
List<(Brep b, Color k, string n)> PG_CZ = new List<(Brep b, Color k, string n)>();
Dictionary<int, int> PG_MAT = new Dictionary<int, int>();

int PgMaterial(Color k)
{
    if (PG_MAT.TryGetValue(k.ToArgb(), out int i)) return i;
    var m = new Rhino.DocObjects.Material { DiffuseColor = k, Shine = 0.2 * Rhino.DocObjects.Material.MaxShine, Name = "pg_" + k.ToArgb() };
    i = PG.Materials.Add(m); PG_MAT[k.ToArgb()] = i; return i;
}

List<(Brep b, Color k)> PgWez(params string[] p) => PG_CZ.Where(c => p.Any(x => c.n.StartsWith(x))).Select(c => (c.b, c.k)).ToList();

string PgUjecie(string plik, List<(Brep b, Color k, Vector3d o)> geo, Vector3d kier, double zapas = 1.05)
{
    int li = PG.Layers.FindByFullPath("PODGLAD", -1);
    if (li < 0) li = PG.Layers.Add(new Layer { Name = "PODGLAD", Color = Color.Black });
    var schowane = new List<Layer>();
    foreach (var l in PG.Layers) if (!l.IsDeleted && l.Index != li && l.IsVisible && l.ParentLayerId == Guid.Empty) { l.IsVisible = false; schowane.Add(l); }
    var dodane = new List<Guid>();
    var bb = BoundingBox.Empty;
    try
    {
        foreach (var (b, k, o) in geo)
        {
            var c = b.DuplicateBrep(); c.Translate(o);
            var a = new ObjectAttributes { LayerIndex = li, ObjectColor = k, ColorSource = ObjectColorSource.ColorFromObject, MaterialIndex = PgMaterial(k), MaterialSource = ObjectMaterialSource.MaterialFromObject };
            dodane.Add(PG.Objects.AddBrep(c, a)); bb.Union(c.GetBoundingBox(true));
        }
        var view = PG.Views.First(v => v.ActiveViewport.Name == "Perspective");
        var vp = view.ActiveViewport;
        vp.DisplayMode = DisplayModeDescription.FindByName("Rendered");
        vp.ChangeToPerspectiveProjection(true, 70);
        kier.Unitize();
        var cel = bb.Center;
        vp.SetCameraLocations(cel, cel + kier * 800);
        vp.CameraUp = Vector3d.ZAxis;
        var duze = bb; duze.Inflate(bb.Diagonal.Length * (zapas - 1));
        vp.ZoomBoundingBox(duze);
        view.Redraw();
        var vc = new ViewCapture { Width = 1600, Height = 1600, ScaleScreenItems = false, DrawAxes = false, DrawGrid = false, DrawGridAxes = false, TransparentBackground = false };
        using (var proba = vc.CaptureToBitmap(view)) { }          // pierwszy zrzut łapie poprzedni tryb wyświetlania
        view.Redraw();
        using var bmp = vc.CaptureToBitmap(view);
        if (bmp == null) return "BŁĄD ujęcia " + plik;
        Directory.CreateDirectory(PG_KAT);
        bmp.Save(PG_KAT + plik + ".png", ImageFormat.Png);
        return plik;
    }
    finally
    {
        foreach (var id in dodane) PG.Objects.Delete(id, true);
        foreach (var l in schowane) l.IsVisible = true;
        PG.Views.Redraw();
    }
}

string Podglad()
{
    PG = RhinoDoc.OpenDocuments().First(d => d.Strings.GetValue("tiki") == "tiki2");
    PG_CZ.Clear();
    foreach (var o in PG.Objects)
    {
        var ln = PG.Layers[o.Attributes.LayerIndex].Name;
        if ((ln == "druk" || ln == "elektronika") && o.Geometry is Brep b) PG_CZ.Add((b, o.Attributes.ObjectColor, o.Attributes.Name ?? ""));
    }
    var szary = Color.FromArgb(246, 246, 243);
    List<(Brep b, Color k, Vector3d o)> G(Vector3d o, params string[] p) => PgWez(p).Select(x => (x.b, x.k, o)).ToList();
    var zero = Vector3d.Zero;
    string[] PIESEK = { "płytka pieska", "moduł ESP32", "gniazdo USB", "mikrofon", "dioda stanu", "kondensator", "złącze serwa", "dioda lampki", "bateria" };
    var calosc = G(zero, "głowa – przód", "głowa – plecy", "kapsuła", "klapka", "klawisz MÓW", "światłowód", "pole obrazu", "panel");
    var raport = new List<string>();
    raport.Add(PgUjecie("01_calosc_przod", calosc, new Vector3d(-0.55, -1, 0.35)));
    raport.Add(PgUjecie("02_calosc_tyl", calosc, new Vector3d(0.6, 1, 0.35)));
    raport.Add(PgUjecie("03_bok_grubosc", calosc, new Vector3d(-1, -0.02, 0.05), 1.15));
    var Y = Vector3d.YAxis; var X = Vector3d.XAxis; var Z = Vector3d.ZAxis;
    var rozl = new List<(Brep b, Color k, Vector3d o)>();
    rozl.AddRange(G(-Y * 70, "głowa – przód"));
    rozl.AddRange(G(-Y * 70 - X * 28, "klawisz MÓW"));
    rozl.AddRange(G(-Y * 82, "światłowód"));
    rozl.AddRange(G(-Y * 48, "pasek LED"));
    rozl.AddRange(G(-Y * 40, "panel", "pole obrazu"));
    rozl.AddRange(G(-Y * 22, "płytka ekranu"));
    rozl.AddRange(G(zero, PIESEK));
    rozl.AddRange(G(Y * 22 - X * 22, "mikroprzełącznik", "popychacz"));
    rozl.AddRange(G(Y * 22, "głośnik"));
    rozl.AddRange(G(Y * 50, "głowa – plecy"));
    rozl.AddRange(G(-Z * 45 - Y * 70, "kapsuła"));
    rozl.AddRange(G(-Z * 45 - Y * 90, "klapka"));
    raport.Add(PgUjecie("04_rozlozenie", rozl, new Vector3d(-0.75, -1, 0.5), 1.02));
    raport.Add(PgUjecie("05_rozlozenie_tyl", rozl, new Vector3d(0.9, 0.7, 0.45), 1.02));
    return string.Join("\n", raport);
}
