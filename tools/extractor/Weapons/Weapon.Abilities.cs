using System.Numerics;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.Engine.Curves;
using CUE4Parse.UE4.Objects.UObject;
// What is seen and heard of the abilities of an agent. Goes only to the local data folder.
sealed partial class Weapon {
    // "TRJ5"; textures; materials; paints; bones of the arms and of what the ability holds in front of them (names,
    // parents and pose); how many things it holds, each one on the bone "Knife" and its number, and their model; for the hands while they hold something (the first word
    // of the name of its clips), the two springs the camera pulls (strength and damping) and the two sets of poses they blend (change per
    // second and degrees); clips: name,
    // seconds it takes to come in and to go out, times its speed, whether it repeats, on the arms and, if it has one, on what they hold;
    // events, which are the names the rules use (src/game/abilities): clip, sounds that stop, sounds that start and from where, effects it ends; effects,
    // with the action of the event they start with; sounds, each one with the seconds it takes to go, and each voice with how much its
    // volume varies, its volume by distance, the seconds it takes to come in, the cents it bends and its volume while the player looks
    // straight ahead and while turning; what the agent says: the events that bring it, its priority, the seconds before it and the
    // seconds it may wait for its turn, its sound and how much the volume of each voice varies.
    // Then the numbers of the materials that the rules write while one plays (Dial): name, and for each place the material, which set of
    // numbers (0 its own, from 1 on the values it shares), the place, what it has without them and how much of red, green, blue and alpha
    // it takes. Last, the material the arms wear while an ability lights them (or -1), and for each event how long it takes, whether it stays
    // and its two curves, "Ultimate" and "UltimateFresnel".
    // An effect in the world has "@" and a number after the name, so that two of the same can end apart.
    const int InWorld = 4;
    sealed record AbilityClip(string Name, string Arms, string? Held = null, float Enters = 0, float Leaves = 0, float Rate = 1, bool Repeats = false);
    enum From { Self, Place, Thrown }
    sealed record AbilityEvent(string Name, string Clip = "", string[]? Starts = null, string[]? Stops = null, From From = From.Self,
        string[]? Ends = null);
    // Point: "Camera", "Screen" (the same without changing sides with the hands), "Ground" (the feet), "Held" (where it leaves the hands) or a bone of the arms; World: where the event says, and Ends turns it off.
    // Offset and Turn (pitch, yaw, roll): from that point; Lag: seconds before it starts
    sealed record AbilityEffect(string Action, string File, string Point = "Camera", float Ahead = 0, float Scale = 1, bool World = false,
        double[]? Offset = null, double[]? Turn = null, float Lag = 0, double[]? Stretch = null, Dictionary<string, (float T, float V)[]>? Enters = null);
    // What lights the arms: the logic of an effect, whose timeline has one curve for each number of the material
    sealed record AbilityGlow(string Event, string Logic, bool Stays = false);
    // from the EffectAbilityVOComponent of the ability, or from the voice component of the character
    sealed record AbilityLine(string Sound, string[] Events, int Priority, float Delay = 0, float Patience = 0);
    // Held and Alone: empty when nothing is held; then Panel and Edges are the materials of the wall the ability builds
    sealed record AbilitySet(string Held, string Alone, int Many, AbilityClip[] Clips, AbilityEvent[] Events, AbilityEffect[] Effects, (string Name, string Equippable)[] Sways, string Tracer,
        AbilityLine[] Lines, string Panel = "", string Edges = "", string Glow = "", AbilityGlow[]? Glows = null, AbilityDial[]? Dials = null);
    // A number of the materials that the rules write: its name there, its own one and, to take it only from a set of shared values, which set
    sealed record AbilityDial(string Name, string Number, string Set = "");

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
            new("lane.cast", "lane", [S("AbilC_Cast")]), new("lane.ground", "", From: From.Place), new("lane.fly", "", [S("AbilC_Projectile")], From: From.Thrown),
            new("lane.land", "", Ends: ["lane.fly"]),
            new("lane.rise", "", [S("AbilC_Form_L"), S("AbilC_Loop_L")], From: From.Place), new("lane.fade", "", [S("AbilC_Decay_Longer_L")], [S("AbilC_Loop_L")], From.Place, ["lane.ground"]),
            new("bolt.cast", "bolt", [S("AbilQ_Cast")]), new("bolt.fly", "", [S("AbilQ_ProjectileLoop")], From: From.Thrown),
            new("bolt.bounce", "", [S("AbilQ_ProjectileBounce")], From: From.Place), new("bolt.end", "", null, [S("AbilQ_ProjectileLoop")], From.Place, ["bolt.fly"]),
            new("zone.wind", "", [S("AbilQ_SphereWindup")], From: From.Place), new("zone.burst", "", [S("AbilQ_SphereExplode")], [S("AbilQ_SphereWindup")], From.Place, ["zone.wind"]),
            new("sprint", "run", [S("AbilE_Cast"), S("Bar_Loop")]), new("sprint.end", "", null, [S("Bar_Loop")]),
            new("slide", "", [S("Slide")]), new("bars.end", "", Ends: ["bars"]), new("runs.end", "", Ends: ["runs.forward", "runs.reverse"]), new("runs.over", "", Ends: ["runs"]), new("slide.end", "", Ends: ["slide"]),
            new("beam.cast", "cast", [S("AbilX_Cast")]), new("beam.again", "again", [S("AbilX_ReEquip")]),
            new("beam.fire", "fire", [S("AbilX_Loop_Start")]), new("beam.stop", "stop", [S("AbilX_Loop_Stop")], [S("AbilX_Loop_Start")], Ends: ["beam.ray", "beam.wild"]), new("beam.ray.end", "", Ends: ["beam.ray"]), new("beam.wild.end", "", Ends: ["beam.wild"]),
            new("beam.empty", "empty", [S("AbilX_Ammo_Out")]), new("beam.over", "", Ends: ["beam.cast", "beam.ray", "beam.wild"]),
        ],
        [
            new("lane.fly", c + "Sprinter_C_Projectile", World: true), new("lane.fly", c + "Sprinter_C_ProjectileLegs", World: true, Turn: [0, 90, 0], Stretch: [1, .5, 1]),
            new("lane.fly", c + "Sprinter_C_ProjectileLegs", World: true, Turn: [0, -90, 0], Stretch: [1, .5, 1]),
            // both lines on the ground, and what stays along them. Decal_Alpha: in with Comp_Actor_MultiEmitterWarmup, out with DeactivateTimeline
            new("lane.lines", c + "Sprinter_C_Dolorean", World: true),
            new("lane.ground", c + "Sprinter_C_GroundDecals", World: true, Enters: new() { ["Decal_Alpha"] = [(0, 0), (1, 1), (4.4f, 1), (4.6f, .84f), (5, .55f), (5.5f, .22f), (5.9f, 0)] }), new("lane.land", c + "Sprinter_C_WallImpact", World: true),
            new("lane.cast", c + "Sprinter_C_Cast_1P_Hand01", "R_Hand", Offset: right), new("lane.cast", c + "Sprinter_C_Cast_1P_Hand01", "L_Hand", Offset: left, Turn: turned),
            new("lane.cast", c + "Sprinter_C_Cast_1P_RArm01", "R_Elbow", Offset: [-15, 0, 0]), new("lane.cast", c + "Sprinter_C_Cast_1P_LArm01", "L_Elbow", Offset: [15, 0, 0], Turn: [0, 0, 180]),
            new("bolt.cast", q + "Sprinter_Q_Cast_1P_RHand01", "R_Hand", Offset: right), new("bolt.cast", q + "Sprinter_Q_Cast_1P_LHand01", "L_Hand", Offset: left, Turn: turned),
            new("bolt.cast", q + "Sprinter_Q_1P_MuzzleFlash01", Offset: [300, 60, -20], Turn: [0, -5, 0]),
            new("bolt.fly", q + "Sprinter_Q_Projectile", World: true), new("bolt.bounce", q + "Sprinter_Q_WallImpact", World: true), new("bolt.end", q + "Sprinter_Q_WallImpact", World: true),
            new("zone.wind", q + "Sprinter_Q_WindUp", Scale: 1.25f, World: true), new("zone.first", q + "Sprinter_Q_CustomBeam", World: true), new("zone.second", q + "Sprinter_Q_CustomBeam_SecondImpact", World: true), new("zone.burst", q + "Sprinter_Q_Blast", Scale: 1.25f, World: true),
            new("sprint", e + "Sprinter_E_Equip_1P_RHand01", "R_Hand", Offset: right), new("sprint", e + "Sprinter_E_1P_Equip_Swoosh01", Offset: [15, 15, -17]),
            // FXC_Sprinter_E_SprintingActive: one all the time, and another by where she runs; FXC_Sprinter_E_SlideAvailableFeedback: while she can slide
            new("runs", e + "Sprinter_E_1P_Whoosh_Neutral", "Screen"), new("runs.forward", e + "Sprinter_E_1P_Whoosh_Forward", "Screen"), new("runs.reverse", e + "Sprinter_E_1P_Whoosh_Reverse", "Screen"),
            new("bars", e + "Sprinter_E_1P_Empowered_SideBars", "Screen", Offset: [0, 50, 0]),
            new("slide", e + "Sprinter_E_1P_Slide_Forward", "Screen"),
            new("beam.cast", x + "Sprinter_X_1P_Equip_HUD01", "Screen", Offset: [50, 0, 0]), new("beam.cast", x + "Sprinter_X_Equip_1P_RHand01", "R_Hand", Offset: right), new("beam.cast", x + "Sprinter_X_Equip_1P_LHand01", "L_Hand", Offset: left),
            new("beam.cast", x + "Sprinter_X_Equip_1P_RArm01", "R_Elbow", Offset: [-15, 0, 0]),
            new("beam.cast", x + "Sprinter_X_Active_1P_Hand01", "R_Hand", Offset: right, Turn: turned, Lag: .5f), new("beam.cast", x + "Sprinter_X_Active_1P_Hand01", "L_Hand", Offset: left, Turn: [180, 0, 180], Lag: .5f),
            new("beam.ray", x + "Sprinter_X_1P_MuzzleFlash01", "R_WeaponPoint", Offset: [1, 0, 5], Turn: [90, 0, 0], Enters: new() { ["Ammo"] = [(-1, 1)] }), new("beam.wild", x + "Sprinter_X_1P_MuzzleFlash01_Scatter", "R_WeaponPoint", Offset: [1, 0, 5], Turn: [90, 0, 0]),
            new("beam.ray", x + "Sprinter_X_1P_Beam01", "Ray", Scale: 2), new("beam.hit", x + "Sprinter_X_BeamHit", World: true), new("beam.wall", x + "Sprinter_X_BeamHitScatter", World: true),
            new("beam.empty", x + "Sprinter_X_OutOfAmmo_1P_LHand01", "R_Hand", Offset: [-8, 1, 0]),
        ], [("sprint", root + "Ability_E/Ability_Sprinter_E_Sprint_Production"), ("beam", root + "Ability_X/Gun_Sprinter_X_HeavyLightningGun_Production")], root + "Ability_X/Sprinter_X_Tracer_1P_Solo",
        [
            new("Play_VO_Sprinter_E04_AbilityCCast_01", ["lane.cast"], 1, .1f), new("Play_VO_Sprinter_E04_AbilityQCast_01", ["bolt.cast"], 1, .1f),
            new("Play_VO_Sprinter_E04_AbilityECast_01", ["sprint"], 1), new("Play_VO_Sprinter_E04_AbilityERunningLow", ["fuel.low"], 1),
            new("Play_VO_Sprinter_E04_AbilityEOutOfFuel_01", ["fuel.out"], 1, .25f), new("Play_VO_Sprinter_E04_AbilityXCast_01", ["beam.cast"], 4, .1f),
        ], root + "VFX/Materials/work/Sprinter_4_wallnew_Inst_Ally_Opaque", root + "VFX/Materials/work/Sprinter_4_wallnew_Inst_Ally", root + "1P/Materials/FP_Sprinter_S0_VFX_MI",
        [new("lane.cast", root + "Ability_4/FXC_Sprinter_4_TunnelCast"), new("bolt.cast", root + "Ability_Q/FXC_Sprinter_Q_Cast"), new("sprint", root + "Ability_E/FXC_Sprinter_E_Equip"),
            new("beam.cast", root + "Ability_X/FXC_Sprinter_X_UltimateActive_Cosmetics", true)],
        [new("decal.color", "DecalColor"), new("decal.numbers", "DecalDynamicParameter"), new("glow", "Ultimate"), new("rim", "UltimateFresnel"), new("wall.opened", "SpawnTime"), new("wall.dissolves", "DissolveEnd"), new("lane.way", "Rotation"),
            new("lane.fromL", "StartPositionL"), new("lane.toL", "EndPositionL"), new("lane.fromR", "StartPositionR"), new("lane.toR", "EndPositionR"),
            new("first.at", "EndPosition", "Sprinter_Q_CustomBeam_Parameter"), new("first.normal", "WallAngle", "Sprinter_Q_CustomBeam_Parameter"),
            new("second.at", "EndPosition", "Sprinter_Q_CustomBeam_Parameter_SecondImpact"), new("second.normal", "WallAngle", "Sprinter_Q_CustomBeam_Parameter_SecondImpact"),
            new("ray.from", "StartPosition", "Sprinter_X_CustomBeam_Parameter"), new("ray.to", "EndPosition", "Sprinter_X_CustomBeam_Parameter"), new("ray.ammo", "Ammo", "Sprinter_X_CustomBeam_Parameter")]);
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
    // Where each number that the logic of the abilities writes ends up, in every material read so far.
    void WriteDials(BinaryWriter w, AbilityDial[] dials) {
        var ways = new SortedDictionary<char, List<(int Mat, int Set, int Place, float Base, float[] Takes)>> { ['L'] = [], ['R'] = [] };
        w.Write(dials.Length + ways.Count);
        foreach (var (title, name, only) in dials) {
            var at = new List<(int Mat, int Set, int Place, float Base, float[] Takes)>();
            void Look(int mat, int set, Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> numbers) {
                float[] Of(params float[] v) => numbers(new() { [name] = v[0] }, new() { [name] = new(v[0], v[1], v[2], v[3]) });
                var none = Of(0, 0, 0, 0);
                float[][] ones = [Of(1, 0, 0, 0), Of(0, 1, 0, 0), Of(0, 0, 1, 0), Of(0, 0, 0, 1)];
                var check = Of(3, -2, 5, 7);
                for (var i = 0; i < none.Length; i++) {
                    float[] takes = [.. ones.Select(o => o[i] - none[i])];
                    if (takes.All(t => t == 0)) continue;
                    var straight = none[i] + 3 * takes[0] - 2 * takes[1] + 5 * takes[2] + 7 * takes[3];
                    var bends = MathF.Abs(straight - check[i]) > 1e-2f * MathF.Max(1, MathF.Abs(check[i]));
                    if (bends && name is "StartPositionL" or "EndPositionL" or "StartPositionR" or "EndPositionR" && MathF.Abs(check[i] * MathF.Sqrt(38) - MathF.Abs(straight) * MathF.Sign(check[i])) < .01f) {
                        if (name.StartsWith("End")) ways[name[^1]].Add((mat, set, i, 0, takes));
                        continue;
                    }
                    if (bends) Log.Step("Notice", $"the number {name} of {Brief(paths[mat])} is not followed straight: {straight} and not {check[i]}");
                    at.Add((mat, set, i, none[i], takes));
                }
            }
            for (var m = 0; m < paints.Count; m++) {
                if (paints[m] is not {} p) continue;
                if (only == "" && p.Rebuild != null) Look(m, 0, p.Rebuild);
                foreach (var (k, g) in p.Globals.Index())
                    if (original.Owners.TryGetValue(g, out var owner) && (only == "" || owner.Name == only)) Look(m, k + 1, (e, c) => owner.Rebuild(g, e, c));
            }
            Dial(title, at);
        }
        // the way from one end of a line to the other, one long
        foreach (var (side, at) in ways) Dial("lane.way" + side, at);
        void Dial(string name, List<(int Mat, int Set, int Place, float Base, float[] Takes)> at) {
            Text(w, name);
            w.Write(at.Count);
            foreach (var (mat, set, place, without, takes) in at) {
                w.Write(mat);
                w.Write(set);
                w.Write(place);
                w.Write(without);
                foreach (var t in takes) w.Write(t);
            }
            Log.Step("Number", $"{name}: {string.Join(", ", at.GroupBy(x => (x.Mat, x.Set)).Select(g => $"{Brief(paths[g.Key.Mat])}{(g.Key.Set > 0 ? "*" : "")} x{g.Count()}"))}");
        }
    }

    void WriteGlows(BinaryWriter w, AbilitySet set) {
        w.Write(glowing);
        w.Write(set.Glows?.Length ?? 0);
        foreach (var g in set.Glows ?? []) {
            var all = game.LoadPackage(g.Logic).GetExports().ToArray();
            var standard = all.First(o => o.Name.StartsWith("Default__"));
            var lasts = standard.GetOrDefault("Animation Duration", standard.GetOrDefault("Activate Duration", 1f));
            Text(w, g.Event);
            w.Write(lasts);
            w.Write(g.Stays ? 1 : 0);
            foreach (var track in new[] { "1P Ultimate", "1P UltimateFresnel" }) {
                var of = all.Where(o => o.ExportType == "TimelineTemplate").SelectMany(t => t.GetOrDefault<FStructFallback[]>("FloatTracks", []))
                    .First(t => t.GetOrDefault<FName>("TrackName").Text.Replace("_", " ").Equals(track, StringComparison.OrdinalIgnoreCase));
                var keys = of.GetOrDefault<FPackageIndex>("CurveFloat").Load()!.GetOrDefault<FStructFallback>("FloatCurve").GetOrDefault<FRichCurveKey[]>("Keys", []);
                w.Write(keys.Length);
                foreach (var k in keys) {
                    w.Write(k.Time * lasts);
                    w.Write(k.Value);
                }
                Log.Step("Light of the arms", $"{g.Event}, {track} in {lasts} s: {string.Join(" ", keys.Select(k => $"{k.Time}:{k.Value}"))}");
            }
        }
    }
    int glowing = -1;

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
        WriteMagazine(w, set.Alone == "" ? null : set.Alone, [], 10);
        // the two of a wall (WallMesh): its middle, and its edges, which are torn. The logic leaves them opening at that speed
        foreach (var material in new[] { set.Panel, set.Edges }) {
            w.Write(material == "" ? -1 : allReady.Count);
            if (material == "") continue;
            Material(material, rigid: true);
            if (paints[^1] is { Rebuild: {} f } p) {
                Dictionary<string, float> opens = new() { ["OpenDistancePerSecond"] = 15000, ["IsOpening"] = 1 };
                float[] With(Dictionary<string, float> e, Dictionary<string, FLinearColor> c) => f(opens.Concat(e.Where(x => !opens.ContainsKey(x.Key))).ToDictionary(x => x.Key, x => x.Value), c);
                paints[^1] = p with { Rebuild = With, Stats = With([], []) };
            }
        }
        if (set.Glow != "") {
            glowing = allReady.Count;
            Material(set.Glow);
        }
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

        var part = new Effects(game) { Detail = 8 };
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
                part.Newer(e.World ? $"{e.Action}@{k}" : e.Action, file, e.Point, e.Offset ?? [e.Ahead, 0, 0], e.Turn ?? [0, 0, 0, 1], [.. (e.Stretch ?? [1, 1, 1]).Select(s => s * e.Scale)], 0, e.Lag, enters: e.Enters);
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
        WriteDials(w, set.Dials ?? []);
        WriteGlows(w, set);
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp))) {
            o.Write("TRJ5"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            o.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Abilities ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
