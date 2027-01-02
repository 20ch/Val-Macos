using System.Numerics;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// What a finisher does, by its own logic: the last kill of a round with some skins. The effect stands where the victim is, and its pieces are
// followed while they come, move, change their materials and go.
sealed partial class Script {
    public const float FinisherStep = 2 * Step;  // seconds between what is kept of each piece
    const float Waist = 95;  // cm from the feet to the middle of a body
    const int OfVictim = 299;  // 300 and on: the pieces

    public sealed class Prop {
        public string Name = "", Type = "", File = "", Anim = "";
        public bool Loops, Seen = true, Active = true, Gone;
        public string[] Worn = [];
        public int Who;
        public double[] At = [0, 0, 0], Turn = [0, 0, 0], Size = [1, 1, 1];
        public bool InWorld;  // the logic put it there, whatever it hangs from
        public Prop? On;
        public string Socket = "";  // the bone it hangs from; its place is then from there
        public float Began;
        public readonly List<(bool Seen, Matrix4x4 Place)> Frames = [];

        static Matrix4x4 Of(double[] t, double[] r, double[] s) {
            var q = new FRotator((float)r[0], (float)r[1], (float)r[2]).Quaternion();
            return Matrix4x4.CreateScale((float)s[0], (float)s[1], (float)s[2]) * Matrix4x4.CreateFromQuaternion(new((float)q.X, (float)q.Y, (float)q.Z, (float)q.W))
                * Matrix4x4.CreateTranslation((float)t[0], (float)t[1], (float)t[2]);
        }
        public Matrix4x4 Place => InWorld || On == null || Socket != "" ? Of(At, Turn, Size) : Of(At, Turn, Size) * On.Place;
        public bool IsSeen => Seen && !Gone;
    }

    public sealed record Loose(float T, string File, string Point, double[] Pos, double[] Spin, double[] Scale, string? On = null);  // a particle, on a bone of the victim or at "Root"; On: the piece whose bone it is

    public sealed class Finish {
        public List<Prop> Pieces = [];
        public List<Loose> Particles = [];
        public List<(float T, string Name)> Sounds = [];
        public List<(float T, object? All)> Lists = [];  // of particles, as the effects of a weapon write them
        public Dictionary<(int Who, int Place), List<State>> Numbers = [];
        public Dictionary<(int Who, int Place), string> Swaps = [];
        public string Victim = "";  // the montage of who dies
        public float Pace = 1, Hides = -1, Changes = -1;  // when its body goes, and when it changes of material
    }

    Finish? stage;
    readonly Dictionary<Thing, Prop> pieces = [];

    public Script(DefaultFileProvider game) {
        this.game = game;
        luck = n => 0;
    }

    static double[] V3(object? v, double[] otherwise) => v is double[] { Length: >= 3 } a ? [a[0], a[1], a[2]] : otherwise;
    static double[] Vector(FVector v) => [v.X, v.Y, v.Z];

    // also: the blueprints that one brings with it, when it is the server of the game who does.
    public Finish Finisher(string fxc, float until, params string[] also) {
        var r = stage = new Finish();
        Read(() => {
            person.V["mesh"] = new Thing("Mesh") { Who = OfVictim, Name = "Victim" };
            var player = Enters(fxc, r);
            var others = also.Select(x => Enters(x, r)).ToArray();
            var own = Stats.Inheritance(Stats.Standard(game, fxc)).ToList();
            r.Hides = Stats.Value(own, "HideCorpse") is false ? -1 : Stats.Num(own, "HideCorpseTime", -1);
            Call(player, "StartEffect", [person, new Thing("Context"), 0.0, true]);
            foreach (var x in others) {
                Call(x, "ReceiveBeginPlay", []);
                Call(x, "StartEffect", [person, new Thing("Context"), 0.0, true]);
            }
            Keep();
            for (var i = 1; i < until / Step; i++) {
                Walk(Step);
                foreach (var x in others.Prepend(player)) if (Find(x.C!, "ReceiveTick") != null) Call(x, "ReceiveTick", [(double)Step]);
                if (i % 2 == 0) Keep();
            }
        });
        foreach (var (k, v) in paint) r.Swaps[k] = v;
        // what waits for the music of the game to be loud would start in every frame: here it comes now and then
        var often = new Dictionary<string, float>();
        r.Particles = [.. r.Particles.Where(x => {
            if (often.TryGetValue(x.File + x.Point, out var t) && x.T > t && x.T - t < .6f) return false;
            often[x.File + x.Point] = x.T;
            return true;
        })];
        // the effect stands in the middle of the body, and not at its feet: the ones that count on it put their pieces a meter lower
        if (r.Pieces.Any(q => q.On == null && q.Socket == "" && q.At[2] is > -105 and < -80)) {
            foreach (var q in r.Pieces.Where(q => q.Socket == ""))
                for (var i = 0; i < q.Frames.Count; i++) q.Frames[i] = (q.Frames[i].Seen, q.Frames[i].Place * Matrix4x4.CreateTranslation(0, 0, Waist));
            r.Particles = [.. r.Particles.Select(x => x is { Point: "Root", On: null } ? x with { Pos = [x.Pos[0], x.Pos[1], x.Pos[2] + Waist] } : x)];
        }
        stage = null;
        return r;
    }

    // A blueprint with its components, as they are in it.
    Thing Enters(string fxc, Finish r) {
        var player = new Thing("Eu") { C = Open(fxc) };
        var made = new Dictionary<string, Prop>(StringComparer.OrdinalIgnoreCase);
        var exports = player.C.Levels.SelectMany(l => l.Ex).ToArray();
        foreach (var e in exports.Where(e => e.Name.EndsWith("_GEN_VARIABLE"))) {
            var n = e.Name[..^"_GEN_VARIABLE".Length];
            var all = Stats.Inheritance(e);
            if (e.ExportType.StartsWith("Comp_FXC_PlayAnimation") && Stats.Package(Stats.Value(all, "3P_Animation")) is {} montage && r.Victim == "") {
                r.Victim = montage;
                r.Pace = Stats.Num(all, "3P_PlayRate", 1);
            }
            if (e.ExportType.StartsWith("Comp_FXC_AudioBasic") && Stats.Package(Stats.Value(all, "PlayOnStart")) is {} first) r.Sounds.Add((Stats.Num(all, "StartDelay", 0), first));
            // components that bring a model by themselves: what they will do is all in their numbers
            if (e.ExportType.StartsWith("Comp_FXC_") && Stats.Package(Stats.Value(all, "Anim Skeletal Mesh") ?? Stats.Value(all, "Spawned Mesh")) is {} brought) {
                float T(string name, float otherwise) => Stats.Num(all, name, otherwise);
                var whole = T("Anim Effect Length", 5);
                var b = made[n] = new Prop { Name = n, Type = "SkeletalMeshComponent", Who = 300 + r.Pieces.Count, File = brought };
                b.Anim = Stats.Package(Stats.Value(all, "Spawned Mesh Montage") ?? ((Stats.Value(all, "Anim Play Data") as FScriptStruct)?.StructType as FStructFallback)?.GetOrDefault<FPackageIndex?>("AnimToPlay")) ?? "";
                if ((Stats.Value(all, "Skeletal Mesh Material") as FPackageIndex)?.ResolvedObject?.GetPathName() is {} skin1) b.Worn = [.. Enumerable.Repeat(skin1, 16)];
                r.Pieces.Add(b);
                if (Stats.Package(Stats.Value(all, "Animation Audio")) is {} plays) r.Sounds.Add((T("Effect Spawn Delay", 0), plays));
                r.Lists.Add((T("Effect Spawn Delay", 0), Stats.Value(all, "Begin VFX Particle Info")));
                r.Lists.Add((T("Effect Spawn Delay", 0), Stats.Value(all, "Duration VFX Particle Info")));
                r.Lists.Add((whole, Stats.Value(all, "End VFX Particle Info")));
            }
            if (e.ExportType is not ("SkeletalMeshComponent" or "StaticMeshComponent" or "ParticleSystemComponent" or "SceneComponent" or "DecalComponent" or "SpringArmComponent") || made.ContainsKey(n)) continue;
            var q = made[n] = new Prop { Name = n, Type = e.ExportType, Who = 300 + r.Pieces.Count };
            q.File = Stats.Package(Stats.Value(all, "SkinnedAsset") ?? Stats.Value(all, "SkeletalMesh") ?? Stats.Value(all, "StaticMesh") ?? Stats.Value(all, "Template") ?? Stats.Value(all, "DecalMaterial")) ?? "";
            if (Stats.Value(all, "AnimationData") is FScriptStruct { StructType: FStructFallback play }) {
                q.Anim = Stats.Package(play.GetOrDefault<FPackageIndex?>("AnimToPlay")) ?? "";
                q.Loops = play.GetOrDefault("bSavedLooping", true);
            }
            q.Worn = [.. e.GetOrDefault<FPackageIndex[]>("OverrideMaterials", []).Select(m => m?.ResolvedObject?.GetPathName() ?? "")];
            q.At = Vector(e.GetOrDefault("RelativeLocation", FVector.ZeroVector));
            var t = e.GetOrDefault("RelativeRotation", FRotator.ZeroRotator);
            q.Turn = [t.Pitch, t.Yaw, t.Roll];
            q.Size = Vector(e.GetOrDefault("RelativeScale3D", FVector.OneVector));
            q.Seen = e.GetOrDefault("bVisible", true) && !e.GetOrDefault("bHiddenInGame", false);
            q.Active = e.GetOrDefault("bAutoActivate", true);
            r.Pieces.Add(q);
            var thing = new Thing(q.Type == "ParticleSystemComponent" ? "Psc" : "Mesh") { Who = q.Who, Name = q.Type == "ParticleSystemComponent" ? q.File : n };
            pieces[thing] = q;
            player.V[n] = thing;
            if (q is { Type: "ParticleSystemComponent", Active: true, Seen: true, File: not "" }) Starts(q);
        }
        foreach (var node in exports.Where(e => e.ExportType == "SCS_Node"))
            if (Brief(node.GetOrDefault<FPackageIndex?>("ComponentTemplate")) is {} mine && made.TryGetValue(mine, out var hangs)) {
                if (node.GetOrDefault<FName>("AttachToName").Text is { Length: > 0 } bone and not "None") hangs.Socket = bone;
                // the one it hangs from may be of the blueprint it comes from
                if (made.TryGetValue(node.GetOrDefault<FName>("ParentComponentOrVariableName").Text, out var up)) hangs.On ??= up;
            }
        foreach (var node in exports.Where(e => e.ExportType == "SCS_Node"))
            if (Brief(node.GetOrDefault<FPackageIndex?>("ComponentTemplate")) is {} above && made.TryGetValue(above, out var holds))
                foreach (var child in node.GetOrDefault<FPackageIndex[]>("ChildNodes", []))
                    if (Brief(child?.Load()?.GetOrDefault<FPackageIndex?>("ComponentTemplate")) is {} down && made.TryGetValue(down, out var held)) held.On = holds;
        return player;

        static string? Brief(FPackageIndex? i) => i?.Name is { } n && n.EndsWith("_GEN_VARIABLE") ? n[..^"_GEN_VARIABLE".Length] : null;
    }

    void Starts(Prop q) {
        q.Began = clock;
        Matrix4x4.Decompose(q.Place, out var s, out var t, out var p);
        stage!.Particles.Add(new(clock, q.File, "Root", [p.X, p.Y, p.Z], [t.X, t.Y, t.Z, t.W], [s.X, s.Y, s.Z]));
    }

    void Keep() {
        foreach (var q in stage!.Pieces) q.Frames.Add((q.IsSeen, q.Place));
        foreach (var (k, v) in now.Where(x => x.Key.Item1 >= OfVictim)) {
            if (!stage.Numbers.TryGetValue(k, out var l)) stage.Numbers[k] = l = [];
            while (l.Count < stage.Pieces.FirstOrDefault()?.Frames.Count - 1) l.Add(v.Copy());
            l.Add(v.Copy());
        }
    }

    // The calls that only mean something here. False: as in any other effect.
    bool OnStage(string name, Thing? owner, Func<int, object?> P, Action<int, object?> gives, int count, out object? r) {
        r = null;
        double? D(int i) => N(P(i));
        if (owner != null && pieces.TryGetValue(owner, out var q)) {
            switch (name) {
                case "SetVisibility": q.Seen = Yes(P(0)); return true;
                case "SetHiddenInGame": q.Seen = !Yes(P(0)); return true;
                case "K2_DestroyComponent" or "DestroyComponent": q.Gone = true; return true;
                case "SetActive" or "Activate" or "ActivateSystem":
                    if ((name != "SetActive" || Yes(P(0))) && q is { Type: "ParticleSystemComponent", File: not "" } && !q.Active) Starts(q);  // some ask for it in every frame
                    q.Active = name != "SetActive" || Yes(P(0));
                    return true;
                case "Deactivate" or "DeactivateSystem" or "DeactivateImmediate": q.Active = false; return true;
                case "SetTemplate": q.File = (P(0) as Thing)?.Name.Split('.')[0] ?? q.File; return true;
                case "PlayAnimation" or "SetAnimation" or "OverrideAnimationData":
                    q.Anim = (P(0) as Thing)?.Name.Split('.')[0] ?? q.Anim;
                    if (name != "SetAnimation") q.Loops = Yes(P(1));
                    q.Began = clock;
                    return true;
                case "SetSkeletalMesh" or "SetSkinnedAssetAndUpdate" or "SetStaticMesh" or "SetSkeletalMeshAsset":
                    q.File = (P(0) as Thing)?.Name.Split('.')[0] ?? q.File;
                    return true;
                case "K2_GetComponentLocation":
                    r = new double[] { q.Place.Translation.X, q.Place.Translation.Y, q.Place.Translation.Z };
                    return true;
                case "K2_GetComponentRotation": r = (double[])q.Turn.Clone(); return true;
                case "K2_GetComponentScale": r = (double[])q.Size.Clone(); return true;
                case "K2_SetRelativeLocation": q.At = V3(P(0), q.At); return true;
                case "K2_SetWorldLocation": q.At = V3(P(0), q.At); q.InWorld = true; return true;
                case "K2_SetRelativeRotation": q.Turn = V3(P(0), q.Turn); return true;
                case "K2_SetWorldRotation": q.Turn = V3(P(0), q.Turn); return true;
                case "K2_SetRelativeLocationAndRotation" or "K2_SetWorldLocationAndRotation": q.At = V3(P(0), q.At); q.Turn = V3(P(1), q.Turn); return true;
                case "K2_AddLocalOffset" or "K2_AddRelativeLocation" or "K2_AddWorldOffset": q.At = [.. q.At.Zip(V3(P(0), [0, 0, 0]), (a, b) => a + b)]; return true;
                case "K2_AddRelativeRotation" or "K2_AddLocalRotation" or "K2_AddWorldRotation": q.Turn = [.. q.Turn.Zip(V3(P(0), [0, 0, 0]), (a, b) => a + b)]; return true;
                case "SetRelativeScale3D" or "SetWorldScale3D": q.Size = V3(P(0), q.Size); return true;
                case "K2_AttachToComponent" when P(0) is Thing to:
                    q.Socket = P(1) as string is { } s0 and not "None" ? s0 : "";
                    q.On = pieces.GetValueOrDefault(to);
                    if (q.On == null && to.Who != OfVictim) q.Socket = "";
                    return true;
                case "GetAnimInstance" or "GetChildrenComponents" or "GetOwner": return false;
            }
        }
        if (name is "SetScalarParameterValueOnMaterials" or "SetVectorParameterValueOnMaterials" && owner is { Who: >= OfVictim } && P(0) is string pair) {
            for (var i = 0; i < 16; i++) Number1(owner.Who, i, name, pair, P(1), false);
            return true;
        }
        switch (name) {
            case "GetCosmeticMesh3P" or "GetMesh" or "GetMesh3P" when owner?.Type == "Person": r = person.V["mesh"]; return true;
            case "K2_GetActorLocation" when owner?.Type == "Person": r = new double[] { 0, 0, 0 }; return true;
            case "K2_GetActorLocation" when owner?.Type is "Eu": r = new double[] { 0, 0, 0 }; return true;
            case "K2_GetActorLocation" when owner?.Type is "Context": r = new double[] { 600, 0, 0 }; return true;
            case "K2_GetActorRotation" when owner?.Type is "Person" or "Eu": r = new double[] { 0, 0, 0 }; return true;
            case "K2_GetComponentLocation" when owner?.Who == OfVictim: r = new double[] { 0, 0, 0 }; return true;
            case "K2_GetComponentRotation" when owner?.Who == OfVictim: r = new double[] { 0, 0, 0 }; return true;
            case "GetSocketLocation": r = new double[] { 0, 0, 110 }; return true;
            case "SetHiddenInGame" or "SetVisibility" when owner?.Who == OfVictim:
                if (Yes(P(0)) == (name == "SetHiddenInGame")) stage!.Hides = stage.Hides < 0 ? clock : Math.Min(stage.Hides, clock);
                return true;
            case "MakeRotator": r = new[] { D(1) ?? 0, D(2) ?? 0, D(0) ?? 0 }; return true;
            case "BreakRotator": {
                    var v = V3(P(0), [0, 0, 0]);
                    gives(1, v[2]);
                    gives(2, v[0]);
                    gives(3, v[1]);
                    return true;
                }
            case "RandomRotator": r = new double[] { 0, 0, 0 }; return true;
            case "MakeTransform": r = new Thing("Data") { V = { ["Translation"] = V3(P(0), [0, 0, 0]), ["Rotation"] = V3(P(1), [0, 0, 0]), ["Scale3D"] = V3(P(2), [1, 1, 1]) } }; return true;
            case "VSize": r = Math.Sqrt(V3(P(0), [0, 0, 0]).Sum(x => x * x)); return true;
            case "Multiply_VectorFloat": r = V3(P(0), [0, 0, 0]).Select(x => x * (D(1) ?? 1)).ToArray(); return true;
            case "FInterpTo": r = (D(0) ?? 0) + ((D(1) ?? 0) - (D(0) ?? 0)) * Math.Clamp((D(2) ?? 0) * (D(3) ?? 0), 0, 1); return true;
            case "VInterpTo" or "RInterpTo": {
                    double[] a = V3(P(0), [0, 0, 0]), b = V3(P(1), a);
                    var f = Math.Clamp((D(2) ?? 0) * (D(3) ?? 0), 0, 1);
                    r = a.Zip(b, (x, y) => x + (y - x) * f).ToArray();
                    return true;
                }
            case "LineTraceSingle" or "BoxTraceSingle": r = false; return true;
            case "SpawnEmitterAtLocation" or "SpawnEmitterAttached": {
                    var far = name == "SpawnEmitterAttached";
                    var at = far ? 0 : 1;
                    if (P(at) is not Thing { Type: "File", Name: {} file }) return true;
                    file = file.Split('.')[0];
                    var place = new Prop { Type = "ParticleSystemComponent", File = file, Who = 300 + stage!.Pieces.Count };
                    var thing = new Thing("Psc") { Who = place.Who, Name = file };
                    pieces[thing] = place;
                    if (far) {
                        var on = P(1) as Thing;
                        var point = on?.Who == OfVictim ? P(2) as string is { } w and not "None" ? w : "Ground" : "Root";
                        place.At = V3(P(3), [0, 0, 0]);
                        place.Turn = V3(P(4), [0, 0, 0]);
                        place.Size = V3(P(5), [1, 1, 1]);
                        if (on != null && pieces.TryGetValue(on, out var holder)) {
                            place.On = holder;
                            if (holder.Type == "SkeletalMeshComponent") {
                                stage.Particles.Add(new(clock, file, P(2) as string is { } at2 and not "None" ? at2 : "Root", place.At, place.Turn, place.Size, holder.Name));
                                r = thing;
                                return true;
                            }
                        }
                        if (point == "Root") Starts(place);
                        else stage.Particles.Add(new(clock, file, point, place.At, place.Turn, place.Size));
                    } else {
                        place.At = V3(P(2), [0, 0, 0]);
                        place.Turn = V3(P(3), [0, 0, 0]);
                        place.Size = V3(P(4), [1, 1, 1]);
                        Starts(place);
                    }
                    r = thing;
                    return true;
                }
            case "PostAkEvent" or "PostAssociatedAkEvent" or "PostAkEventAtLocation" or "PostEvent":
                foreach (var x in new[] { owner, P(0) as Thing })
                    if (x is { Type: "Sound" or "File", Name: {} what } && what.Contains("Play_")) {
                        stage!.Sounds.Add((clock, what.Split('.')[0]));
                        break;
                    }
                r = 1.0;
                return true;
        }
        return false;
    }
}
