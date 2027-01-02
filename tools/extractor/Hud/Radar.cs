using System.Globalization;
using System.Numerics;
using System.Text.RegularExpressions;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Objects.UObject;

// What the map in the corner of the screen needs: where each place of the world is in its picture, and the name of where one stands.
static class Radar {
    // Texts "radar:", "callouts:" and "coordinates:" of a map, by the name of its files.
    public static void Read(DefaultFileProvider game, string code, SortedDictionary<string, string> texts) {
        var data = Stats.Inheritance(Stats.Standard(game, $"/Game/Maps/{code}/{code}_UIData"));
        string Number(string field) => Convert.ToSingle(Stats.Value(data, field) ?? 0f).ToString("G9", CultureInfo.InvariantCulture);
        texts["radar:" + code] = string.Join(' ', new[] { "XMultiplier", "XScalarToAdd", "YMultiplier", "YScalarToAdd" }.Select(Number));
        if ((Stats.Value(data, "Coordinates") as CUE4Parse.UE4.Objects.Core.i18N.FText)?.Text is { Length: > 0 } where) texts["coordinates:" + code] = where;
        // the smallest boxes are only where the name is written in the map
        texts["callouts:" + code] = string.Join('\n', Callouts(game, code).Where(c => c.Box.M11 * c.Box.M11 + c.Box.M12 * c.Box.M12 > 3600).Select(c => c.Name + "\t"
            + string.Join(' ', Enumerable.Range(0, 4).SelectMany(r => Enumerable.Range(0, 3).Select(k => c.Box[r, k].ToString("0.#", CultureInfo.InvariantCulture))))));
    }

    // The names of the places of a map, each with its boxes: part of the map, name, and the matrix that takes a cube from -1 to 1 there.
    public static IEnumerable<(string Name, Matrix4x4 Box)> Callouts(DefaultFileProvider game, string code) {
        var file = game.Files.Keys.First(k => k.Contains($"/Maps/{code}/", StringComparison.OrdinalIgnoreCase) && k.Contains("allout", StringComparison.OrdinalIgnoreCase) && k.EndsWith(".umap"));
        var all = game.LoadPackage("/Game" + file["ShooterGame/Content".Length..^".umap".Length]).GetExports().ToArray();
        foreach (var region in all.Where(e => e.ExportType == "BP_CalloutRegion_C" && !e.Name.StartsWith("Default__"))) {
            var name = region.GetOrDefault<CUE4Parse.UE4.Objects.Core.i18N.FText?>("RegionName")?.Text ?? region.Name;
            var part = region.GetOrDefault<FName>("SuperRegion").Text.Split(':')[^1];
            foreach (var sub in region.GetOrDefault<FPackageIndex[]>("InstanceComponents", []).Concat(region.GetOrDefault<FPackageIndex[]>("BlueprintCreatedComponents", [])))
                if (sub.Load() is {} c) {
                    var mesh = c.GetOrDefault<FPackageIndex?>("StaticMesh")?.Load<CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh>()
                        ?? game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh>("/Game/Blueprints/Utilities/Box_For_Volumes.Box_For_Volumes");
                    var b = mesh.RenderData!.Bounds!;
                    var m = Matrix4x4.CreateScale((float)b.BoxExtent.X, (float)b.BoxExtent.Y, (float)b.BoxExtent.Z)
                        * Matrix4x4.CreateTranslation((float)b.Origin.X, (float)b.Origin.Y, (float)b.Origin.Z);
                    // the class of these boxes is a blueprint, so they are not read as components
                    for (var at = c; at != null; at = at.GetOrDefault<FPackageIndex?>("AttachParent")?.Load()) {
                        var t = new CUE4Parse.UE4.Objects.Core.Math.FTransform(at.GetOrDefault("RelativeRotation", CUE4Parse.UE4.Objects.Core.Math.FRotator.ZeroRotator),
                            at.GetOrDefault("RelativeLocation", CUE4Parse.UE4.Objects.Core.Math.FVector.ZeroVector), at.GetOrDefault("RelativeScale3D", CUE4Parse.UE4.Objects.Core.Math.FVector.OneVector));
                        m *= Matrix4x4.CreateScale((float)t.Scale3D.X, (float)t.Scale3D.Y, (float)t.Scale3D.Z)
                            * Matrix4x4.CreateFromQuaternion(new((float)t.Rotation.X, (float)t.Rotation.Y, (float)t.Rotation.Z, (float)t.Rotation.W))
                            * Matrix4x4.CreateTranslation((float)t.Translation.X, (float)t.Translation.Y, (float)t.Translation.Z);
                    }
// "AttackerSide" and "Spawn" are written together
                    yield return ((part.Length == 1 || part == "Mid" ? part : Regex.Replace(part, "(?<=[a-z])(?=[A-Z])", " ")) + " " + name, m);
                }
        }
    }
}
