using System.Text;
using System.Text.RegularExpressions;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.SkeletalMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Objects.Core.i18N;
using CUE4Parse.UE4.Objects.Core.Math;

// What hangs from a weapon. Goes only to the local data folder.
sealed partial class Weapon {
    // A level of a buddy is named by its file, without "_PrimaryAsset": that is its name in the lists and the one of its file.
    static IEnumerable<(string Name, string Asset)> AllBuddies(DefaultFileProvider game) => game.Files.Keys
        .Where(k => k.Contains("/Equippables/Buddies/") && Regex.IsMatch(k, @"_Lv\d+_PrimaryAsset\.uasset$")).Order(StringComparer.Ordinal)
        .Select(k => "/Game" + k["ShooterGame/Content".Length..^".uasset".Length]).Select(a => (Brief(a)[..^"_PrimaryAsset".Length], a)).DistinctBy(a => a.Item1);

    // Buddies.hud: "TRB1"; the pictures, as in Game.hud; then how many names, each one after the one of its file.
    public static int Buddies(DefaultFileProvider game, string output) {
        using var body = new MemoryStream();
        var names = new List<(string Name, string Title)>();
        using (var w = new BinaryWriter(body, Encoding.UTF8, true))
            foreach (var (name, asset) in AllBuddies(game))
                try {
                    if (Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, asset)), "UIData")) is not { } file) continue;
                    var ui = Stats.Inheritance(Stats.Standard(game, file));
                    if (Stats.Package(Stats.Value(ui, "DisplayIcon")) is not { } icon) continue;
                    // its level only has the name of the file: the one that is read by people is of the buddy itself
                    var title = (Stats.Value(ui, "DisplayName") as FText)?.Text ?? "";
                    var level = Regex.Match(asset, @"_Lv(\d+)_PrimaryAsset$");
                    try {
                        if ((Stats.Value(Stats.Inheritance(Stats.Standard(game, asset[..level.Index] + "_UIData")), "DisplayName") as FText)?.Text is { Length: > 0 } whole)
                            title = Regex.Replace(whole, @"\s+Buddy$", "", RegexOptions.IgnoreCase) + (level.Groups[1].Value == "1" ? "" : " " + level.Groups[1].Value);
                    } catch (Exception) {}
                    Hud.Save(game, w, name, icon);
                    names.Add((name, title.Length > 0 ? title : name));
                } catch (Exception e) {
                    Log.Step("Notice", $"picture of the buddy {name} not read: {e.Message}");
                }
        using (var s = new BinaryWriter(File.Create(output + ".partial"))) {
            s.Write("TRB1"u8);
            s.Write(names.Count);
            s.Write(body.ToArray());
            s.Write(names.Count);
            foreach (var (name, title) in names) {
                Text(s, name);
                Text(s, title);
            }
        }
        File.Move(output + ".partial", output, true);
        Log.Step("Buddies ready", $"{names.Count} pictures");
        return names.Count > 100 ? 0 : 1;
    }

    // "TRY1"; materials; paints; the mount, whose ring swings; then what hangs from the ring: 0 with a model of one piece, 1 with bones and
    // what they do all the time.
    public static int Buddy(DefaultFileProvider game, string name, string output) {
        var asset = AllBuddies(game).FirstOrDefault(a => a.Name == name).Asset;
        if (asset == null) {
            Log.Step("FAILED", $"there is no buddy called {name}");
            return 1;
        }
        var me = new Weapon(game);
        me.mats.Largest = 512;
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var hangs = Stats.Inheritance(Stats.Standard(game, Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, asset)), "CharmAttachment"))!));
        me.Write(w, me.Open(Stats.Package(Stats.Value(hangs, "Mount"))!), null);
        var charm = Stats.Package(Stats.Value(hangs, "Charm")) ?? throw new InvalidDataException("nothing hangs from it");
        var inside = game.LoadPackage(charm).GetExports().ToArray();
        if (inside.OfType<UStaticMesh>().Any()) {
            w.Write(0);
            me.WriteMagazine(w, charm, [], 10);
        } else {
            w.Write(1);
            var model = me.Open(charm);
            me.Write(w, model, null);
            var moves = Stats.Package(Stats.Value(hangs, "Charm Animation"));
            // some of them have a program instead, which only waits
            var clip = moves == null ? null : game.LoadPackage(moves).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.Animation.UAnimSequence>().FirstOrDefault();
            w.Write(clip == null ? 0 : 1);
            if (clip != null) WriteClip(w, clip, [model]);
        }
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(output))!);
        using (var o = new BinaryWriter(File.Create(output + ".partial"))) {
            o.Write("TRY1"u8);
            Map.WriteMaterials(o, me.mats.Textures, me.allReady);
            Paints.Write(o, me.paints);
            o.Write(body.ToArray());
        }
        File.Move(output + ".partial", output, true);
        foreach (var (k, n) in me.mats.Notices.Concat(me.original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Buddy ready", $"{name}: {new FileInfo(output).Length / 1048576.0:0.0} MB");
        return 0;
    }
}
