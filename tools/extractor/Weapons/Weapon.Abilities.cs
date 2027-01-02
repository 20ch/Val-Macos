using System.Numerics;
// What is seen and heard of the abilities of an agent. Goes only to the local data folder.
sealed partial class Weapon {
    // "TRJ4"; textures; materials; paints; bones of the arms and of what the ability holds in front of them (names,
    // parents and pose); how many things it holds, each one on the bone "Knife" and its number, and their model; for the hands while they hold something (the first word
    // of the name of its clips), the two springs the camera pulls (strength and damping) and the two sets of poses they blend (change per
    // second and degrees); clips: name,
    // seconds it takes to come in and to go out, times its speed, whether it repeats, on the arms and, if it has one, on what they hold;
    // events, which are the names the rules use (src/game/abilities): clip, sounds that stop, sounds that start and from where, effects it ends; effects,
    // with the action of the event they start with; sounds, each one with the seconds it takes to go, and each voice with how much its
    // volume varies, its volume by distance, the seconds it takes to come in, the cents it bends and its volume while the player looks
    // straight ahead and while turning; what the agent says: the events that bring it, its priority, the seconds before it and the
    // seconds it may wait for its turn, its sound and how much the volume of each voice varies.
    // An effect in the world has "@" and a number after the name, so that two of the same can end apart.
    const int InWorld = 4;
    sealed record AbilityClip(string Name, string Arms, string? Held = null, float Enters = 0, float Leaves = 0, float Rate = 1, bool Repeats = false);
    enum From { Self, Place, Thrown }
    sealed record AbilityEvent(string Name, string Clip = "", string[]? Starts = null, string[]? Stops = null, From From = From.Self,
        string[]? Ends = null);
    // Point: "Camera", "Ground" (the feet), "Held" (where it leaves the hands) or a bone of the arms; World: where the event says, and Ends turns it off.
    // Offset and Turn (pitch, yaw, roll): from that point; Lag: seconds before it starts
    sealed record AbilityEffect(string Action, string File, string Point = "Camera", float Ahead = 0, float Scale = 1, bool World = false,
        double[]? Offset = null, double[]? Turn = null, float Lag = 0);
    // from the EffectAbilityVOComponent of the ability, or from the voice component of the character
    sealed record AbilityLine(string Sound, string[] Events, int Priority, float Delay = 0, float Patience = 0);
    // Held and Alone: empty when nothing is held; then Panel is the material of what the ability builds, drawn on a square of 1 x 1
    sealed record AbilitySet(string Held, string Alone, int Many, AbilityClip[] Clips, AbilityEvent[] Events, AbilityEffect[] Effects, (string Name, string Equippable)[] Sways, string Tracer,
        AbilityLine[] Lines, string Panel = "");

    static AbilitySet Neon() {
        const string root = "/Game/Characters/Sprinter/S0/", c = root + "VFX/Ability_C/work/", q = root + "VFX/Ability_Q/work/", e = root + "VFX/Ability_E/work/", x = root + "VFX/Ability_X/work/";
        string Fp(string folder, string clip) => $"{root}{folder}/1P/Anims/FP_Sprinter_S0_{clip}";
        string S(string name) => "Play_Sprinter_" + name;
        double[] right = [-12, 0, 0], left = [12, 0, 0], turned = [180, 0, 0];
        return new("", "", 0,
        [
            new("lane", Fp("Ability_4", "4_Wall"), Enters: .1f), new("bolt", Fp("Ability_Q", "Q_Concuss"), Enters: .05f),
            new("run", Fp("Ability_E", "E_Equip"), Leaves: .2f),
            // under everything while she runs: the pose, and what is added to it
            new("sprint", Fp("Ability_E", "E_IdlePose"), Repeats: true), new("sprint.idle", Fp("Ability_E", "E_Idle"), Repeats: true),
            new("sprint.run", Fp("Ability_E", "E_Sprint_Add"), Repeats: true), new("sprint.walk", Fp("Ability_E", "E_Walk"), Repeats: true),
            new("sprint.jump", Fp("Ability_E", "E_Jump")), new("sprint.jumpland", Fp("Ability_E", "E_JumpLand")),
            .. "EWNS".Select(side => new AbilityClip("sprint.aim." + side, Fp("Ability_E", "E_Aim_" + side))),
            .. "EWNS".Select(side => new AbilityClip("sprint.aim2." + side, Fp("Ability_E", "E_Aim2_" + side))),
            new("cast", Fp("Ability_X", "X_Equip"), Leaves: .2f), new("again", Fp("Ability_X", "X_ReEquip"), Leaves: .15f),
            new("fire", Fp("Ability_X", "X_Fire"), Enters: .05f, Leaves: .1f, Repeats: true), new("stop", Fp("Ability_X", "X_StopFiring"), Enters: .05f, Leaves: .2f),
            new("empty", Fp("Ability_X", "X_NoFuel"), Enters: .05f, Leaves: .2f),
            new("beam", Fp("Ability_X", "X_IdlePose_Both"), Repeats: true), new("beam.idle", Fp("Ability_X", "X_Idle_Both"), Repeats: true),
            new("beam.run", Fp("Ability_X", "X_SprintAdd"), Repeats: true), new("beam.walk", Fp("Ability_X", "X_WalkAdd"), Repeats: true),
            new("beam.jump", Fp("Ability_X", "X_Jump")), new("beam.jumpland", Fp("Ability_X", "X_JumpLand")),
            .. new[] { "East", "West", "North", "South" }.Select(side => new AbilityClip("beam.aim." + side[0], Fp("Ability_X", "X_Aim_" + side))),
            .. new[] { "East", "West", "North", "South" }.Select(side => new AbilityClip("beam.aim2." + side[0], Fp("Ability_X", $"X_Aim_{side}_Rot"))),
        ],
        [
            new("lane.cast", "lane", [S("AbilC_Cast")]), new("lane.fly", "", [S("AbilC_Projectile")], From: From.Thrown),
            new("lane.land", "", Ends: ["lane.fly"]),
            new("lane.rise", "", [S("AbilC_Form_L"), S("AbilC_Loop_L")], From: From.Place), new("lane.fade", "", [S("AbilC_Decay_Longer_L")], [S("AbilC_Loop_L")], From.Place),
            new("bolt.cast", "bolt", [S("AbilQ_Cast")]), new("bolt.fly", "", [S("AbilQ_ProjectileLoop")], From: From.Thrown),
            new("bolt.bounce", "", [S("AbilQ_ProjectileBounce")], From: From.Place), new("bolt.end", "", null, [S("AbilQ_ProjectileLoop")], From.Place, ["bolt.fly"]),
            new("zone.wind", "", [S("AbilQ_SphereWindup")], From: From.Place), new("zone.burst", "", [S("AbilQ_SphereExplode")], [S("AbilQ_SphereWindup")], From.Place, ["zone.wind"]),
            new("sprint", "run", [S("AbilE_Cast"), S("Bar_Loop")]), new("sprint.end", "", null, [S("Bar_Loop")], Ends: ["sprint", "sprint.again"]),
            new("slide", "", [S("Slide")]), new("slide.end", "", Ends: ["slide"]),
            new("beam.cast", "cast", [S("AbilX_Cast")]), new("beam.again", "again", [S("AbilX_ReEquip")]),
            new("beam.fire", "fire", [S("AbilX_Loop_Start")]), new("beam.stop", "stop", [S("AbilX_Loop_Stop")], [S("AbilX_Loop_Start")], Ends: ["beam.fire"]),
            new("beam.empty", "empty", [S("AbilX_Ammo_Out")]), new("beam.over", "", Ends: ["beam.cast", "beam.fire"]),
        ],
        [
            new("lane.fly", c + "Sprinter_C_Projectile", World: true), new("lane.land", c + "Sprinter_C_WallImpact", World: true),
            new("lane.cast", c + "Sprinter_C_Cast_1P_Hand01", "R_Hand", Offset: right), new("lane.cast", c + "Sprinter_C_Cast_1P_Hand01", "L_Hand", Offset: left, Turn: turned),
            new("lane.cast", c + "Sprinter_C_Cast_1P_RArm01", "R_Elbow", Offset: [-15, 0, 0]), new("lane.cast", c + "Sprinter_C_Cast_1P_LArm01", "L_Elbow", Offset: [15, 0, 0], Turn: [0, 0, 180]),
            new("bolt.cast", q + "Sprinter_Q_Cast_1P_RHand01", "R_Hand", Offset: right), new("bolt.cast", q + "Sprinter_Q_Cast_1P_LHand01", "L_Hand", Offset: left, Turn: turned),
            new("bolt.cast", q + "Sprinter_Q_1P_MuzzleFlash01", Offset: [300, 60, -20], Turn: [0, -5, 0]),
            new("bolt.fly", q + "Sprinter_Q_Projectile", World: true), new("bolt.bounce", q + "Sprinter_Q_WallImpact", World: true), new("bolt.end", q + "Sprinter_Q_WallImpact", World: true),
            new("zone.wind", q + "Sprinter_Q_WindUp", Scale: 1.25f, World: true), new("zone.burst", q + "Sprinter_Q_Blast", Scale: 1.25f, World: true),
            new("sprint", e + "Sprinter_E_Equip_1P_RHand01", "R_Hand", Offset: right), new("sprint", e + "Sprinter_E_1P_Equip_Swoosh01", Offset: [15, 15, -17]),
            new("sprint", e + "Sprinter_E_1P_Whoosh_Forward"), new("sprint.again", e + "Sprinter_E_1P_Whoosh_Forward"),
            new("slide", e + "Sprinter_E_1P_Slide_Forward"),
            new("beam.cast", x + "Sprinter_X_1P_Equip_HUD01"), new("beam.cast", x + "Sprinter_X_Equip_1P_RHand01", "R_Hand", Offset: right), new("beam.cast", x + "Sprinter_X_Equip_1P_LHand01", "L_Hand", Offset: left),
            new("beam.cast", x + "Sprinter_X_Equip_1P_RArm01", "R_Elbow", Offset: [-15, 0, 0]),
            new("beam.cast", x + "Sprinter_X_Active_1P_Hand01", "R_Hand", Offset: right, Turn: turned, Lag: .5f), new("beam.cast", x + "Sprinter_X_Active_1P_Hand01", "L_Hand", Offset: left, Turn: [180, 0, 180], Lag: .5f),
            new("beam.fire", x + "Sprinter_X_1P_MuzzleFlash01", "R_Hand", Offset: right), new("beam.hit", x + "Sprinter_X_BeamHit", World: true),
            new("beam.empty", x + "Sprinter_X_OutOfAmmo_1P_LHand01", "R_Hand", Offset: [-8, 1, 0]),
        ], [("sprint", root + "Ability_E/Ability_Sprinter_E_Sprint_Production"), ("beam", root + "Ability_X/Gun_Sprinter_X_HeavyLightningGun_Production")], root + "Ability_X/Sprinter_X_Tracer_1P_Solo",
        [
            new("Play_VO_Sprinter_E04_AbilityCCast_01", ["lane.cast"], 1, .1f), new("Play_VO_Sprinter_E04_AbilityQCast_01", ["bolt.cast"], 1, .1f),
            new("Play_VO_Sprinter_E04_AbilityECast_01", ["sprint"], 1), new("Play_VO_Sprinter_E04_AbilityERunningLow", ["fuel.low"], 1),
            new("Play_VO_Sprinter_E04_AbilityEOutOfFuel_01", ["fuel.out"], 1, .25f), new("Play_VO_Sprinter_E04_AbilityXCast_01", ["beam.cast"], 4, .1f),
        ], root + "VFX/Materials/work/Sprinter_4_wallnew_Inst_Ally_Opaque");
    }


    static AbilitySet Jett() {
        const string root = "/Game/Characters/Wushu/S0/", vfx = root + "VFX/", x = root + "Ability_X/1P/";
        string Fp(string folder, string clip) => $"{root}{folder}/1P/Anims/FP_Wushu_S0_{clip}";
        string S(string name) => "Play_Wushu_" + name;
        AbilityClip Both(string name, string clip, float enters, float leaves, float rate = 1) =>
            new(name, Fp("Ability_X", "X_" + clip), $"{x}Anims/AB_Wushu_S0_X_{clip}", enters, leaves, rate);
        return new(x + "Models/AB_Wushu_S0_X_Skelmesh", x + "Models/AB_Wushu_S0_X_Staticmesh", 5,
        [
            new("smoke", Fp("Ability_4", "4_Smoke_Grenade_Intro")), new("smoke.hold", Fp("Ability_4", "4_Smoke_Loop"), Repeats: true),
            new("smoke.end", Fp("Ability_4", "4_Smoke_Grenade_Outro"), Enters: .2f),
            .. "EWNS".Select(side => new AbilityClip("smoke.aim." + side, Fp("Ability_4", "4_Aim" + side))),
            new("updraft", Fp("Ability_Q", "Q_CycloneBoost_Activate")),
            new("dash.forward", Fp("Ability_E", "E_DashN"), Leaves: .05f), new("dash.right", Fp("Ability_E", "E_DashE"), Leaves: .05f),
            new("dash.reverse", Fp("Ability_E", "E_DashS"), Leaves: .05f, Rate: 1.1f), new("dash.left", Fp("Ability_E", "E_DashW"), Leaves: .05f),
            Both("equip", "Equip", 0, .2f), Both("again", "Quick_Equip", 0, .2f, .75f), Both("back", "Quick_Equip", 0, .2f, 2.5f),
            .. Enumerable.Range(1, 5).Select(k => Both("throw" + k, $"Attack0{k}", k > 1 ? 0 : .05f, .2f)),
            new("burst", Fp("Ability_X", "X_RightClickAttack"), $"{x}Anims/AB_Wushu_S0_X_Attack05", 0, .2f),
            // under everything while they are out: the pose, and what is added to it
            new("held", Fp("Ability_X", "X_IdlePose"), $"{x}Anims/AB_Wushu_S0_X_Idle", Repeats: true),
            new("held.idle", Fp("Ability_X", "X_Idle"), Repeats: true),
            .. new[] { "Run", "Walk", "Jump", "Jumpland" }.Select(k => new AbilityClip("held." + k.ToLowerInvariant(), Fp("Ability_X", "X_" + k),
                $"{x}Anims/AB_Wushu_S0_X_Knives_{k}")),
            // what the spring of the camera blends: "Look" and "Look2" of the knives
            .. new[] { "Aim", "Aim2" }.SelectMany(set => "EWNS".Select(side => new AbilityClip($"held.{set.ToLowerInvariant()}.{side}",
                Fp("Ability_X", "X_" + set + side), $"{x}Anims/AB_Wushu_S0_X_Knives_{set}{side}"))),
        ],
        [
            new("smoke.throw", "smoke", [S("Grenade_Throw")]), new("smoke.letgo", "smoke.end"),
            new("smoke.fly", "", [S("Abil4_Projectile_Loop")], From: From.Thrown),
            new("smoke.open", "", [S("Grenade_PreExplode"), S("Grenade_Explode"), S("Grenade_Loop")], [S("Abil4_Projectile_Loop")], From.Place, ["smoke.fly"]),
            new("smoke.closes", "", [S("Grenade_Explode_Decay")], [S("Grenade_Loop")], From.Place, ["smoke.open"]),
            new("updraft", "updraft", [S("AbilQ_Cast")]),
            new("dash.prime", "", [S("AbilE_Cast_Start")]), new("dash.ready", "", [S("AbilE_Cast_Ready"), S("AbilE_Loop")], [S("AbilE_Cast_Start")], Ends: ["dash.prime"]),
            new("dash.warning", "", [S("AbilE_End_Warning")]), new("dash.over", "", [S("AbilE_End")], [S("AbilE_Loop")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.bonus", "", Ends: ["dash.ready"]),
            new("dash.forward", "dash.forward", [S("AbilE_Cast"), S("AbilE_Cast_Forward")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.reverse", "dash.reverse", [S("AbilE_Cast"), S("AbilE_Cast_Back")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.left", "dash.left", [S("AbilE_Cast"), S("AbilE_Cast_Strafe")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.right", "dash.right", [S("AbilE_Cast"), S("AbilE_Cast_Strafe")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.arrive", "", [S("AbilE_Arrive")]),
            new("glide.jump", "", [S("AbilP_Jump")]), new("glide.land", "", [S("AbilP_Land")]),
            new("glide.start", "", [S("AbilP_Glide")]), new("glide.end", "", null, [S("AbilP_Glide")], Ends: ["glide.start"]),
            new("knives.first", "equip", [S("AbilX_Equip_Main")]), new("knives.again", "again", [S("AbilX_Equip_FromWeapon")]),
            new("knives.back", "back", [S("AbilX_Equip_FromDash")]), // after a kill they are back with nothing seen or heard: the last throw goes on to its end
            .. Enumerable.Range(1, 5).Select(k => new AbilityEvent("knives.throw" + k, "throw" + k, [S("AbilX_Cast_Dagger")])),
            // the more knives are left, the bigger it sounds
            .. Enumerable.Range(1, 5).Select(k => new AbilityEvent("knives.burst" + k, "burst", [S("AbilX_Cast_Dagger_Multi#" + k)])),
        ],
        [
            new("smoke.fly", vfx + "Ability_C/Wushu_4_SmokeBall_Proj", World: true),
            new("smoke.open", vfx + "Ability_C/Wushu_4_SmokeBall_ALLY", Scale: 1.03f, World: true),
            new("smoke.ends", vfx + "Ability_C/Wushu_4_SmokeBall_Telegraph", Scale: 1.03f, World: true),
            new("smoke.closes", vfx + "Ability_C/Wushu_4_SmokeBall_Outro", Scale: 1.03f, World: true),
            new("updraft", vfx + "Ability_Q/Wushu_Q_1P_PopUpGround", "Ground"),
            new("dash.forward", vfx + "Ability_E/Wushu_E_1P_Forward", Ahead: 150), new("dash.left", vfx + "Ability_E/Wushu_E_1P_Left", Ahead: 150),
            new("dash.right", vfx + "Ability_E/Wushu_E_1P_Right", Ahead: 150), new("dash.reverse", vfx + "Ability_E/Wushu_E_1P_Reverse", Ahead: 150),
            new("dash.prime", ParticleNamed("Proto_HUD_WushuDashCharge1P_VFX")), new("dash.ready", ParticleNamed("Proto_HUD_WushuDashState1P_VFX")),
            new("dash.bonus", ParticleNamed("Proto_HUD_WushuDashEnd1P_VFX")),
            new("glide.start", vfx + "Ability_Passive/HUD_WushuGlide1P_VFX"),
            new("knives.first", vfx + "old/Wushu_X_1P_Equip"),
            .. Enumerable.Range(1, 5).Select(k => new AbilityEffect("knives.throw" + k, ParticleNamed("Wushu_X_1P_DaggerBurst"), "Held")),
            .. Enumerable.Range(1, 5).Select(k => new AbilityEffect("knives.burst" + k, ParticleNamed("Wushu_X_1P_DaggerBurst"), "Held")),
        ], [("held", root + "Ability_X/Ability_Wushu_X_Dagger_Production"), ("smoke", root + "Ability_4/Ability_Wushu_4_Smoke")], root + "Ability_X/Tracer_Wushu_X_Dagger_Production",
        [
            new("Play_VO_Wushu_GrenadeCast", ["smoke.throw"], 3, .1f), new("Play_VO_Wushu_AbilityQCast", ["updraft"], 1, .2f),
            new("Play_VO_Wushu_AbilityECast", ["dash.forward", "dash.reverse", "dash.left", "dash.right"], 1),
            new("Play_VO_Wushu_AbilityXCast", ["knives.first"], 4, .1f),
            // the knives thrown one by one have none
            new("Play_VO_Wushu_AbilityXExert", [.. Enumerable.Range(1, 5).Select(k => "knives.burst" + k)], 3),
            new("Play_VO_Wushu_UltReady", ["ultimate.ready"], 1, 0, 15),
        ]);
    }
    // The stretches of a wall, each one a square that stands on its lower side, 1 x 1, seen from both. The picture is as wide as the wall is tall (ours).
    void WritePanel(BinaryWriter w, string material) {
        const int Across = 2, Up = 8, Stretches = 36;
        const float Wide = 125f / 675;
        var paint = allReady.Count;
        w.Write(Stretches);
        for (var stretch = 0; stretch < Stretches; stretch++) {
        w.Write(1);
        Text(w, "Root");
        w.Write(-1);
        Write(w, new Pose(Quaternion.Identity, Vector3.Zero, Vector3.One));
        for (var i = 0; i < 16; i++) w.Write(i % 5 == 0 ? 1f : 0f);
        var points = (from z in Enumerable.Range(0, Up + 1) from x in Enumerable.Range(0, Across + 1) select (X: x / (float)Across, V: z / (float)Up)).ToArray();
        w.Write(points.Length);
        w.Write(Across * Up * 6);
        w.Write(1);
        foreach (var (x, v) in points) {
            foreach (var n in new[] { x - .5f, 0, v, 0, 1, 0, (stretch + x) * Wide, 1 - v }) w.Write(n);
            w.Write(0);
            foreach (var n in new[] { 1f, 0, 0, 0 }) w.Write(n);
        }
        foreach (var (x, v) in points) {
            // tangents, the four maps and the color, as Extra writes them
            foreach (var n in new[] { 1f, 0, 0, 0, 1, 0, 1 }) w.Write(n);
            for (var k = 0; k < 4; k++) foreach (var n in new[] { (stretch + x) * Wide, 1 - v }) w.Write(n);
            w.Write(0xffffffffu);
        }
        for (var z = 0; z < Up; z++)
            for (var x = 0; x < Across; x++) {
                var a = (uint)(z * (Across + 1) + x);
                foreach (var i in new[] { a, a + 1, a + Across + 1, a + 1, a + Across + 2, a + Across + 1 }) w.Write(i);
            }
        w.Write(paint);
        if (stretch == 0) Material(material, rigid: true);
        w.Write(0);
        w.Write(Across * Up * 6);
        }
    }
    // written by its name alone: looked for in the effects of the agent
    static string ParticleNamed(string name) => "?" + name;

    public void Abilities(string agent, string output) {
        mats.Largest = 1024;
        var set = agent == "Wushu" ? Jett() : agent == "Sprinter" ? Neon() : throw new InvalidDataException("no abilities known for " + agent);
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var arms = Open($"/Game/Characters/{agent}/S0/1P/Models/FP_{agent}_S0_Skelmesh");
        var held = set.Held == "" ? null : Open(set.Held);  // only bones: each thing in the hands is the same model, on its own one
        foreach (var m in new[] { arms, held }) {
            if (m == null) {
                w.Write(1);
                Text(w, "Root");
                w.Write(-1);
                Write(w, new Pose(Quaternion.Identity, Vector3.Zero, Vector3.One));
                continue;
            }
            w.Write(m.Bones.Length);
            for (var i = 0; i < m.Bones.Length; i++) {
                Text(w, m.Bones[i]);
                w.Write(m.Parents[i]);
                Write(w, m.Base[i]);
            }
        }
        w.Write(set.Many);
        if (set.Panel != "") WritePanel(w, set.Panel);
        else WriteMagazine(w, set.Alone == "" ? null : set.Alone, [], 10);
        w.Write(set.Sways.Length);
        foreach (var (name, equippable) in set.Sways) {
            Text(w, name);
            var sway = new Stats(game, equippable).ReadSway();
            foreach (var n in new[] { Names.StatSpring1, Names.StatSpring2, Names.Look1, Names.Look2 }) {
                float[] two = [.. sway.GetValueOrDefault(n, [0, 90]).Take(2)];
                Log.Step("Sway", $"{name}, {n}: {string.Join(" ", two)}");
                foreach (var v in two) w.Write(v);
            }
        }
        w.Write(set.Clips.Length);
        foreach (var c in set.Clips) {
            Text(w, c.Name);
            w.Write(c.Enters);
            w.Write(c.Leaves);
            w.Write(c.Rate);
            w.Write(c.Repeats ? 1 : 0);
            WriteClip(w, SequenceAt(c.Arms), [arms]);
            w.Write(c.Held == null ? 0 : 1);
            if (c.Held != null) WriteClip(w, SequenceAt(c.Held), [held!]);
        }
        var sounds = set.Events.SelectMany(e => (e.Starts ?? []).Concat(e.Stops ?? [])).Distinct().ToArray();
        w.Write(set.Events.Length);
        foreach (var e in set.Events) {
            Text(w, e.Name);
            Text(w, e.Clip);
            w.Write((int)e.From);
            foreach (var l in new[] { e.Stops ?? [], e.Starts ?? [] }) {
                w.Write(l.Length);
                foreach (var s in l) w.Write(Array.IndexOf(sounds, s));
            }
            w.Write(e.Ends?.Length ?? 0);
            foreach (var n in e.Ends ?? []) Text(w, n);
        }

        var part = new Effects(game);
        var vfx = game.Files.Keys.Where(f => f.Contains($"Characters/{agent}/", StringComparison.OrdinalIgnoreCase) && f.EndsWith(".uasset"))
            .GroupBy(f => Path.GetFileNameWithoutExtension(f), StringComparer.OrdinalIgnoreCase).ToDictionary(g => g.Key, g => g.First(), StringComparer.OrdinalIgnoreCase);
        foreach (var e in set.Effects) {
            var file = e.File;
            if (file[0] == '?') {
                if (!vfx.TryGetValue(file[1..], out var found)) {
                    Log.Step("Notice", "effect not found: " + file[1..]);
                    continue;
                }
                file = "/Game/" + found[(found.IndexOf("Content/") + 8)..^7];
            }
            foreach (var k in Enumerable.Range(0, e.World ? InWorld : 1))
                part.Newer(e.World ? $"{e.Action}@{k}" : e.Action, file, e.Point, e.Offset ?? [e.Ahead, 0, 0], e.Turn ?? [0, 0, 0, 1], [e.Scale, e.Scale, e.Scale], 0, e.Lag);
        }
        if (set.Tracer == "") Log.Step("Tracer", "none");
        else if (Tracers.Read(Stats.Inheritance(Stats.Standard(game, set.Tracer))) is {} tracer) {
            Log.Step("Tracer", tracer.ToString() + " " + string.Join(" ", tracer.Effects));
            part.Trace(Names.Tracer, tracer);
        } else Log.Step("Notice", "tracer without a beam: " + set.Tracer);
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);

        // reading a sound bank takes long: all of a kind come from the same reader
        Sounds reader = new(game) { Surface = 0, Whole = true };
        var actions = sounds.Concat(sounds.Select(s => "Stop" + s[4..])).ToDictionary(s => s, s => reader.Actions(s.Split('#')[0]));
        string[] numbers = ["one", "two", "three", "four", "five"];
        w.Write(sounds.Length);
        foreach (var name in sounds) {
            var parts = name.Split('#');
            if (parts.Length > 1) reader.Choices[Sounds.KnivesLeft] = Sounds.Hash(numbers[int.Parse(parts[1]) - 1]);
            var voices = reader.Voices(parts[0]).Where(v => v.Variants.Count > 0).ToList();
            var turns = name.EndsWith("AbilP_Glide") ? voices.Count : 0;
            voices.AddRange(voices.Take(turns).Select(Sounds.WhileTurning).ToList());
            var goes = actions.Values.SelectMany(a => a.Stops).Where(p => actions[name].Plays.Contains(p.Key)).Select(p => p.Value).DefaultIfEmpty().Max();
            Text(w, name);
            WriteVoices(w, voices);
            w.Write(goes);
            foreach (var (k, v) in voices.Index()) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
                foreach (var g in v.Curve) w.Write(g);
                w.Write(v.Enters);
                w.Write(v.Bends);
                w.Write(turns > 0 && k >= turns ? 0f : 1f);
                w.Write(turns > 0 && k < turns ? 0f : 1f);
            }
            Log.Step("Sound", $"{name}: {string.Join(", ", voices.Select(v => $"{v.Lag:0.00} s + {v.Variants.Max(x => x.Pcm.Length / (float)(x.Channels * x.Rate)):0.0} s at {v.Db:0.0} dB{(v.Recovery > 0 ? " repeats" : "")}{(v.Enters > 0 ? $" enters in {v.Enters:0.00} s" : "")}{(v.Bends != 0 ? $" bends {v.Bends:0} cents" : "")}"))}, goes in {goes:0.00} s");
        }
        Sounds speech = new(game) { Surface = 0 };
        w.Write(set.Lines.Length);
        foreach (var l in set.Lines) {
            w.Write(l.Events.Length);
            foreach (var e in l.Events) Text(w, e);
            w.Write(l.Priority);
            w.Write(l.Delay);
            w.Write(l.Patience);
            var voices = speech.Voices(l.Sound).Where(v => v.Variants.Count > 0).ToList();
            Text(w, l.Sound);
            WriteVoices(w, voices);
            foreach (var v in voices) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
            }
            Log.Step("Line", $"{l.Sound}: {string.Join(", ", voices.Select(v => $"{v.Variants.Count} ways at {v.Db:0.0} dB"))}");
        }
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp))) {
            o.Write("TRJ4"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            o.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Abilities ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
