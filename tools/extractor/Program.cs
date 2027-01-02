// Command line of the extractor. It only reads the game files installed on this computer.
// The game runs under Wine, where the disk of the Mac is Z:
if (!OperatingSystem.IsWindows())
    for (var i = 0; i < args.Length; i++)
        if (args[i].StartsWith("Z:", StringComparison.OrdinalIgnoreCase)) args[i] = args[i][2..].Replace('\\', '/');
if (args.Length < 1) {
    Console.Error.WriteLine("""
        usage: extractor <command> [arguments]
          download <folder>                              the files of VALORANT, from the servers of Riot
          setup <data folder>                            map, bot, weapons and knife: what the game needs to open
          all <data folder> [part of the name]           every weapon and skin
          refresh <data folder> <file>...                files that are already there, again
          weapons <data folder> <weapon>...              weapons and their skin lists
          skin <output.weapon> <chroma> <level>          one skin
          skins <output.skins> <weapon>                  skin list of a weapon
          table <output.txt>                             stats of the weapons
          levels <output.txt>                            the levels of the skins
          hands <data folder> [part of the name]         first person arms of the agents
          agents <data folder> [part of the name]        whole body of the agents, for the bots
          surfaces <data folder>                         steps of the agents and bullets, by surface
          voices <data folder> [agent to read first]     narration: the lines of the announcer and of the agents
          impacts <output.fx>                            marks and blood
          hud <output.hud>                               drawings and fonts of the HUD
          client <output.hud>                            what the main menu shows: lobby, queues, cards, agents and bundles
          buddies <output.hud>                           pictures and names of what may hang from a weapon
          buddy <name> <output.buddy>                    one of them
          music <folder>                                 the music of the menus
          icons <data folder> [part of the name]         pictures of the skins, for the Collection
          bot <output.bot>                               the bot
          spike <output.spike>                           the spike and its defuser
          abilities <agent> <output.abilities>           what is seen and heard of the abilities of an agent
          map <map code> <output.map>                    a map
          maps <data folder> [mark of the file]          the maps that are not there yet
          sky <output.map>                               the sky of Ascent and what is seen far away
          air <map code> <output.map>                    only the light in the air of a map
          kill-banners <data folder> [part of the name]  kill banners
          banner-list <data folder> | skull <data folder>
        The other commands only study the game files: see StudyCommands.cs.
        """);
    return 2;
}
Parent.Watch();
if (args[0] == "download") return await Download.Run(args[1]);
CUE4Parse.FileProvider.DefaultFileProvider p;
try {
    p = Game.Open();
} catch (SettingsException e) {
    Log.Step("Check the .env file", e.Message);
    return 3;
}
if (args[0] == "all")
    return Extract.Everything(p, args[1], args.ElementAtOrDefault(2));  // all skins at once: all <data folder> [part of the name]
if (args[0] == "split") {
    // cuts the skins that are still whole: split <data folder>
    Parallel.ForEach(Directory.GetFiles(Path.Combine(args[1], "skins"), "*.weapon"), new ParallelOptions { MaxDegreeOfParallelism = 6 }, f => Chunks.Split(f, args[1]));
    return 0;
}
if (args[0] == "worker") return Extract.Worker(p, args[1], int.Parse(args[2]), int.Parse(args[3]), int.Parse(args[4]));
if (args[0] == "setup") {
    var folder = Directory.CreateDirectory(args[1]).FullName;
    new Map(p, "Ascent").ConvertAsset(Path.Combine(folder, "Ascent.map"));
    new Map(p, "Ascent").ConvertSky(Path.Combine(folder, "Sky.map"));
    new Weapon(p).Bot(Path.Combine(folder, "Bot.bot"));
    foreach (var f in new[] { "Ascent.map", "Sky.map", "Bot.bot" }) Versions.Done(Path.Combine(folder, f));
    ReadWeapons(folder, Weapon.All.Select(a => a.Name).Append("Knife"));
    return 0;
}
if (args[0] == "refresh") return Refresh.Files(p, args[1], args.Skip(2));
if (args[0] == "air") new Map(p, args[1]).ConvertAir(args[2]);
if (args[0] == "sky") {
    new Map(p, "Ascent").ConvertSky(args[1]);
    return Keep(args[1]);
}
if (args[0] == "map") {
    new Map(p, args[1]).ConvertAsset(args[2]);
    return Keep(args[2]);
}
if (args[0] == "maps") {
    // the maps that are not there yet, one at a time, and then how each agent is chosen: maps <data folder> [version of the file]
    var bad = 0;
    foreach (var map in Map.All.Append("Select")) {
        var file = Path.Combine(args[1], map + ".map");
        if (Mark(file) is {} mark && mark == (args.ElementAtOrDefault(2) ?? mark)) continue;  // an old one is of the refresh
        try {
            new Map(p, map).ConvertAsset(file);
            Versions.Done(file);
            Console.WriteLine("MAP\t" + map);
        } catch (Exception e) {
            Console.WriteLine($"KEPT\t{map}\t{e.Message.Split('\n')[0]}");
            bad++;
        }
    }
    return bad + Weapon.Selects(p, args[1], null) > 0 ? 1 : 0;
}
if (args[0] == "select") return Weapon.Selects(p, args[1], args.ElementAtOrDefault(2));
if (args[0] == "finisher-list") return Keep(Path.Combine(args[1], "finishers", "list.txt"), Weapon.FinisherList(p, args[1]));
if (args[0] == "finisher") return Keep(Path.Combine(args[1], "finishers", args[2] + ".finisher"), Weapon.Finisher(p, args[1], args[2]));
if (args[0] == "levels") return Keep(args[1], Weapon.Levels(p, args[1]));
if (args[0] == "banner-list") {
    // only the list of which skin uses which banner
    KillBanners.List(p, args[1]);
    return 0;
}
if (args[0] == "kill-banners")
    // kill banners of all collections: kill-banners <data folder> [part of the name]
    return args.Length > 2 ? KillBanners.Everything(p, args[1], args[2])
        : Keep(Path.Combine(args[1], "banners", "list.txt"), KillBanners.Everything(p, args[1], null));
if (args[0] == "hands") return Weapon.Hands(p, args[1], args.ElementAtOrDefault(2));
if (args[0] == "surfaces") return Keep(Path.Combine(args[1], "surfaces", "list.txt"), Weapon.Surfaces(p, args[1]));
if (args[0] == "voices") return Weapon.Voices(p, args[1], args.ElementAtOrDefault(2));
if (args[0] == "agents") return Weapon.AgentBodies(p, args[1], args.ElementAtOrDefault(2));
if (args[0] == "skull")
    return KillBanners.Skull(p, args[1]);  // only the uncensored drawings of the kill banner: skull <data folder>
if (args[0] == "weapon") new Weapon(p, args.ElementAtOrDefault(2) ?? "Vandal").ConvertAsset(args[1]);
if (args[0] == "weapons") ReadWeapons(args[1], args.Skip(2));
if (args[0] == "bot") {
    new Weapon(p).Bot(args[1]);
    return Keep(args[1]);
}
if (args[0] == "table") return Keep(args[1], Stats.Table(p, args[1]));  // stats of the 20 weapons, for the weapons panel: table <file>
if (args[0] == "hud") return Keep(args[1], Hud.Read(p, args[1]));
if (args[0] == "client") return Keep(args[1], Client.Read(p, args[1]));
if (args[0] == "buddies") return Keep(args[1], Weapon.Buddies(p, args[1]));
if (args[0] == "buddy") return Keep(args[2], Weapon.Buddy(p, args[1], args[2]));
if (args[0] == "music") return Keep(Path.Combine(args[1], "home.music"), Sounds.Music(p, args[1]));
if (args[0] == "icons") return Icons.Everything(p, args[1], args.ElementAtOrDefault(2));
if (args[0] == "spike") {
    new Weapon(p).Spike(args[1]);
    return Keep(args[1]);
}
if (args[0] == "abilities") {
    new Weapon(p).Abilities(args[1], args[2]);
    return Keep(args[2]);
}
if (args[0] == "impacts") {
    new Weapon(p).Impacts(args[1]);
    return Keep(args[1]);
}
if (args[0] == "skins") new Weapon(p, args.ElementAtOrDefault(2) ?? "Vandal").Catalog(args[1]);
if (args[0] == "skin") {
    var made = Weapon.ConvertSkin(p, args[1], args[2], args[3]);
    // one skin takes the place of its own chunks only, as when all of them are read
    if (Path.GetDirectoryName(Path.GetFullPath(args[1])) is { } folder && Path.GetFileName(folder) == "skins")
        foreach (var file in made) Chunks.Split(file, Path.GetDirectoryName(folder)!);
    return Keep(args[1]);
}
return StudyCommands.Run(p, args);

void ReadWeapons(string folder, IEnumerable<string> names) {
    foreach (var a in names) {
        new Weapon(p, a).ConvertAsset(Path.Combine(folder, a + ".weapon"));
        new Weapon(p, a).Catalog(Path.Combine(folder, a + ".skins"));
        Versions.Done(Path.Combine(folder, a + ".weapon"));
    }
}

// The file was read whole: from now on it has the version of data_versions.txt.
// The first four letters of a file, which say how it is written; null without one.
static string? Mark(string file) {
    if (!File.Exists(file)) return null;
    using var f = File.OpenRead(file);
    var b = new byte[4];
    return f.Read(b, 0, 4) == 4 ? System.Text.Encoding.ASCII.GetString(b) : null;
}

int Keep(string file, int result = 0) {
    if (result == 0) Versions.Done(file);
    return result;
}
