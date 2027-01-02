using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Engine;
using CUE4Parse.UE4.Objects.Engine;
using CUE4Parse.UE4.Objects.UObject;

// Study: the logic each map has: actors that are not plain models, and how many of them.
static class StudyMaps {
    public static void Callouts(DefaultFileProvider game, string code) {
        foreach (var (name, m) in Radar.Callouts(game, code)) Console.WriteLine(string.Join('\t', new object[] { name }.Concat(Enumerable.Range(0, 4).SelectMany(r => Enumerable.Range(0, 3).Select(k => (object)m[r, k])))));
    }

    public static void Actors(DefaultFileProvider game, string code) {
        var world = game.LoadPackageObject<UWorld>($"/Game/Maps/{code}/{code}.{code}");
        var levels = new List<string> { $"/Game/Maps/{code}/{code}" };
        foreach (var s in world.StreamingLevels ?? [])
            if (s.Load() is {} o) levels.Add(o.GetOrDefault<FSoftObjectPath>("WorldAsset").AssetPathName.Text.Split('.')[0]);
        foreach (var l in levels)
            try {
                var all = game.LoadPackage(l).GetExports().Where(e => e.ExportType.EndsWith("_C") || e.ExportType.Contains("Landscape") || e.ExportType == "SplineMeshComponent")
                    .GroupBy(e => e.ExportType).OrderByDescending(g => g.Count()).Select(g => $"{g.Key}:{g.Count()}");
                if (string.Join(" ", all) is { Length: > 0 } t) Console.WriteLine($"{l[(l.LastIndexOf('/') + 1)..]}\t{t}");
            } catch (Exception) {}
    }
}
