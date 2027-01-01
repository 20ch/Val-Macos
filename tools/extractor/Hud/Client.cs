using System.Text;
using System.Text.RegularExpressions;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Material;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Objects.Core.i18N;

// What the main menu shows as the one of the game does: its backgrounds, the frames of the lobby, the player cards, the sprays, the agents
// with their words, the bundles and its sounds. The places and sizes are in src/app/menu/client*.cpp.
// "TRC2"; the images, as in Game.hud; then how many texts, each with its name; then the sounds.
static class Client {
    const string Ui = "/Game/UI/", Lobby = Ui + "OutOfGame/Lobby/", Menu = Ui + "OutOfGame/MainMenu/", Screens = Ui + "Screens/OutOfGame/MainMenu/", Icons = Ui + "Shared/Icons/",
        Cards = "/Game/Personalization/PlayerCards/";
    static readonly (string Name, string File)[] Drawings = [
        ("logo", Icons + "Valorant_logo"), ("logo_outline", Icons + "Valorant_logo_outline"), ("logo_large", Icons + "Valorant_logo_large"),
        ("back", Ui + "OutOfGame/Shared/Textures/BackButtonPC"),
        ("home", Menu + "Backgrounds/UI_HomepageFallback"), ("lobby", Menu + "Backgrounds/UI_HomepageFallback_bg"),
        ("glow_green", Ui + "OutOfGame/Transitions/Assets/Loading_glowgreen"), ("glow_red", Ui + "OutOfGame/Transitions/Assets/Loading_glowred"),
        ("frame_side", Lobby + "Lobby_PlayercardFrame_Side"), ("frame_accent", Lobby + "Lobby_PlayercardFrame_BtmAccent"),
        ("frame_diamond", Lobby + "Lobby_PlayercardFrame_BtmDiamondBG1"), ("frame_diamond_other", Lobby + "Lobby_PlayercardFrame_BtmDiamondBGOther"),
        ("frame_pattern", Lobby + "Lobby_AddPlayerBG_Pattern"), ("frame_shadow", Lobby + "Lobby_Dropshadow"),
        ("tile:drills", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_CustomGame"), ("tile:deathmatch", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_Deathmatch"),
        ("tile_selected", Ui + "Textures/GameModes/TX_UI_TileSelectedCover"), ("mode:deathmatch", Icons + "Modes/TX_FFAModeIcon"),
        ("mode:drills", Icons + "Modes/UI_Icon_Modes_Competitive"), ("mode:spikerush", Icons + "Modes/UI_Icon_Modes_SpikeRush"),
        ("nav:home", Screens + "Home/Textures/tx_icon_home"), ("nav:battlepass", Screens + "Home/Textures/tx_icon_battlepass"), ("nav:agents", Screens + "Home/Textures/tx_icon_agents"),
        ("nav:career", Screens + "Home/Textures/tx_icon_career"), ("nav:collection", Screens + "Home/Textures/tx_icon_collection"), ("nav:store", Screens + "Home/Textures/tx_icon_store"),
        ("nav:premier", Ui + "Textures/Icons/GameModes/TX_UI_Icon_GameMode_Premier"), ("icon:party", Ui + "OutOfGame/MainMenu/Social/Assets/TX_UI_Social_Icon_Party"),
        ("icon:daily", Screens + "Progression/UniversalProgressionWidget/assets/UI_Icon_Missions_DailiesV2"),
        ("icon:clock", Screens + "Progression/UniversalProgressionWidget/assets/UI_Icon_Missions_Dailies"),
        ("icon:weekly", Screens + "Progression/UniversalProgressionWidget/assets/UI_Icon_Missions_Weeklies"),
        ("icon:settings", null!), ("icon:search", null!), ("icon:addfriend", null!), ("icon:mail", null!), ("icon:friends", null!), ("icon:leader", null!),
        ("icon:radianite", Icons + "Currency/UI_Icon_Radianite_Big"), ("icon:star", Ui + "Screens/Shared/Icons/MatchOutcomes/TX_Icon_MVPStar"),
        ("icon:lock", null!), ("icon:check", Icons + "HAL_Icons/TX_UI_Icon_Checkmark"), ("icon:close", null!), ("icon:presence", null!), ("icon:chat", null!)];
    // these are in more than one folder from a version to the next: the first one with the name
    static readonly (string Name, string File)[] Anywhere = [("icon:settings", "TX_NavIcon_Settings"), ("icon:search", "TX_Icon_Social_Search"),
        ("icon:addfriend", "TX_Icon_Social_AddFriend"), ("icon:mail", "TX_Icon_Social_Notication"), ("icon:friends", "UI_ChatParty"),
        ("icon:leader", "TX_Icon_Social_Leader"), ("icon:lock", "TX_Icon_Social_Lock"), ("icon:close", "TX_Icon_Social_X"), ("icon:presence", "UI_Social_PresenceColor"),
        ("icon:chat", "TX_UI_Social_Icon_FriendsList")];
    // the cards of the first seasons, and a few of later ones
    static readonly Regex Picked = new(@"^(Contracts/Character|Battlepass|Default|EpisodeKeyArt|Act1_[23]_BP|Bloomline/|SkinCards/LosMuertos"
        + "|Ep4_Act[123]_BP/(PowerFantasy|BindSchema|WeaponManufacturer|AscentMap|HavenSat|MapSchema|KAYOvs)|Ep2_Act1_BP/(OmenSage|Warriors)|Ep6_Act1_BP/(SageAndBrim|JettKJ)|Ep5_Act1_BP/UnstoppableJett)");
    // the ones of the first seasons
    static readonly Regex Sprayed = new(@"^(Act1_[123]_BP|Ep[2-5]_Act[123]_BP)/");
    // what its screen plays: the announcer, two effects and the music, which goes on while the map opens
    const string MatchFound = "Play_VO_Announcer_MatchFound+Play_UI_MatchFound_Sweetener+Play_UI_Mech_PlayButton_Mech+Play_Music_OutOfGame:MatchFound:-7";
    static readonly string[] Bundles = ["Oni", "Dragon", "Soulstealer", "Sovereign", "Hypebeast", "Cyberpunk", "Sakura", "Anime1", "Fallen", "Arcade", "Urf", "King", "Infantry2", "Wasteland",
        "Minima", "Unstoppable", "LosMuertos", "Spikes"];

    public static int Read(DefaultFileProvider game, string output) {
        var images = new List<(string Name, string File)>();
        var texts = new SortedDictionary<string, string>(StringComparer.Ordinal);
        foreach (var (name, file) in Drawings) {
            var known = file;
            if (known == null) {
                var end = "/" + Anywhere.First(a => a.Name == name).File + ".uasset";
                var key = game.Files.Keys.Where(k => k.EndsWith(end, StringComparison.OrdinalIgnoreCase)).Order(StringComparer.Ordinal).FirstOrDefault();
                if (key == null) {
                    Log.Step("Notice", $"{name} was not found in the game");
                    continue;
                }
                known = Named(key);
            }
            images.Add((name, known));
        }
        ReadAgents(game, images, texts);
        ReadCards(game, images, texts);
        var sprays = ReadSprays(game, images, texts);
        ReadBundles(game, images, texts);

        using var body = new MemoryStream();
        var good = 0;
        using (var w = new BinaryWriter(body, Encoding.UTF8, true))
            foreach (var (name, file) in images.DistinctBy(i => i.Name))
                try {
                    Hud.Save(game, w, name, file);
                    good++;
                } catch (Exception e) {
                    Log.Step("Notice", $"{name} not read: {e.Message} ({file})");
                }
        using (var s = new BinaryWriter(File.Create(output + ".partial"))) {
            s.Write("TRC2"u8);
            s.Write(good);
            s.Write(body.ToArray());
            s.Write(texts.Count);
            foreach (var (name, text) in texts) {
                Weapon.Text(s, name);
                Weapon.Text(s, text.Replace("\r\n", "\n"));
            }
            // in the order of ClientArt::Sounds
            Weapon.SaveSounds(game, s, ["UI_HAL_Intro", "Play_UI_FindMatch_Click", "Play_UI_MainLobby_StartGameHover", "Play_UI_MainLobby_CreateLobbyCancelClick", MatchFound,
                "Play_UI_PlayScreen_OpenParty", "UI_Empty_Slot_Appear", "Play_UI_EoG_ScreenStart", "Play_UI_Val_MVP_Sweetener", "UI_HomeScreenVideo_SFX", "Play_Items_SprayCan_Spray"], layeredFrom: 0);
        }
        SaveSprays(game, sprays, Path.Combine(Path.GetDirectoryName(Path.GetFullPath(output))!, "sprays"));
        File.Move(output + ".partial", output, true);
        Log.Step("Menus of the game ready", $"{good} drawings, {texts.Count} texts");
        return good > 200 ? 0 : 1;
    }

    static string Named(string key) => "/Game" + key["ShooterGame/Content".Length..^".uasset".Length];
    static bool Has(DefaultFileProvider game, string file) => game.Files.ContainsKey("ShooterGame/Content" + file["/Game".Length..] + ".uasset");
    static string Words(List<UObject> of, string field) => (Stats.Value(of, field) as FText)?.Text ?? Stats.Value(of, field)?.ToString() ?? "";

    static void ReadAgents(DefaultFileProvider game, List<(string, string)> images, SortedDictionary<string, string> texts) {
        foreach (var (file, _, _) in Weapon.Faces(game))
            try {
                var folder = $"/Game/Characters/{file}/";
                var data = Stats.Inheritance(Stats.Standard(game, Has(game, folder + file + "_PrimaryAsset") ? folder + file + "_PrimaryAsset" : folder + file + "_BasePrimaryAsset"));
                var ui = Stats.Package(Stats.Value(data, "UIData")) ?? folder + file + "_UIData";
                var shown = Stats.Inheritance(Stats.Standard(game, ui));
                texts[$"agent:{file}"] = Words(shown, "DisplayName");
                texts[$"agent:{file}:about"] = Words(shown, "Description");
                if (Stats.Package(Stats.Value(data, "FullPortrait") ?? Stats.Value(shown, "FullPortrait")) is { } whole) images.Add(($"portrait:{file}", whole));
                // its name, huge, behind it: in the writing of its country
                if (Stats.Package(Stats.Value(data, "CharacterBackground") ?? Stats.Value(shown, "CharacterBackground")) is { } behind) images.Add(($"name:{file}", behind));
                if (Stats.Package(Stats.Value(data, "Role")) is { } role && Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, role)), "UIData")) is { } roleUi) {
                    var r = Stats.Inheritance(Stats.Standard(game, roleUi));
                    texts[$"agent:{file}:role"] = Words(r, "DisplayName");
                    texts[$"agent:{file}:does"] = Words(r, "Description");
                    if (Stats.Package(Stats.Value(r, "DisplayIcon")) is { } icon) images.Add(($"role:{Words(r, "DisplayName")}", icon));
                }
                // the data of each ability is an object inside the one of the agent
                foreach (var a in game.LoadPackage(ui).GetExports().Where(e => e.Name.StartsWith("UIData_", StringComparison.OrdinalIgnoreCase))) {
                    var own = Stats.Inheritance(a);
                    var slot = Regex.Match(a.Name, @"_(4|Q|E|X|Passive)(_|$)").Groups[1].Value;
                    if (slot is "" or "Passive" || Words(own, "DisplayName") is not { Length: > 0 } name) continue;
                    var k = slot switch { "4" => 0, "Q" => 1, "E" => 2, _ => 3 };
                    texts[$"agent:{file}:{k}"] = name;
                    texts[$"agent:{file}:{k}:about"] = Words(own, "Description");
                    if (Stats.Package(Stats.Value(own, "DisplayIcon")) is { } icon) images.Add(($"power:{file}:{k}", icon));
                }
            } catch (Exception e) {
                Log.Step("Notice", $"{file} not read for the menus: {e.Message}");
            }
    }

    static void ReadCards(DefaultFileProvider game, List<(string, string)> images, SortedDictionary<string, string> texts) {
        foreach (var key in game.Files.Keys.Where(k => k.Contains("/Personalization/PlayerCards/") && Regex.IsMatch(k, @"_L\d?\.uasset$")).Order(StringComparer.Ordinal)) {
            var tall = Named(key);
            var inside = tall[Cards.Length..];
            if (!Picked.IsMatch(inside)) continue;
            var number = Regex.Match(tall, @"_L(\d?)$").Groups[1].Value;
            var stem = tall[..^(2 + number.Length)];
            string wide = stem + "_W" + number, small = stem + "_S" + number, name = inside.Split('/')[^2] is var f && f.StartsWith("PlayerCard0") ? inside.Split('/')[^3] + number : f;
            if (!Has(game, wide) || !Has(game, small)) continue;
            images.Add(($"card:{name}:L", tall));
            images.Add(($"card:{name}:W", wide));
            images.Add(($"card:{name}:S", small));
            var ui = new[] { stem + (number == "" ? "" : "_" + number) + "_UIData", stem + "_UIData" }.FirstOrDefault(u => Has(game, u));
            var title = ui == null ? "" : Words(Stats.Inheritance(Stats.Standard(game, ui)), "DisplayName");
            texts[$"card:{name}"] = title.Length > 0 ? title : name;
        }
    }

    // What a spray leaves on a wall, one file for each: "TRS1"; the images "color" and "mask" (the blue of this one says what is painted), as in
    // Game.hud; how many pictures across and down, when it moves; and how many times per second it shows all of them.
    static void SaveSprays(DefaultFileProvider game, List<(string Name, string Folder)> sprays, string folder) {
        Directory.CreateDirectory(folder);
        var good = 0;
        var paints = game.Files.Keys.Where(k => k.Contains("/Personalization/Sprays/") && k.EndsWith("_MI.uasset")).Select(Named).Order(StringComparer.Ordinal).ToList();
        foreach (var (name, home) in sprays)
            try {
                // the material of the spray and the ones it comes from
                var chain = new List<UMaterialInstanceConstant>();
                for (UObject? u = game.LoadPackageObject<UMaterialInstanceConstant>(paints.First(k => k.StartsWith(home + "/"))); u is UMaterialInstanceConstant mi && chain.Count < 8; u = mi.Parent?.Load()) chain.Add(mi);
                string Texture(string which) => chain.SelectMany(m => m.TextureParameterValues).First(t => t.Name == which).ParameterValue.ResolvedObject!.Package.Name;
                float Number(string which, float otherwise) => chain.SelectMany(m => m.ScalarParameterValues).FirstOrDefault(s => s.Name == which)?.ParameterValue ?? otherwise;
                var moves = chain[^1].Parent?.Name.Contains("FlipBook") == true;
                using var body = new MemoryStream();
                using (var w = new BinaryWriter(body, Encoding.UTF8, true)) {
                    w.Write("TRS1"u8);
                    w.Write(2);
                    Hud.Save(game, w, "color", Texture("DF"));
                    Hud.Save(game, w, "mask", Texture("AEM"));
                    w.Write(moves ? (int)Number("Columns", 1) : 1);
                    w.Write(moves ? (int)Number("Rows", 1) : 1);
                    w.Write(moves ? Number("Speed", 1) : 0f);
                }
                File.WriteAllBytes(Path.Combine(folder, name + ".spray"), body.ToArray());
                good++;
            } catch (Exception e) {
                Log.Step("Notice", $"spray {name} not read: {e.Message}");
            }
        Log.Step("Sprays ready", $"{good} of {sprays.Count}");
    }

    static List<(string Name, string Folder)> ReadSprays(DefaultFileProvider game, List<(string, string)> images, SortedDictionary<string, string> texts) {
        var all = new List<(string, string)>();
        const string folder = "/Game/Personalization/Sprays/";
        foreach (var key in game.Files.Keys.Where(k => k.Contains("/Personalization/Sprays/") && k.EndsWith("_DisplayIcon.uasset")).Order(StringComparer.Ordinal)) {
            var icon = Named(key);
            if (!icon.StartsWith(folder) || !Sprayed.IsMatch(icon[folder.Length..])) continue;
            var home = Regex.Replace(icon, "(/Materials)?/[^/]+$", "");
            var name = home[(home.LastIndexOf('/') + 1)..];
            if (texts.ContainsKey($"spray:{name}")) continue;
            var ui = new[] { "_UIData", "_Level1_UIData" }.Select(e => $"{home}/{name}{e}").FirstOrDefault(u => Has(game, u));
            var title = ui == null ? "" : Words(Stats.Inheritance(Stats.Standard(game, ui)), "DisplayName");
            if (title.EndsWith(" Spray")) title = title[..^6];
            images.Add(($"spray:{name}", icon));
            texts[$"spray:{name}"] = title.Length > 0 ? title : name;
            all.Add((name, home));
        }
        return all;
    }

    static void ReadBundles(DefaultFileProvider game, List<(string, string)> images, SortedDictionary<string, string> texts) {
        foreach (var b in Bundles)
            try {
                var key = game.Files.Keys.FirstOrDefault(k => Regex.IsMatch(k, $@"/Store/Bundles/StorefrontItem_{b}_?ThemeBundle_UIData\.uasset$", RegexOptions.IgnoreCase));
                if (key == null) continue;
                var ui = Stats.Inheritance(Stats.Standard(game, Named(key)));
                var picture = Stats.Package(Stats.Value(ui, "DisplayIcon")) ?? Stats.Package(Stats.Value(ui, "DisplayIcon2"));
                if (picture == null || Words(ui, "DisplayName") is not { Length: > 0 } name) continue;
                images.Add(($"bundle:{b}", picture));
                texts[$"bundle:{b}"] = name;
            } catch (Exception e) {
                Log.Step("Notice", $"bundle {b} not read: {e.Message}");
            }
    }
}
