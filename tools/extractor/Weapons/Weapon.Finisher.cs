using System.Numerics;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// The finisher of a skin: what the last kill of a round brings where the victim was. One file for each, in data/finishers, and a list with the one of
// each color of each skin.
sealed partial class Weapon {
    // "TRF2"; textures; materials; paints; second the body goes (below 0: it stays), seconds it all lasts and whether it stays as it is at the end; whether the victim has its own clip,
    // how fast it goes and the clip, for each of the two bodies of Bot.bot; seconds between what is kept of each piece; pieces: the bone it hangs from, whether it has bones,
    // its model (with bones: the whole skeleton, the model in parts, whether it repeats the last of its clips, when they start and the clips, one after the other), and for each step
    // whether it is seen and its place; materials that change: which one, and its numbers in each step; effects; when each one starts; sounds, and when.
    const string FinisherMark = "TRF2";
    const float FinisherLasts = 9;

    static string FinisherName(string fxc) => Brief(fxc).Replace("FXC_Finisher_", "", StringComparison.OrdinalIgnoreCase).Replace("_Victim", "");

    // Each color of each skin with a finisher: its name, and the blueprint of it.
    static IEnumerable<(string Color, string Fxc)> FinishersOf(DefaultFileProvider game, string data) {
        foreach (var l in Directory.GetFiles(data, "*.skins").Order().SelectMany(File.ReadAllLines).Select(x => x.Split('\t')).Where(x => x.Length == 3))
            foreach (var from in new[] { l[1], l[2] })
                if (Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, from)), "FXC Victim Finisher")) is { } fxc) {
                    yield return (Brief(l[1]), fxc);
                    break;
                }
    }

    public static int FinisherList(DefaultFileProvider game, string data) {
        var folder = Directory.CreateDirectory(Path.Combine(data, "finishers")).FullName;
        var all = FinishersOf(game, data).DistinctBy(x => x.Color).ToArray();
        File.WriteAllLines(Path.Combine(folder, "list.txt"), all.Select(x => $"{x.Color}\t{FinisherName(x.Fxc)}\t{x.Fxc}"));
        Log.Step("Finishers", $"{all.Length} colors with {all.Select(x => x.Fxc).Distinct().Count()} finishers");
        return all.Length > 0 ? 0 : 1;
    }

    public static int Finisher(DefaultFileProvider game, string data, string name) {
        var line = File.ReadLines(Path.Combine(data, "finishers", "list.txt")).Select(x => x.Split('\t')).FirstOrDefault(x => x[1] == name) ?? throw new InvalidDataException("no skin has this finisher");
        new Weapon(game, ofPerson: true).WriteFinisher(line[2], Path.Combine(data, "finishers", name + ".finisher"));
        return 0;
    }

    // agent: how it is chosen is the same kind of blueprint, where it is the one that moves. What is written then is what it has in its hands and
    // around it, without the agent and the camera; nothing at all when there is none of it.
    void WriteFinisher(string fxc, string output, bool agent = false) {
        var lasts = agent ? 30 : FinisherLasts;
        mats.Largest = 1024;
        // three of them are a place of its own, which another blueprint has
        string[] places = [.. new[] { ("FXC_Finisher_CovenHandler", "FXC_Finisher_Coven_Ritual_Complete"), ("WhiteRoom", "WhiteRoom_Art"), ("DanceFloor", "DanceFloor_Art") }
            .Where(x => Brief(fxc).Contains(x.Item1)).Select(x => fxc.Replace(x.Item1, x.Item2)).Where(x => game.TryLoadPackage(x, out _))];
        var does = new Script(game).Finisher(fxc, lasts, places);
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        w.Write(does.Hides);
        w.Write(lasts);
        w.Write(agent ? 1 : 0);

        var bodies = Bodies.Select(Open).ToArray();
        bodies[1] = Like(bodies[0], bodies[1]);
        // what each animation shows and says while it plays. On: what goes before the names of its bones
        var notices = new List<(CUE4Parse.UE4.Assets.Exports.UObject From, string On, float T)>();
        void Listen(CUE4Parse.UE4.Assets.Exports.UObject clip, string on, float from, float pace) {
            foreach (var n in clip.GetOrDefault<FStructFallback[]>("Notifies", []))
                if ((n.GetOrDefault<FPackageIndex?>("Notify")?.Load() ?? n.GetOrDefault<FPackageIndex?>("NotifyStateClass")?.Load()) is { } notice)
                    notices.Add((notice, on, from + (n.GetOrDefault("LinkValue", 0f) + n.GetOrDefault("TriggerTimeOffset", 0f)) / Math.Max(pace, .1f)));
        }
        List<UAnimSequence> ClipsOf(string file, string on, float from, float pace) {
            var all = game.LoadPackage(file).GetExports().ToArray();
            foreach (var m in all.OfType<UAnimMontage>()) Listen(m, on, from, pace);
            List<UAnimSequence> clips = all.OfType<UAnimMontage>().FirstOrDefault() is { } whole ? agent ? Ordered(Parts(whole)) : [.. Parts(whole).Take(1)] : [.. all.OfType<UAnimSequence>().Take(1)];
            foreach (var clip in clips) {
                Listen(clip, on, from, pace);
                from += clip.SequenceLength / Math.Max(pace, .1f);
            }
            return clips;
        }
        var falls = does.Victim == "" || agent ? null : ClipsOf(does.Victim, "", 0, does.Pace).FirstOrDefault();
        var itself = does.Pieces.FirstOrDefault(q => q.Name == "SkeletalMesh");
        if (agent) {
            if (Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, fxc)), "MontageToPlay")) is { } arrives) ClipsOf(arrives, "", 0, 1);
            notices.RemoveAll(n => Stats.Value(Stats.Inheritance(n.From), "Event") != null);  // its own file has what it says
        }
        w.Write(falls == null ? 0 : 1);
        w.Write(does.Pace);
        if (falls != null) WriteClip(w, falls, bodies);

        w.Write(Script.FinisherStep);
        var pieces = does.Pieces.Where(q => q.Type is "SkeletalMeshComponent" or "StaticMeshComponent" && q.File.StartsWith("/Game/") && q.Frames.Any(f => f.Seen)).ToList();
        pieces.RemoveAll(q => q.File.Contains("TP_Core_") || agent && (q == itself || q.Name == "CameraRig"));  // the bodies of the others
        using var kept = new MemoryStream();
        var written = 0;
        foreach (var q in pieces)
            try {
                using var one = new MemoryStream();
                using var o = new BinaryWriter(one);
                string[] worn = [.. Enumerable.Range(0, 16).Select(k => does.Swaps.GetValueOrDefault((q.Who, k)) ?? q.Worn.ElementAtOrDefault(k) ?? "")];
                who = q.Who;
                // the bone it hangs from: of who falls, or of another piece
                Text(o, q.Socket == "" ? "" : q.On == null || q.On == itself ? q.Socket : pieces.IndexOf(q.On) is var up and >= 0 ? $"#{up}:{q.Socket}" : "");
                o.Write(q.Type == "SkeletalMeshComponent" ? 1 : 0);
                if (q.Type == "SkeletalMeshComponent") {
                    var m = Open(q.File);
                    o.Write(m.Bones.Length);
                    for (var i = 0; i < m.Bones.Length; i++) {
                        Text(o, m.Bones[i]);
                        o.Write(m.Parents[i]);
                        Write(o, m.Base[i]);
                    }
                    var groups = new List<HashSet<int>> { new() };
                    for (var k = 0; k < m.Mesh.LODModels!.First(l => !l.SkipLod).Sections.Length; k++) {
                        if (groups[^1].Count > 0 && Used(m, [.. groups[^1], k], false).Length > 250) groups.Add([]);
                        groups[^1].Add(k);
                    }
                    // one that only carries the effects, in the grey of the editor, is not drawn
                    var used = m.Mesh.LODModels!.First(l => !l.SkipLod).Sections.Select(x => worn[x.MaterialIndex] is { Length: > 0 } own ? own : m.Mesh.SkeletalMaterials[x.MaterialIndex].MaterialInterface?.ResolvedObject?.GetPathName() ?? "");
                    if (used.All(x => x == "" || x.Contains("lambert") || x.Contains("WorldGrid") || x.Contains("BasicShape"))) groups.Clear();
                    o.Write(groups.Count);
                    foreach (var g in groups) Write(o, m, worn, Used(m, g, false), g);
                    List<UAnimSequence> clips = q.Anim == "" ? [] : ClipsOf(q.Anim, $"#{written}:", q.Began, 1);
                    o.Write(q.Loops || clips.Count > 1 ? 1 : 0);
                    o.Write(q.Began);
                    o.Write(clips.Count);
                    foreach (var clip in clips) WriteClip(o, clip, [m]);
                } else WriteMagazine(o, q.File, worn, q.Who);
                who = 0;
                o.Write(q.Frames.Count);
                foreach (var (seen, place) in q.Frames) {
                    o.Write(seen ? 1 : 0);
                    for (var r = 0; r < 4; r++)
                        for (var c = 0; c < 3; c++) o.Write(place[r, c]);
                }
                kept.Write(one.ToArray());
                written++;
            } catch (Exception e) {
                owners.RemoveAll(x => x.Who == q.Who);
                who = 0;
                Log.Step("Notice", $"piece {q.Name} of {Brief(fxc)} not read: {e.Message}");
            }
        w.Write(written);
        w.Write(kept.ToArray());

        var changes = new List<(int Mat, float[][] Steps)>();
        foreach (var (whose, place, mat) in owners.Where(x => x.Who >= 300))
            if (does.Numbers.TryGetValue((whose, place), out var steps) && paints[mat]?.Rebuild is { } f) {
                float[][] all = [.. steps.Select(s => f(s.E, s.C))];
                if (all.Length > 0 && all.All(x => x.Length == all[0].Length) && (all.Any(x => !x.SequenceEqual(all[0])) || !all[0].SequenceEqual(f([], [])))) changes.Add((mat, all));
            }
        w.Write(changes.Count);
        foreach (var (mat, steps) in changes) {
            w.Write(mat);
            w.Write(steps.Length);
            w.Write(steps[0].Length);
            foreach (var n in steps.SelectMany(x => x)) w.Write(n);
        }

        var part = new Effects(game);
        var starts = new List<(string Action, float T)>();
        foreach (var q in does.Particles)
            try {
                var point = q.On == null ? q.Point : q.On == itself?.Name ? q.Point : pieces.FindIndex(x => x.Name == q.On) is var n and >= 0 ? $"#{n}:{q.Point}" : "Root";
                part.Newer($"f{starts.Count}.", q.File, point, q.Pos, q.Spin, q.Scale, 0, 0);
                starts.Add(($"f{starts.Count}.", q.T));
            } catch (Exception e) { Log.Step("Notice", $"effect {Brief(q.File)} not read: {e.Message}"); }
        foreach (var (t, list) in does.Lists)
            try { if (part.ListOf($"f{starts.Count}.", list) > 0) starts.Add(($"f{starts.Count}.", t)); }
            catch (Exception e) { Log.Step("Notice", $"effect of a piece not read: {e.Message}"); }
        foreach (var (notice, on, t) in notices)
            try {
                if (Stats.Package(Stats.Value(Stats.Inheritance(notice), "Event")) is { } said) does.Sounds.Add((t, said));
                if (part.Notice($"f{starts.Count}.", notice, on) > 0) starts.Add(($"f{starts.Count}.", t));
            } catch (Exception e) { Log.Step("Notice", $"effect of {notice.Name} not read: {e.Message}"); }
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);
        w.Write(starts.Count);
        foreach (var (action, t) in starts) {
            Text(w, action);
            w.Write(t);
        }
        var sounds = does.Sounds.DistinctBy(s => s.Name).ToArray();
        SaveSounds(game, w, [.. sounds.Select(s => Brief(s.Name))]);
        foreach (var s in sounds) w.Write(s.T);

        if (agent && written == 0 && starts.Count == 0) {
            File.Delete(output);
            return;
        }
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp))) {
            o.Write(System.Text.Encoding.ASCII.GetBytes(FinisherMark));
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            o.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Finisher ready", $"{Brief(fxc)}: {new FileInfo(output).Length / 1048576.0:0.0} MB, {written} of {pieces.Count} pieces, {changes.Count} materials that change, {starts.Count} effects, {sounds.Length} sounds, clip {falls?.Name}");
    }
}
