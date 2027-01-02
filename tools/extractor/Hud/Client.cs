using System.Text;
using System.Text.RegularExpressions;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Material;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Objects.Core.i18N;

// What the main menu shows as the one of the game does: its backgrounds, the frames of the lobby, the player cards, the sprays, the agents
// with their words, the bundles and its sounds. The places and sizes are in src/app/menu/client*.cpp.
// "TRC3"; the images, as in Game.hud; then how many texts, each with its name; then the sounds.
static class Client {
    const string Ui = "/Game/UI/", Lobby = Ui + "OutOfGame/Lobby/", Menu = Ui + "OutOfGame/MainMenu/", Screens = Ui + "Screens/OutOfGame/MainMenu/", Icons = Ui + "Shared/Icons/",
        Cards = "/Game/Personalization/PlayerCards/";
    const string Setting = Screens + "Settings/Assets/", Coins = "/Game/Currencies/CurrencyTextures/TX_UI_", Shared = Ui + "OutOfGame/Shared/Textures/", Rating = Ui + "OutOfGame/MapRating/assets/Textures/TX_UI_MapRating_", Medals = Ui + "OutOfGame/Accolades/Assets/Textures/TX_UI_Accolade_",
        Grown = "/Game/L10N/Mature/UI/OutOfGame/Accolades/Assets/Textures/TX_UI_Accolade_", Compet = Ui + "Screens/OutOfGame/MainMenu/Compet/Prestige/", Social = Ui + "OutOfGame/Social/Shared/ArtAssets/";
    static readonly (string Name, string File)[] Drawings = [
        ("logo", Icons + "Valorant_logo"), ("logo_large", Icons + "Valorant_logo_large"), ("menu", Shared + "TX_Menu_Global_Bg2_V2"),
        ("glow_green", Ui + "OutOfGame/Transitions/Assets/Loading_glowgreen"), ("glow_red", Ui + "OutOfGame/Transitions/Assets/Loading_glowred"),
        ("tile:drills", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_CustomGame"), ("tile:deathmatch", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_Deathmatch"),
        ("tile:rhythm", Ui + "Textures/GameModes/TX_UI_GameMode_AROS"), ("tile:range", Ui + "Textures/GameModes/TX_UI_GameMode_Range"),
        ("tile:spike", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_Unrated"), ("tile:skirmish", Ui + "Textures/GameModes/TX_UI_GameMode_Cover_Generic"),
        ("mode:deathmatch", Icons + "Modes/TX_FFAModeIcon"), ("mode:drills", Icons + "Modes/UI_Icon_Modes_Competitive"), ("mode:rhythm", Icons + "Modes/UI_Icon_Modes_SpikeRush"),
        ("mode:range", Ui + "Screens/Shared/Icons/UI/TX_UI_Practice"), ("mode:spike", Icons + "Modes/TX_UI_Icon_Modes_SwiftPlay"), ("mode:skirmish", Icons + "Modes/TX_UI_Icon_Modes_HURM"),
        ("nav:battlepass", Screens + "Home/Textures/tx_icon_battlepass"), ("nav:agents", Screens + "Home/Textures/tx_icon_agents"),
        ("nav:career", Screens + "Home/Textures/tx_icon_career"), ("nav:collection", Screens + "Home/Textures/tx_icon_collection"), ("nav:store", Screens + "Home/Textures/tx_icon_store"),
        ("nav:premier", Ui + "Textures/Icons/GameModes/TX_UI_Icon_GameMode_Premier"), ("nav:settings", Ui + "Screens/Shared/Icons/UI/TX_NavIcon_Settings"),
        ("icon:party", Menu + "Social/Assets/TX_UI_Social_Icon_Friends"), ("icon:mail", Menu + "Social/Assets/TX_UI_Social_Icon_Inbox"), ("icon:riot", Social + "IdentitySourceIcons/TX_UI_Icon_IdentitySource_RiotPlatform_48px"),
        ("icon:discord", Social + "IdentitySourceIcons/TX_UI_Icon_IdentitySource_Discord_48px"), ("icon:search", Menu + "Social/Assets/TX_Icon_Social_Search"),
        ("icon:range", Ui + "Screens/Shared/Icons/UI/TX_UI_Practice"), ("icon:code", Ui + "Textures/Icons/TX_UI_Social_Icon_PartyCode"), ("icon:leave", Ui + "Screens/Shared/Icons/UI/TX_UI_Leave_Party"),
        ("icon:map", Ui + "Screens/Shared/Icons/UI/TX_UI_Choose_Map"), ("icon:lock", Icons + "TX_Lock"), ("icon:link", Shared + "LinktoWeb"), ("icon:copy", Menu + "Social/Assets/TX_UI_Social_Icon_Copy"),
        ("money:vp", Coins + "VPSmall"), ("money:rp", Coins + "RPSmall"), ("money:kc", Coins + "KingdomSmall"), ("crosshair_wall", Setting + "Crosshair_BG_Texture"), ("icon:trash", Setting + "TX_icon_trash"), ("icon:upload", Setting + "TX_icon_upload"), ("icon:download", Setting + "TX_icon_download"),
        ("icon:duplicate", Setting + "TX_icon_duplicate"), ("icon:edit", Setting + "TX_icon_edit"), ("icon:sound", Ui + "OutOfGame/CharacterSelect/Textures/TX_Icon_Lobby_Sounds_On"), ("icon:info", Icons + "Info_Normal"), ("icon:star", Ui + "Screens/Shared/Icons/MatchOutcomes/TX_Icon_MVPStar"), ("icon:muted", Ui + "OutOfGame/CharacterSelect/Textures/TX_Icon_Lobby_Sounds_NotinVoice"),
        ("icon:alert", Screens + "Home/Textures/TX_Meta_Home_RedWarning"), ("icon:check", Shared + "UI_CheckMark_New"), ("icon:inspect", Rating + "Icon_Inspect"),
        ("role:all", Icons + "Roles/TX_UI_RoleIcon_All"),
        ("lock_open", Shared + "Toggle_PartyIconOpen"), ("lock_closed", Shared + "Toggle_PartyIconv2"), ("daily_check", Shared + "UI_DailyBonus_Diamond_Checkmark"),
        ("objective", Ui + "OutOfGame/Progression/EventPass/Panels/Textures/UI_ObjectiveCardBG_AgentGear"), ("pass", Ui + "OutOfGame/Progression/EventPass/Panels/Textures/UI_ObjectiveCardBG_Battlepass"),
        ("rank_frame", Screens + "Profile/assets/TX_UI_CareerFrame"), ("legacy_lines", Compet + "Textures/UI_RankedPrestige_bg"), ("legacy_back", Compet + "Icons/UI_Icon_Prestige_Backing_Element"),
        ("overview_lines", Screens + "Profile/assets/UI_CompetProfile_OverviewDeco"),
        ("rating_lines", Rating + "Topography"), ("rating_0", Rating + "Grade_Pip_0"), ("rating_1", Rating + "Grade_Pip_1"), ("rating_2", Rating + "Grade_Pip_2"),
        ("medal_light", Medals + "IconDetail_Diffuse_0"),
        ("medal:mvp", Medals + "Icon_MVP"), ("medal:masterful", Medals + "Icon_Distinction"), ("medal:topfrag", Medals + "Icon_TopFrag"), ("medal:aces", Grown + "Icon_Aces"), ("medal:clutches", Medals + "Icon_Clutches"),
        ("medal:kills", Grown + "Icon_Kills"), ("medal:damage", Medals + "Icon_Damage"), ("medal:trades", Medals + "Icon_Trades"), ("medal:assists", Medals + "Icon_Assists"),
        ("medal:headshots", Medals + "Icon_HeadshotRate"), ("medal:firstbloods", Grown + "Icon_FirstBloods"), ("medal:plants", Medals + "Icon_SpikePlants"),
        .. "ABCS".Select(c => ($"grade:{c}", Rating + "Grade_Letter_" + c)), ("grade:?", Rating + "Grade_Letter_Invalid"),
        .. Enumerable.Range(3, 25).Prepend(0).Select(k => ($"rank:{k}", Ui + $"Shared/Competitive/CompetitiveTiers/Large/TX_CompetitiveTier_Large_{k}")),
        .. Enumerable.Range(0, 6).Select(k => ($"act:{k}", Icons + (k == 0 ? "ActRank_locked" : $"ActRank_lvl{k}"))),
        .. Enumerable.Range(3, 25).SelectMany(k => new[] { "up", "down" }.Select(d => ($"win:{k}:{d}", Ui + $"Shared/Competitive/ActRank/{(k == 27 ? "Radiant" : $"{Ranks[(k - 3) / 3]}_{(k - 3) % 3 + 1}")}_{d}"))),
        .. Ranks.Select(r => ($"legacy:{r}", Compet + "Icons/UI_Icon_Prestige_" + r)),
        .. Enumerable.Range(1, 5).SelectMany(l => Enumerable.Range(1, 5).Select(t => ($"level:{l}:{t}", $"/Game/Personalization/LevelBorders/BorderLevel0{l}Tier0{t}")))];
    static string[] Ranks => ["Iron", "Bronze", "Silver", "Gold", "Platinum", "Diamond", "Ascendant", "Immortal", "Radiant"];
    static readonly string[] Places = ["Ascent", "Bonsai", "Triad", "Duality", "Port", "Foxtrot", "Canyon", "Pitt", "Jam", "Juliett", "Infinity", "Rook", "Plummet"];
    // the cards of the first seasons, and a few of later ones
    static readonly Regex Picked = new(@"^(Contracts/Character|Battlepass|Default|EpisodeKeyArt|Act1_[23]_BP|V26_Act[1-6]_BP|2026EOYFlashback|Bloomline/|SkinCards/LosMuertos"
        + "|Ep4_Act[123]_BP/(PowerFantasy|BindSchema|WeaponManufacturer|AscentMap|HavenSat|MapSchema|KAYOvs)|Ep2_Act1_BP/(OmenSage|Warriors)|Ep6_Act1_BP/(SageAndBrim|JettKJ)|Ep5_Act1_BP/UnstoppableJett)");
    // the ones of the first seasons
    static readonly Regex Sprayed = new(@"^(Act1_[123]_BP|Ep[2-5]_Act[123]_BP)/");
    // what its screen plays: the announcer, two effects and the music, which goes on while the map opens
    const string MatchFound = "Play_VO_Announcer_MatchFound+Play_UI_MatchFound_Sweetener+Play_UI_Mech_PlayButton_Mech+Play_Music_OutOfGame:MatchFound:-7";
    static readonly string[] Bundles = ["Hypebeast3", "Oni", "Dragon", "Soulstealer", "Sovereign", "Hypebeast", "Cyberpunk", "Sakura", "Anime1", "Fallen", "Arcade", "Urf", "King", "Infantry2", "Wasteland",
        "Minima", "Unstoppable", "LosMuertos", "Spikes"];

    public static int Read(DefaultFileProvider game, string output) {
        var images = new List<(string Name, string File)>();
        var texts = new SortedDictionary<string, string>(StringComparer.Ordinal);
        images.AddRange(Drawings);
        foreach (var place in Places)
            if (game.Files.Keys.FirstOrDefault(k => Regex.IsMatch(k, $@"/UI/InGame/Minimap/Maps/{place}/.*TX_Map_{place}_Revealed\w*\.uasset$", RegexOptions.IgnoreCase)) is { } seen)
                images.Add(($"minimap:{place}", Named(seen)));
        foreach (var place in Places)
            try { Radar.Read(game, place, texts); } catch (Exception e) { Log.Step("Notice", $"{place}: its map for the corner was not read: {e.Message}"); }
        // what is seen while the game itself opens changes with each act, and so does its name
        if (game.Files.Keys.Where(k => Regex.IsMatch(k, @"/UI/OutOfGame/Init/\w*In-Client_Loading_Screen_ROW\.uasset$")).Order().LastOrDefault() is { } opens) images.Add(("boot", Named(opens)));
        ReadTiers(game, texts);
        ReadAgents(game, images, texts);
        ReadCards(game, images, texts);
        var sprays = ReadSprays(game, images, texts);
        ReadBundles(game, images, texts);

        using var body = new MemoryStream();
        var good = 0;
        using (var w = new BinaryWriter(body, Encoding.UTF8, true))
            foreach (var (name, file) in images.DistinctBy(i => i.Name))
                try {
                    Hud.Save(game, w, name, file, Largest(name));
                    good++;
                } catch (Exception e) {
                    Log.Step("Notice", $"{name} not read: {e.Message} ({file})");
                }
        using (var s = new BinaryWriter(File.Create(output + ".partial"))) {
            s.Write("TRC3"u8);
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

    // of the side of a picture: some of them are made for a screen of 4K
    static int Largest(string name) => name.EndsWith(":tall") ? 904 : name.StartsWith("minimap:") ? 1024 : name.StartsWith("role:") || name.StartsWith("medal:") || name.StartsWith("rank:") ? 512 : 2048;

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
                // the colors of its page, and where its picture goes in it
                foreach (var (field, which) in new[] { ("BackgroundGradientColor1", "1"), ("BackgroundGradientColor2", "2"), ("BackgroundGradientColor3", "3"), ("BackgroundAgentTextColor", "name"), ("AgentSummaryTextColor", "text"),
                    ("BloomlineFlourishColor2", "4"), ("BloomlineFlourishColor3", "5") })
                    if (((Stats.Value(shown, field) as CUE4Parse.UE4.Assets.Objects.FScriptStruct)?.StructType ?? Stats.Value(shown, field)) is CUE4Parse.UE4.Objects.Core.Math.FLinearColor color) texts[$"agent:{file}:color:{which}"] = color.ToFColor(true).Hex;
                if (Placed(shown) is { } placed) texts[$"agent:{file}:place"] = placed;
                if (Stats.Package(Stats.Value(shown, "BloomlineFlourishBackground")) is { } flourish) images.Add(($"scroll:{file}", flourish));
                // the data of each ability is an object inside the one of the agent
                foreach (var a in game.LoadPackage(ui).GetExports().Where(e => Regex.IsMatch(e.ExportType, "^(Ability)?UIData_") && !e.Name.StartsWith("Default__"))) {
                    var own = Stats.Inheritance(a);
                    var slot = Regex.Match(a.ExportType, @"_(4|Q|E|X|Passive)(_|$)").Groups[1].Value;  // the name of the object is not always the right one
                    if (slot == "") slot = Regex.Match(a.Class?.GetPathName() ?? "", @"/Ability_(4|Q|E|X)/").Groups[1].Value;
                    if (slot == "" || Words(own, "DisplayName") is not { Length: > 0 } name) continue;
                    if (slot == "Passive") {
                        texts[$"agent:{file}:passive"] = name;
                        texts[$"agent:{file}:passive:about"] = Words(own, "Description");
                        if (Stats.Package(Stats.Value(own, "DisplayIcon")) is { } its) images.Add(($"power:{file}:passive", its));
                        continue;
                    }
                    var k = slot switch { "4" => 0, "Q" => 1, "E" => 2, _ => 3 };
                    texts[$"agent:{file}:{k}"] = name;
                    texts[$"agent:{file}:{k}:about"] = Words(own, "Description");
                    if (Stats.Package(Stats.Value(own, "DisplayIcon")) is { } icon) images.Add(($"power:{file}:{k}", icon));
                }
            } catch (Exception e) {
                Log.Step("Notice", $"{file} not read for the menus: {e.Message}");
            }
    }

    // Of its picture in the page of the agents: how far it is moved and how much it grows, in a screen of 1080 lines.
    static string? Placed(List<UObject> shown) {
        static string? Of(object? t) => t is CUE4Parse.UE4.Assets.Objects.FStructFallback f
            && f.GetOrDefault<CUE4Parse.UE4.Objects.Core.Math.FVector2D>("Translation") is var m && f.GetOrDefault<CUE4Parse.UE4.Objects.Core.Math.FVector2D>("Scale") is var s
            ? FormattableString.Invariant($"{m.X} {m.Y} {(s.X == 0 ? 1 : s.X)}") : null;
        if (Stats.Value(shown, "PortraitRenderTransformOverridesMap") is CUE4Parse.UE4.Assets.Objects.UScriptMap all)
            foreach (var (k, v) in all.Properties)
                if (k.ToString()!.Contains("AgentsScreen")) return Of((v?.GenericValue as CUE4Parse.UE4.Assets.Objects.FScriptStruct)?.StructType ?? v?.GenericValue);
        return Of((Stats.Value(shown, "PortraitRenderTransform") as CUE4Parse.UE4.Assets.Objects.FScriptStruct)?.StructType ?? Stats.Value(shown, "PortraitRenderTransform"));
    }

    // How rare each skin is, by its folder: 0 to 4, as Select, Deluxe, Premium, Exclusive and Ultra.
    static void ReadTiers(DefaultFileProvider game, SortedDictionary<string, string> texts) {
        string[] names = ["Select", "Deluxe", "Premium", "Exclusive", "Ultra"];
        var all = game.Files.Keys.Where(k => Regex.IsMatch(k, @"/Equippables/(Guns/\w+/\w+|Melee)/\w+/(?!\w*_Lv\d)\w+_PrimaryAsset\.uasset$")).ToArray();
        var found = new System.Collections.Concurrent.ConcurrentDictionary<string, int>();
        Parallel.ForEach(all, k => {
            try {
                var file = Named(k);
                if (Stats.Package(Stats.Value(Stats.Standard(game, file) is { } o ? [o] : [], "ContentTier")) is not { } tier) return;
                var which = Array.FindIndex(names, n => tier.Contains(n, StringComparison.OrdinalIgnoreCase));
                if (which >= 0) found[file[..file.LastIndexOf('/')]] = which;
            } catch (Exception) {}
        });
        foreach (var (folder, which) in found) texts[$"tier:{folder}"] = which.ToString();
        Log.Step("Skins by how rare they are", $"{found.Count}");
    }

    static void ReadCards(DefaultFileProvider game, List<(string, string)> images, SortedDictionary<string, string> texts) {
        foreach (var key in game.Files.Keys.Where(k => k.Contains("/Personalization/PlayerCards/") && Regex.IsMatch(k, @"_L\d?\.uasset$")).Order(StringComparer.Ordinal)) {
            var tall = Named(key);
            var inside = tall[Cards.Length..];
            if (!Picked.IsMatch(inside)) continue;
            var number = Regex.Match(tall, @"_L(\d?)$").Groups[1].Value;
            var stem = tall[..^(2 + number.Length)];
            string wide = stem + "_W" + number, small = stem + "_S" + number, name = inside.Split('/')[^2] is var f && f.StartsWith("PlayerCard0") ? inside.Split('/')[^3] + number : f;
            // the one everybody starts with is named in another way
            if (stem.EndsWith("_Default_Card")) (wide, small, stem) = (stem[..^5].Replace("Playercard", "PlayerCard") + "_W", stem[..^13] + "_default_S", stem[..^5]);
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
                if (Stats.Package(Stats.Value(ui, "VerticalPromoImage")) is { } tall) images.Add(($"bundle:{b}:tall", tall));
                if (Stats.Package(Stats.Value(ui, "DisplayIcon2")) is { } across) picture = across;
                images.Add(($"bundle:{b}", picture));
                texts[$"bundle:{b}"] = name;
            } catch (Exception e) {
                Log.Step("Notice", $"bundle {b} not read: {e.Message}");
            }
    }
}
