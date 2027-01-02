using System.Numerics;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// What is seen of an agent while one chooses it: its own model for that, how it arrives, how it waits, and the camera that goes with it.
// "TRC1"; textures; materials; paints; skeleton; pieces of the model; the clips, one after the other, and the last one again and again; the same
// for the camera (seconds between two of its places, and place and turn of each);
// sounds with the second each one starts.
sealed partial class Weapon {
    public static int Selects(DefaultFileProvider game, string data, string? filter, bool whole = false) {
        var folder = Directory.CreateDirectory(Path.Combine(data, "select")).FullName;
        var failed = 0;
        foreach (var a in Agents(game).Where(a => Passes(a, filter, whole))) {
            var file = Path.Combine(folder, a.File + ".select");
            if (filter == null && File.Exists(file) && Versions.IsCurrent(file)) continue;
            try {
                new Weapon(game, ofPerson: true).WriteSelect(a, file);
                try { new Weapon(game, ofPerson: true).WriteFinisher(SelectOf(game, a), Path.ChangeExtension(file, ".props"), true); }
                catch (Exception e) { Log.Step("Notice", $"what {a.Name} has around it was not read: {e.Message}"); }
                Versions.Done(file);
            } catch (Exception e) {
                failed++;
                Log.Step("Notice", $"choosing {a.Name} not read: {e.Message}");
            }
        }
        // the ones that were tried, so that the application does not ask for them again
        if (filter == null) File.WriteAllLines(Path.Combine(folder, "list.txt"), Agents(game).Select(a => a.File));
        return failed > 0 ? 1 : 0;
    }

    // The parts of a montage, in order.
    static List<UAnimSequence> Parts(UAnimMontage m) => [.. m.GetOrDefault<FStructFallback[]>("SlotAnimTracks", []).Take(1)
        .SelectMany(t => t.GetOrDefault<FStructFallback?>("AnimTrack")?.GetOrDefault<FStructFallback[]>("AnimSegments", []) ?? [])
        .Select(s => s.GetOrDefault<FPackageIndex?>("AnimReference")?.Load<UAnimSequence>()).OfType<UAnimSequence>()];

    // The arrival, in its order, and at the end the one it waits with. The little gestures it does sometimes while it waits stay out.
    static List<UAnimSequence> Ordered(List<UAnimSequence> all) {
        static bool Has(UAnimSequence s, params string[] what) => what.Any(q => s.Name.Contains(q, StringComparison.OrdinalIgnoreCase));
        var idle = all.Where(s => Has(s, "Idle", "Loop") && !Has(s, "Fidget", "LookAround", "IdleIntro")).OrderBy(s => s.Name.Length).FirstOrDefault();
        List<UAnimSequence> r = [.. all.Where(s => s != idle && (Has(s, "IdleIntro") || !Has(s, "Idle", "Fidget", "LookAround", "Loop", "Breath"))).Distinct()
            .OrderBy(s => Has(s, "IdleIntro"))];
        if (idle != null) r.Add(idle);
        return r;
    }

    static string SelectOf(DefaultFileProvider game, Agent a) {
        var file = game.Files.Keys.Where(k => k.Contains($"/Characters/{a.File}/", StringComparison.OrdinalIgnoreCase) && Path.GetFileName(k).StartsWith("FXC_CharacterSelect", StringComparison.OrdinalIgnoreCase)
            && k.EndsWith(".uasset")).OrderBy(k => k.Length).First();
        return "/Game" + file["ShooterGame/Content".Length..^".uasset".Length];
    }

    void WriteSelect(Agent a, string output) {
        var fxc = SelectOf(game, a);
        var logic = Stats.Inheritance(Stats.Standard(game, fxc));
        T? Of<T>(string field) where T : class => (Stats.Value(logic, field) as FPackageIndex)?.Load() as T;
        var mesh = Stats.Inner(logic, "SkeletalMesh_GEN_VARIABLE");
        List<UAnimSequence> parts, views;
        string model;
        var arrives = Of<UAnimMontage>("MontageToPlay");
        if (arrives != null && Of<UAnimMontage>("CameraMontageToPlay") is {} camera) {
            (parts, views) = (Ordered(Parts(arrives)), Ordered(Parts(camera)));
            model = Stats.Package(Stats.Value(mesh, "SkeletalMesh") ?? Stats.Value(mesh, "SkinnedAsset")) ?? throw new InvalidDataException("no model in " + fxc);
        } else {
            // the newer ones are a film (LevelSequence): its pieces go by the names of their files
            var place = $"/Characters/{a.File}/S0/CharSelect/";
            var files = game.Files.Keys.Where(k => k.Contains(place, StringComparison.OrdinalIgnoreCase) && k.EndsWith(".uasset")).OrderBy(k => k, StringComparer.Ordinal).ToArray();
            List<UAnimSequence> Named(string start) => Ordered([.. files.Where(k => k.Contains("/Anims/") && !k.Contains("/Export/") && Path.GetFileName(k).StartsWith(start, StringComparison.OrdinalIgnoreCase)
                && !System.Text.RegularExpressions.Regex.IsMatch(k, @"_01B\.uasset$")).Select(k => SequenceAt("/Game" + k["ShooterGame/Content".Length..^".uasset".Length]))]);
            (parts, views) = (Named($"CS_{a.File}_S0_"), Named($"ABCS_{a.File}_S0_Camera_"));
            model = "/Game" + files.First(k => k.EndsWith($"/CS_{a.File}_S0_Skelmesh.uasset", StringComparison.OrdinalIgnoreCase))["ShooterGame/Content".Length..^".uasset".Length];
        }
        if (parts.Count == 0 || views.Count == 0) throw new InvalidDataException("nothing moves in " + fxc);
        var m = Open(model);
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        // the whole skeleton, and the model in pieces with no more bones than a drawing takes
        w.Write(m.Bones.Length);
        for (var i = 0; i < m.Bones.Length; i++) {
            Text(w, m.Bones[i]);
            w.Write(m.Parents[i]);
            Write(w, m.Base[i]);
        }
        const int most = 250;
        var groups = new List<HashSet<int>> { new() };
        for (var k = 0; k < m.Mesh.LODModels!.First(l => !l.SkipLod).Sections.Length; k++) {
            if (groups[^1].Count > 0 && Used(m, [.. groups[^1], k], false).Length > most) groups.Add([]);
            groups[^1].Add(k);
        }
        w.Write(groups.Count);
        string[] worn = [.. (mesh.Select(o => o.GetOrDefault<FPackageIndex[]>("OverrideMaterials", [])).FirstOrDefault(x => x.Length > 0) ?? []).Select(x => x?.ResolvedObject?.GetPathName() ?? "")];
        foreach (var g in groups) Write(w, m, model.Contains("CharSelect") && arrives != null ? worn : null, Used(m, g, false), g);
        w.Write(parts.Count);
        foreach (var s in parts) WriteClip(w, s, [m]);
        var rig = Open("/Game/Characters/_Core/CharSelect/Models/ABCS_Core_Camera_Skelmesh");
        var eye = Array.FindLastIndex(rig.Bones, b => b.Contains("Camera", StringComparison.OrdinalIgnoreCase));
        w.Write(views.Count);
        foreach (var s in views) {
            var (frames, _, lasts) = Animate(s, rig);
            w.Write(frames.Length > 1 ? lasts / (frames.Length - 1) : 1);
            w.Write(frames.Length);
            foreach (var f in frames) {
                var at = Matrix4x4.Identity;
                for (var b = eye; b >= 0; b = rig.Parents[b]) at *= M(f[b]);
                Matrix4x4.Decompose(at, out _, out var turn, out var place);
                foreach (var x in new[] { place.X, place.Y, place.Z, turn.X, turn.Y, turn.Z, turn.W }) w.Write(x);
            }
        }
        var sounds = new List<(string Name, float At)>();
        var before = 0f;
        void Heard(UObject from, float start) {
            foreach (var n in from.GetOrDefault<FStructFallback[]>("Notifies", []))
                if (n.GetOrDefault<FPackageIndex?>("Notify")?.Load() is {} notify && Stats.Package(notify.GetOrDefault<FPackageIndex?>("Event")) is {} sound)
                    sounds.Add((Brief(sound), start + n.GetOrDefault("LinkValue", 0f)));
        }
        if (arrives != null) Heard(arrives, 0);
        foreach (var s in parts) {
            Heard(s, before);
            before += s.SequenceLength;
        }
        if (sounds.Count == 0)
            sounds.AddRange(game.Files.Keys.Where(k => k.Contains("/Events/") && System.Text.RegularExpressions.Regex.IsMatch(Path.GetFileName(k), $"^Play_{a.File}_.*(CharacterSelect|CharSelect|_CS_).*(Arrive|Intro)?",
                System.Text.RegularExpressions.RegexOptions.IgnoreCase) && !k.Contains("Idle") && !k.Contains("Fidget")).OrderBy(k => k.Length).Take(1).Select(k => (Brief(k[..^".uasset".Length]), 0f)));
        sounds = [.. sounds.DistinctBy(s => s.Name)];
        SaveSounds(game, w, [.. sounds.Select(s => s.Name)]);
        foreach (var s in sounds) w.Write(s.At);
        var tmp = output + ".partial";
        using (var f = new BinaryWriter(File.Create(tmp))) {
            f.Write("TRC1"u8);
            Map.WriteMaterials(f, mats.Textures, allReady);
            Paints.Write(f, paints);
            f.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{a.Name}: {k}: {n}");
        Log.Step("Choice ready", $"{a.Name}: {new FileInfo(output).Length / 1048576.0:0.0} MB, {string.Join("+", groups.Select(g => Used(m, g, false).Length))} of {m.Bones.Length} bones, {m.Name}, {string.Join(" + ", parts.Select(p => p.Name))}, camera {string.Join(" + ", views.Select(p => p.Name))}, sounds {string.Join(" ", sounds.Select(s => $"{s.Name}@{s.At:0.0}"))}");
    }
}
