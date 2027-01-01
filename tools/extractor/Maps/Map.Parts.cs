using System.Numerics;
using System.Text;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Exports.Component;
using CUE4Parse.UE4.Assets.Exports.Component.StaticMesh;
using CUE4Parse.UE4.Assets.Exports.SkeletalMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// What moves or breaks in a map: doors with their switches, glass and plates. In the files they are closed and whole.
sealed partial class Map {
    sealed class Part {
        public required string Name;
        public Vector3 Opens;  // from how it is in the file to the other end; zero, and without a turn: it only breaks
        public float Turn;  // the same, around the vertical that goes through the hinge
        public Vector3 Hinge;
        public int Pace;  // how the way is spread over the time: 0 evenly, 1 the stone doors of Lotus, 2 the falling doors of Summit
        public float Starts;  // where each round starts: 0 as in the file, 1 at the other end
        // opens alone for whoever is in this box, and closes Delay seconds after nobody is; Out: only for who comes from behind (zero: for all)
        public Vector3 ZoneAt, ZoneHalf, Out;
        public float ZoneYaw, Delay;
        public int Starter = -1;  // goes to the other end when this part breaks
        public float OpenTime, CloseTime, Life, Wait;  // Wait: seconds until the switch works again
        public bool Touch;  // breaks when somebody goes through it
        public readonly List<Switch> Switches = [];
        public bool Door;
        public Matrix4x4 At = Matrix4x4.Identity;  // where its particles come out, closed
        public string Effect = "", Breaks = "", Opening = "", Opened = "", Closing = "", Closed = "";  // particles and sounds
        public readonly List<Vector3> Faces = [];
        public readonly List<(byte Who, byte Surface)> Who = [];  // of each triangle, as in the collision of the map
    }

    sealed class Switch {
        public required string Name;
        public Matrix4x4 At;  // where it is and how it is turned
        public int Lamp = -1, Lever = -1;  // its pieces
        public Vector3 Pivot, Axis;  // of the lever, in the world
        public float Angle, LeverTime;
    }

    readonly List<Part> parts = [];
    readonly Dictionary<string, int> partIndex = [];

    // The piece that blocks the way of a door is an actor of its own, hanging from it.
    static UObject? Whole(UObject? actor) {
        while (actor?.GetOrDefault<FPackageIndex?>("ParentComponent") is { IsNull: false } up) actor = up.Load()?.Outer?.Load();
        return actor;
    }

    static Vector3 V(FVector v) => new((float)v.X, (float)v.Y, (float)v.Z);
    static USceneComponent? Place(UObject actor, string which = "RootComponent") => actor.GetOrDefault<FPackageIndex?>(which)?.Load<USceneComponent>();
    static string SoundOf(UObject actor, string which) => actor.GetOrDefault<FPackageIndex?>(which)?.Name ?? "";

    int PartOf(USceneComponent c) {
        if (Whole(c.Outer?.Load()) is not {} actor) return -1;
        var type = actor.ExportType;
        // a part for each leaf of the doors that slide to the sides
        var leaf = type == "TimedDoorEvac_C";
        if (leaf ? c.Name is not ("Door1" or "Door2") : type is not ("WindowShield_C" or "RespawningDestructible_C" or "RespawningWallPlate_C"
            or "Drawbridge_C" or "DescentBox_v5_C" or "RespawningPlummetShootable_C")) return -1;
        var key = leaf ? $"{actor.Name}.{c.Name}" : actor.Name;
        if (partIndex.TryGetValue(key, out var i)) return i;
        var part = type switch {
            "WindowShield_C" => new Part { Name = key, Opens = V(actor.GetOrDefault("DoorOpen", FVector.ZeroVector)), Starts = 1, Door = true,
                Life = 500,  // it is in a component their logic creates, and the sounds in the effects it calls
                Breaks = "Play_HFX_Wood_Shutter_Crash_Debris", Opening = "Play_HFX_GarageDoor_Open_Start", Opened = "Play_HFX_GarageDoor_Open_End" },
            "Drawbridge_C" => new Part { Name = key, Turn = (float)actor.GetOrDefault("DoorOpen", new FRotator(0, -180, 0)).Yaw * MathF.PI / 180, Pace = 1,
                Hinge = InWorld(Place(actor, "Door")!).Translation, Opening = "Play_HFX_GarageDoor_Open_Start", Opened = "Play_HFX_GarageDoor_Open_End" },
            "DescentBox_v5_C" => new Part { Name = key, Opens = V(actor.GetOrDefault("FallingOffset", FVector.ZeroVector)), Pace = 2,
                Starter = Place(actor.GetOrDefault<FPackageIndex?>("PlummetShootable")!.Load()!) is {} target ? PartOf(target) : -1,
                Opening = "Play_HFX_GarageDoor_Open_Start", Opened = "Play_HFX_GarageDoor_Open_End" },
            "TimedDoorEvac_C" => Leaf(actor, (UStaticMeshComponent)c, key),
            _ => new Part { Name = key, Life = actor.GetOrDefault<FPackageIndex?>("HealthSection")?.Load()?.GetOrDefault("Life", 0f) ?? 0,
                Touch = actor.GetOrDefault("ShouldBreakOnOverlap", false), Effect = actor.GetOrDefault<FPackageIndex?>("DeathVFX")?.Name ?? "",
                Breaks = SoundOf(actor, "Ak Event Destruction") },
        };
        part.OpenTime = (float)actor.GetOrDefault(type == "DescentBox_v5_C" ? "DoorCloseTime" : "DoorOpenTime", 3.0);
        part.CloseTime = (float)actor.GetOrDefault("DoorCloseTime", 3.0);
        // the doors and the plates have a component just to say where they burst; the glass does it half its height above its own place
        if ((Place(actor, part.Door ? "DeathFXTransform" : "ExplosionAnchor") ?? Place(actor)) is {} from) part.At = Upright(InWorld(from));
        parts.Add(part);
        return partIndex[key] = parts.Count - 1;
    }

    // One half of the doors of Bind and Breeze that open alone.
    Part Leaf(UObject actor, UStaticMeshComponent c, string key) {
        var place = InWorld(Place(actor)!);
        var bounds = c.GetOrDefault<FPackageIndex?>("StaticMesh")!.Load<UStaticMesh>()!.RenderData!.Bounds!;
        Matrix4x4.Invert(place, out var back);
        // each one goes away from the middle
        var side = MathF.Sign(Vector3.Transform(Vector3.Transform(V(bounds.Origin), InWorld(c)), back).Y);
        var way = V(actor.GetOrDefault("DoorOpen", new FVector(0, -200, 0)));
        var first = c.Name == "Door1";
        var part = new Part { Name = key, Opens = Vector3.TransformNormal(new Vector3(0, MathF.Abs(way.Y) * side, 0), place),
            Delay = (float)actor.GetOrDefault("DelayBeforeClosing", 3.0),
            Opening = first ? SoundOf(actor, "DoorOpenStartSound") : "", Opened = first ? SoundOf(actor, "DoorOpenEndSound") : "",
            Closing = first ? SoundOf(actor, "DoorCloseStartSound") : "", Closed = first ? SoundOf(actor, "DoorCloseEndSound") : "" };
        if (Place(actor, "Trigger") is {} trigger) {
            var m = InWorld(trigger);
            var half = V(trigger.GetOrDefault("BoxExtent", new FVector(16, 32, 16)));
            part.ZoneAt = m.Translation;
            part.ZoneHalf = half * new Vector3(new Vector3(m.M11, m.M12, m.M13).Length(), new Vector3(m.M21, m.M22, m.M23).Length(), new Vector3(m.M31, m.M32, m.M33).Length());
            part.ZoneYaw = MathF.Atan2(m.M12, m.M11);
        }
        if (!actor.GetOrDefault("bCanOpenFromEitherSide", false)) part.Out = Vector3.Normalize(new Vector3(place.M11, place.M12, place.M13));
        return part;
    }

    // Without the size: particles do not grow with what bursts.
    static Matrix4x4 Upright(Matrix4x4 m) {
        for (var i = 0; i < 3; i++) {
            var row = Vector3.Normalize(new Vector3(m[i, 0], m[i, 1], m[i, 2]));
            (m[i, 0], m[i, 1], m[i, 2]) = (row.X, row.Y, row.Z);
        }
        return m;
    }

    // What glows with the life of the part: the door that rolls and the plates (Emissive Mult of their materials).
    static bool ShowsLife(USceneComponent c) => c.Outer?.Load()?.ExportType switch {
        "WindowShield_C" => c.Name == "DoorPiece1",
        "RespawningWallPlate_C" => c.Name == "GameObjectMesh",
        _ => false,
    };

    static bool IsSwitch(UObject actor) => actor.ExportType.StartsWith("Switch_BlackMarket") || actor.ExportType == "Switch_HiddenTemple_C";

    // The lamp of a switch is in its box, and the lever is a model with one bone.
    void SwitchPiece(USceneComponent c, int piece) {
        if (c.Outer?.Load() is not {} actor || !IsSwitch(actor)) return;
        foreach (var s in ReadSwitch(actor)) s.Lamp = piece;
    }

    void ReadLever(USceneComponent c) {
        if (c.Outer?.Load() is not {} actor || !IsSwitch(actor)
            || c.GetOrDefault<FPackageIndex?>("SkeletalMesh")?.Load<USkeletalMesh>() is not {} mesh
            || c.GetOrDefault<FStructFallback?>("AnimationData")?.GetOrDefault<FPackageIndex?>("AnimToPlay")?.Load<UAnimSequence>() is not {} turn
            || Weapon.TurningProp(game, mesh, turn) is not {} prop) return;
        var name = mesh.GetPathName();
        if (!meshIndex.TryGetValue(name, out var i)) {
            meshes.Add(new Mesh { Name = name, Pos = prop.Pos, Nor = prop.Nor, Uv = prop.Uv, LightUv = new Vector2[prop.Uv.Length], Colors = -1,
                Idx = prop.Idx, Sections = [.. prop.Sections.Select(s => new Section(s.Material, s.Start, s.Total))], Materials = prop.Materials });
            meshIndex[name] = i = meshes.Count - 1;
        }
        var world = InWorld(c);
        foreach (var s in ReadSwitch(actor)) {
            s.Lever = pieces.Count;
            s.Pivot = Vector3.Transform(prop.Pivot, world);
            s.Axis = Vector3.Normalize(Vector3.TransformNormal(prop.Axis, world));
            s.Angle = prop.Angle;
            s.LeverTime = prop.Seconds;
        }
        pieces.Add(new Piece(i, world, [.. prop.Materials.Select(Material)], -1, null, Vector4.Zero, new Vector4[4], null, new byte[prop.Materials.Length]));
    }

    readonly Dictionary<string, List<Switch>> switches = [];  // by actor: one for each door it opens

    // The switches point to the doors they open.
    List<Switch> ReadSwitch(UObject actor) {
        if (!IsSwitch(actor)) return [];
        if (switches.TryGetValue(actor.Name, out var known)) return known;
        var mine = switches[actor.Name] = [];
        foreach (var target in actor.GetOrDefault<FPackageIndex[]>("InteractableObjects", []))
            if (target.Load() is {} door && Place(door) is {} root && PartOf(root) is var i and >= 0 && Place(actor) is {} place) {
                var s = new Switch { Name = actor.Name, At = InWorld(place) };
                mine.Add(s);
                parts[i].Switches.Add(s);
                parts[i].Wait = (float)actor.GetOrDefault("TimeBetweenPresses", 5.0);
            }
        return mine;
    }

    sealed record Rope(Matrix4x4 Box, Vector3 Half, float Run, float Walk, bool Carries, List<Vector3> Way);
    sealed record Portal(Vector3 At, float Yaw, Vector3 Half, Vector3 To, float ToYaw);
    readonly List<Rope> ropes = [];
    readonly List<Portal> portals = [];
    readonly List<(string Name, Matrix4x4 At)> lasting = [];  // the particles of the doors of light, by name (Weapon.Impacts has them)

    // The ropes one climbs and the cables one rides, and the doors of light of Bind.
    void ReadWays(UObject actor) {
        if (actor is USceneComponent c && actor.ExportType == "ParticleSystemComponent" && actor.GetOrDefault<FPackageIndex?>("Template")?.Name is {} name
            && name.StartsWith("Teleporter")) {
            lasting.Add((name, InWorld(c)));
            // the sheet itself is a model among the particles, with what is seen of the other place
            const string folder = "/Game/Environment/Duality/VFX/Teleporter/";
            if (!name.EndsWith("_Edge") && game.TryLoadPackageObject<UStaticMesh>($"{folder}Meshes/Telep_Portal.Telep_Portal", out var sheet) && LoadMesh(sheet) is var i and >= 0) {
                var seen = $"{folder}Materials/0_Telep_Portal_" + (name.EndsWith("_Red") ? "Red.0_Telep_Portal_Red" : "Inst.0_Telep_Portal_Inst");
                pieces.Add(new Piece(i, InWorld(c), [.. meshes[i].Materials.Select(_ => Material(seen))], -1, null, Vector4.Zero, new Vector4[4], null, new byte[meshes[i].Materials.Length]));
            }
        }
        if (actor.ExportType is "BP_RopeAscender_C" or "BP_RopeAscender_Auto_C") {
            if (Place(actor, "UsableVolume") is not {} box || Place(actor, "Spline") is not {} spline) return;
            var points = spline.GetOrDefault<FStructFallback?>("SplineCurves")?.GetOrDefault<FStructFallback?>("Position")?.GetOrDefault<FStructFallback[]>("Points", []) ?? [];
            if (points.Length < 2) return;
            var m = InWorld(spline);
            Vector3 Of(int i, string what) => V(points[i].GetOrDefault(what, FVector.ZeroVector));
            var way = new List<Vector3>();
            for (var i = 0; i + 1 < points.Length; i++) {
                Vector3 a = Of(i, "OutVal"), b = Of(i + 1, "OutVal"), l = Of(i, "LeaveTangent"), r = Of(i + 1, "ArriveTangent");
                var steps = Math.Clamp((int)((b - a).Length() / 15), 2, 200);
                for (var k = i == 0 ? 0 : 1; k <= steps; k++) {
                    float t = k / (float)steps, t2 = t * t, t3 = t2 * t;
                    way.Add(Vector3.Transform(a * (2 * t3 - 3 * t2 + 1) + l * (t3 - 2 * t2 + t) + b * (3 * t2 - 2 * t3) + r * (t3 - t2), m));
                }
            }
            ropes.Add(new Rope(InWorld(box), V(box.GetOrDefault("BoxExtent", new FVector(128, 128, 500))), (float)actor.GetOrDefault("RunSpeed", 675.0),
                (float)actor.GetOrDefault("WalkSpeed", 345.0), actor.ExportType.Contains("Auto"), way));
        } else if (actor.ExportType == "Teleporter_C" && Place(actor, "Mesh") is {} sheet && Place(actor) is {} root
            && actor.GetOrDefault<FPackageIndex?>("TeleportTo")?.Load() is {} target && Place(target) is {} to) {
            var bounds = sheet.GetOrDefault<FPackageIndex?>("StaticMesh")!.Load<UStaticMesh>()!.RenderData!.Bounds!;
            Matrix4x4 m = InWorld(sheet), t = InWorld(to), r = InWorld(root);
            portals.Add(new Portal(Vector3.Transform(V(bounds.Origin), m), MathF.Atan2(r.M12, r.M11),
                V(bounds.BoxExtent) * new Vector3(new Vector3(m.M11, m.M12, m.M13).Length(), new Vector3(m.M21, m.M22, m.M23).Length(), new Vector3(m.M31, m.M32, m.M33).Length()),
                t.Translation, MathF.Atan2(t.M12, t.M11)));
        }
    }

    // How many; each: name, movement (way, turn, hinge, pace, where it starts), times, life, breaks on touch, if it is a door, the box that opens it, what
    // starts it, its switches (the place of each, the pieces of its lamp and of its lever, and how the lever turns), where its particles come out, effect and
    // sounds by name, its pieces (and whether each shows its life), its triangles with who they stop and their surface. Then the sounds, as in the weapons,
    // each voice with its volume by distance. Then the ropes, the doors of light and the particles of these.
    void SaveParts(BinaryWriter w) {
        void Text(string s) {
            var b = Encoding.UTF8.GetBytes(s);
            w.Write(b.Length);
            w.Write(b);
        }
        void V3(Vector3 v) {
            w.Write(v.X);
            w.Write(v.Y);
            w.Write(v.Z);
        }
        void M(Matrix4x4 m) {
            for (var l = 0; l < 4; l++)
                for (var c = 0; c < 4; c++) w.Write(m[l, c]);
        }
        w.Write(parts.Count);
        for (var i = 0; i < parts.Count; i++) {
            var p = parts[i];
            Text(p.Name);
            V3(p.Opens);
            w.Write(p.Turn);
            V3(p.Hinge);
            w.Write(p.Pace);
            w.Write(p.Starts);
            foreach (var x in new[] { p.OpenTime, p.CloseTime, p.Wait, p.Life }) w.Write(x);
            w.Write(p.Touch ? 1 : 0);
            w.Write(p.Door ? 1 : 0);
            V3(p.ZoneAt);
            V3(p.ZoneHalf);
            w.Write(p.ZoneYaw);
            V3(p.Out);
            w.Write(p.Delay);
            w.Write(p.Starter);
            w.Write(p.Switches.Count);
            foreach (var q in p.Switches) {
                M(q.At);
                w.Write(q.Lamp);
                w.Write(q.Lever);
                V3(q.Pivot);
                V3(q.Axis);
                w.Write(q.Angle);
                w.Write(q.LeverTime);
            }
            M(p.At);
            foreach (var s in new[] { p.Effect, p.Breaks, p.Opening, p.Opened, p.Closing, p.Closed }) Text(s);
            var own = Enumerable.Range(0, pieces.Count).Where(k => pieces[k].Part == i).ToArray();
            w.Write(own.Length);
            foreach (var k in own) {
                w.Write(k);
                w.Write(pieces[k].ShowsLife ? 1 : 0);
            }
            w.Write(p.Who.Count);
            foreach (var v in p.Faces) V3(v);
            foreach (var (who, surface) in p.Who) {
                w.Write(who);
                w.Write(surface);
            }
        }
        string[] ofRopes = ["Play_MVT_Ascender_Attach", "Play_MVT_Ascender_Detach"], ofPortals = ["Play_Teleporter_CharacterTeleport_1P"];
        Weapon.SaveSounds(game, w, [.. parts.SelectMany(p => new[] { p.Breaks, p.Opening, p.Opened, p.Closing, p.Closed }).Where(s => s != "")
            .Concat(ropes.Count > 0 ? ofRopes : []).Concat(portals.Count > 0 ? ofPortals : []).Distinct()], true);
        w.Write(ropes.Count);
        foreach (var r in ropes) {
            M(r.Box);
            V3(r.Half);
            w.Write(r.Run);
            w.Write(r.Walk);
            w.Write(r.Carries ? 1 : 0);
            w.Write(r.Way.Count);
            foreach (var v in r.Way) V3(v);
        }
        w.Write(portals.Count);
        foreach (var p in portals) {
            V3(p.At);
            w.Write(p.Yaw);
            V3(p.Half);
            V3(p.To);
            w.Write(p.ToYaw);
        }
        w.Write(lasting.Count);
        foreach (var (name, at) in lasting) {
            Text(name);
            M(at);
        }
    }
}
