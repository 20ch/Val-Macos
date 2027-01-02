using System.Buffers.Binary;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CUE4Parse.Encryption.Aes;
using CUE4Parse.UE4.Pak;
using CUE4Parse.UE4.Versions;

// Downloads the files of VALORANT from the public servers of Riot, as the Riot Client does, without installing the game: download <folder>
// The folder is the one of the .env file. Only what is missing or changed is downloaded, and it can be stopped and called again.
// The key is tried with the first files, which are small, before the other 30 GB.
// What it says, for src/platform/mac/launcher.mm, with tabs: VERSION <branch>, CHECKING, SIZE <bytes>, GOT <bytes of them>, READY, and KEY, SPACE or FAILED <why>.
// How it is kept in .manifest is the same as in mac/manifest.py, so that what one began the other ends.
static partial class Download {
    const string Cdn = "https://valorant.dyn.riotcdn.net/channels/public";
    // the packages, without the languages that are not English: the extractor only reads that one
    const string OnlyPackages = @"^ShooterGame/Content/Paks/(?!(?!en_US)[a-z]{2}_[A-Z]{2}_)";
    // and the video behind the lobby
    const string Wanted = OnlyPackages + @"|^ShooterGame/Content/Movies/Menu/.*Homescreen\.mp4$";
    const string Paks = "ShooterGame/Content/Paks/";

    readonly record struct Chunk(ulong Bundle, long At, int Packed, int Size);
    sealed record Entry(long Size, ulong[] Chunks);
    sealed record Piece(long At, int Packed, int Size, List<(string File, long At)> Places);
    sealed record Job(ulong Bundle, List<Piece> Pieces, string Name);

    static readonly HttpClient Web = new(new SocketsHttpHandler { MaxConnectionsPerServer = 24, AutomaticDecompression = System.Net.DecompressionMethods.All }) {
        Timeout = TimeSpan.FromSeconds(90)
    };

    static void Say(string what, string more = "") {
        lock (Web) {
            Console.WriteLine(more == "" ? what : what + "\t" + more.ReplaceLineEndings(" "));
            Console.Out.Flush();
        }
    }

    public static async Task<int> Run(string home) {
        try {
            Web.DefaultRequestHeaders.UserAgent.ParseAdd("curl/8");
            return await Everything(Path.GetFullPath(home));
        } catch (SettingsException e) {
            Say("KEY", e.Message);
            return 3;
        } catch (IOException e) when (e.HResult is 28 or unchecked((int)0x80070070) || e.Message.Contains("No space", StringComparison.OrdinalIgnoreCase)) {
            Say("SPACE", "The disk is full.");
        } catch (Exception e) {
            Say("FAILED", e is HttpRequestException or TaskCanceledException ? "The server did not answer. Check the connection and try again." : e.Message);
        }
        return 1;
    }

    static async Task<int> Everything(string home) {
        var key = Settings.Need("VAL_AES_KEY");
        if (!KeyShape().IsMatch(key)) throw new SettingsException("The key is 0x and 64 hexadecimal digits.");
        using var said = JsonDocument.Parse(await Get("https://valorant-api.com/v1/version", turns: 3));
        var version = said.RootElement.GetProperty("data");
        string manifest = version.GetProperty("manifestId").GetString()!, branch = version.GetProperty("branch").GetString()!;
        if (!ManifestShape().IsMatch(manifest)) throw new InvalidDataException("The version of VALORANT could not be read.");
        Say("VERSION", branch);
        string local = Path.Combine(home, "local"), mark = Path.Combine(local, "version.txt"), mappings = Path.Combine(local, "valorant.usmap");
        Directory.CreateDirectory(local);

        string folder = Path.Combine(home, "valorant"), keep = Path.Combine(folder, ".manifest");
        Directory.CreateDirectory(keep);
        string now = Path.Combine(keep, manifest), complete = now + ".complete", progress = now + ".progress";
        var whole = File.Exists(complete) && RuleOf(complete) == Wanted;
        if (!File.Exists(now)) Write(now, await Get($"{Cdn}/releases/{manifest}.manifest"));
        var (chunks, files) = Parse(File.ReadAllBytes(now));
        var wanted = files.Where(f => Regex.IsMatch(f.Name, Wanted)).ToList();
        if (wanted.Count == 0) throw new InvalidDataException("This version of VALORANT is made in another way: Val-Macos has to be updated.");
        var jobs = whole ? [] : Missing(folder, keep, chunks, wanted);
        var done = File.Exists(progress) ? File.ReadAllLines(progress).Select(l => l.Trim()).ToHashSet() : [];
        var total = jobs.Sum(j => j.Pieces.Sum(p => (long)p.Packed));
        jobs.RemoveAll(j => done.Contains(j.Name));
        long left = jobs.Sum(j => j.Pieces.Sum(p => (long)p.Packed)), unpacked = jobs.Sum(j => j.Pieces.Sum(p => (long)p.Size * p.Places.Count));

        Say("CHECKING");
        if (!await Opens(keep, chunks, wanted, key))
            throw new SettingsException($"This key does not open VALORANT {branch[(branch.IndexOf('-') + 1)..]}. Each version may have a new one.");
        // after the key: with the one of the version before, what was there stays as it was
        if (!File.Exists(mappings) || !File.Exists(mark) || File.ReadAllText(mark).Trim() != branch) {
            Write(mappings, await Get(version.GetProperty("mappingsUrl").GetString()!));
            File.WriteAllText(mark, branch + "\n");
        }
        // what the game reads from them later needs its place too. A new version goes over the one before
        var free = new DriveInfo(folder).AvailableFreeSpace;
        var needs = Directory.GetFiles(keep, "*.complete").Length > 0 ? 0 : unpacked + (10L << 30);
        if (needs > free) {
            Say("SPACE", $"{needs / 1e9:0} GB are needed, and {free / 1e9:0} GB are free.");
            return 1;
        }
        foreach (var (name, entry) in wanted) {
            var file = Path.Combine(folder, name);
            Directory.CreateDirectory(Path.GetDirectoryName(file)!);
            using var f = new FileStream(file, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.ReadWrite);
            if (f.Length != entry.Size) f.SetLength(entry.Size);
        }
        Say("SIZE", total.ToString());
        long came = total - left;
        Say("GOT", came.ToString());
        if (jobs.Count > 0) {
            using var log = new StreamWriter(progress, true) { AutoFlush = true };
            await Fetch(folder, jobs, log, n => {
                var all = Interlocked.Add(ref came, n);
                if (Environment.TickCount64 - Interlocked.Read(ref told) < 200) return;
                Interlocked.Exchange(ref told, Environment.TickCount64);
                Say("GOT", all.ToString());
            });
        }
        foreach (var old in Directory.GetFiles(keep))
            if (old != now && old != complete) File.Delete(old);
        File.WriteAllText(complete, Wanted);
        Say("READY", branch);
        return 0;
    }

    static long told;

    static void Write(string file, byte[] data) {
        File.WriteAllBytes(file + ".part", data);
        File.Move(file + ".part", file, true);
    }

    // a complete download says which files it was of; before there was only one answer
    static string RuleOf(string complete) => File.ReadAllText(complete) is { Length: > 0 } rule ? rule : OnlyPackages;

    // The smallest package has the same key as the others.
    static async Task<bool> Opens(string keep, Dictionary<ulong, Chunk> chunks, List<(string Name, Entry Entry)> wanted, string key) {
        var (name, entry) = wanted.Where(f => f.Name.StartsWith(Paks) && f.Name.EndsWith(".pak")).MinBy(f => f.Entry.Size);
        if (name == null || entry.Size > 64 << 20) return true;  // opening the game says it
        var file = Path.Combine(keep, "key.pak");
        try {
            using (var f = File.Create(file)) {
                using var zstd = new ZstdSharp.Decompressor();
                foreach (var c in entry.Chunks.Select(id => chunks[id]))
                    f.Write(zstd.Unwrap(await Get($"{Cdn}/bundles/{c.Bundle:X16}.bundle", c.At, c.At + c.Packed), c.Size));
            }
            using var package = new PakFileReader(file, new VersionContainer(EGame.GAME_Valorant));
            return !package.IsEncrypted || package.TestAesKey(new FAesKey(key));
        } finally {
            File.Delete(file);
        }
    }

    static async Task<byte[]> Get(string address, long first = -1, long last = -1, int turns = 8) {
        for (var turn = 1;; turn++) {
            try {
                using var ask = new HttpRequestMessage(HttpMethod.Get, address);
                if (first >= 0) ask.Headers.Range = new RangeHeaderValue(first, last - 1);
                using var answer = await Web.SendAsync(ask);
                answer.EnsureSuccessStatusCode();
                var data = await answer.Content.ReadAsByteArrayAsync();
                if (first < 0) return data;
                if (answer.StatusCode == System.Net.HttpStatusCode.OK) data = data[(int)first..(int)last];
                return data.Length == last - first ? data : throw new HttpRequestException("cut short");
            } catch (Exception e) when (turn < turns && e is HttpRequestException { StatusCode: null or >= System.Net.HttpStatusCode.InternalServerError } or IOException or TaskCanceledException) {
                await Task.Delay(500 << turn);
            }
        }
    }

    static async Task Fetch(string folder, List<Job> jobs, StreamWriter log, Action<long> came) {
        var open = new Dictionary<string, Microsoft.Win32.SafeHandles.SafeFileHandle>();
        try {
            foreach (var file in jobs.SelectMany(j => j.Pieces).SelectMany(p => p.Places).Select(p => p.File).Distinct())
                open[file] = File.OpenHandle(Path.Combine(folder, file), FileMode.Open, FileAccess.ReadWrite, FileShare.ReadWrite);
            await Parallel.ForEachAsync(jobs, new ParallelOptions { MaxDegreeOfParallelism = 16 }, async (job, _) => {
                long first = job.Pieces[0].At, last = job.Pieces[^1].At + job.Pieces[^1].Packed;
                var data = await Get($"{Cdn}/bundles/{job.Bundle:X16}.bundle", first, last);
                using var zstd = new ZstdSharp.Decompressor();
                foreach (var p in job.Pieces) {
                    var piece = zstd.Unwrap(data.AsSpan((int)(p.At - first), p.Packed), p.Size);
                    if (piece.Length != p.Size) throw new InvalidDataException("A piece came damaged. Try again.");
                    foreach (var (file, at) in p.Places) RandomAccess.Write(open[file], piece, at);
                }
                lock (jobs) log.WriteLine(job.Name);
                came(job.Pieces.Sum(p => (long)p.Packed));
            });
        } finally {
            foreach (var f in open.Values) f.Dispose();
        }
    }

    // What the version before left in the same place stays. Neighbours are asked for together, up to 8 MB.
    static List<Job> Missing(string folder, string keep, Dictionary<ulong, Chunk> chunks, List<(string Name, Entry Entry)> wanted) {
        var before = new Dictionary<string, Dictionary<long, ulong>>();
        foreach (var old in Directory.GetFiles(keep, "*.complete")) {
            var (c, files) = Parse(File.ReadAllBytes(old[..^".complete".Length]));
            var rule = RuleOf(old);
            before = files.Where(f => Regex.IsMatch(f.Name, rule)).ToDictionary(f => f.Name, f => Layout(c, f.Entry.Chunks).ToDictionary(x => x.At, x => x.Id));
        }
        var needed = new Dictionary<ulong, SortedDictionary<(long, int, int), List<(string, long)>>>();
        foreach (var (name, entry) in wanted) {
            var had = before.TryGetValue(name, out var b) && File.Exists(Path.Combine(folder, name)) ? b : [];
            foreach (var (at, id) in Layout(chunks, entry.Chunks)) {
                if (had.TryGetValue(at, out var same) && same == id) continue;
                var c = chunks[id];
                if (!needed.TryGetValue(c.Bundle, out var pieces)) needed[c.Bundle] = pieces = [];
                if (!pieces.TryGetValue((c.At, c.Packed, c.Size), out var places)) pieces[(c.At, c.Packed, c.Size)] = places = [];
                places.Add((name, at));
            }
        }
        var jobs = new List<Job>();
        foreach (var (bundle, pieces) in needed) {
            var group = new List<Piece>();
            void Add() => jobs.Add(new Job(bundle, group, NameOf(bundle, group)));
            foreach (var ((at, packed, size), places) in pieces) {
                if (group.Count > 0 && (at - (group[^1].At + group[^1].Packed) > 1 << 16 || at + packed - group[0].At > 8 << 20)) {
                    Add();
                    group = [];
                }
                group.Add(new Piece(at, packed, size, places));
            }
            Add();
        }
        return jobs;
    }

    // as manifest.py names it
    static string NameOf(ulong bundle, List<Piece> group) {
        var s = new StringBuilder($"({bundle}, [");
        s.AppendJoin(", ", group.Select(p => $"(({p.At}, {p.Packed}, {p.Size}), [{string.Join(", ", p.Places.Select(q => $"('{q.File}', {q.At})"))}])"));
        return Convert.ToHexStringLower(MD5.HashData(Encoding.UTF8.GetBytes(s.Append("])").ToString())));
    }

    static IEnumerable<(long At, ulong Id)> Layout(Dictionary<ulong, Chunk> chunks, ulong[] ids) {
        long at = 0;
        foreach (var id in ids) {
            yield return (at, id);
            at += chunks[id].Size;
        }
    }

    // A table of FlatBuffers.
    readonly struct Table(byte[] b, int at) {
        static int Int(byte[] b, int at) => BinaryPrimitives.ReadInt32LittleEndian(b.AsSpan(at));
        int Field(int i) {
            var v = at - Int(b, at);
            var x = 4 + 2 * i < BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(v)) ? BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(v + 4 + 2 * i)) : 0;
            return x == 0 ? 0 : at + x;
        }
        public ulong Id(int i) => Field(i) is var o and not 0 ? BinaryPrimitives.ReadUInt64LittleEndian(b.AsSpan(o)) : 0;
        public int Number(int i) => Field(i) is var o and not 0 ? Int(b, o) : 0;
        (int At, int Count) Vector(int i) => Field(i) is var o and not 0 ? (o + Int(b, o) + 4, Int(b, o + Int(b, o))) : (0, 0);
        public string Text(int i) => Vector(i) is var (o, n) ? Encoding.UTF8.GetString(b, o, n) : "";
        public IEnumerable<Table> Tables(int i) {
            var (o, n) = Vector(i);
            for (var k = 0; k < n; k++) yield return new Table(b, o + 4 * k + Int(b, o + 4 * k));
        }
        public ulong[] Ids(int i) {
            var (o, n) = Vector(i);
            var r = new ulong[n];
            for (var k = 0; k < n; k++) r[k] = BinaryPrimitives.ReadUInt64LittleEndian(b.AsSpan(o + 8 * k));
            return r;
        }
    }

    static (Dictionary<ulong, Chunk>, List<(string Name, Entry Entry)>) Parse(byte[] data) {
        if (data.Length < 28 || Encoding.ASCII.GetString(data, 0, 4) != "RMAN") throw new InvalidDataException("The list of files of VALORANT came damaged. Try again.");
        int Int(int at) => BinaryPrimitives.ReadInt32LittleEndian(data.AsSpan(at));
        using var zstd = new ZstdSharp.Decompressor();
        var b = zstd.Unwrap(data.AsSpan(Int(8), Int(12)), Int(24)).ToArray();
        var top = new Table(b, BinaryPrimitives.ReadInt32LittleEndian(b));
        var chunks = new Dictionary<ulong, Chunk>();
        foreach (var bundle in top.Tables(0)) {
            long at = 0;
            foreach (var c in bundle.Tables(1)) {
                chunks[c.Id(0)] = new Chunk(bundle.Id(0), at, c.Number(1), c.Number(2));
                at += c.Number(1);
            }
        }
        var folders = top.Tables(3).ToDictionary(t => t.Id(0), t => (Name: t.Text(2), Up: t.Id(1)));
        var files = new List<(string, Entry)>();
        foreach (var t in top.Tables(2)) {
            var name = t.Text(3);
            for (var at = t.Id(1); folders.TryGetValue(at, out var f) && f.Name != ""; at = f.Up) name = f.Name + "/" + name;
            files.Add((name, new Entry((long)t.Id(2), t.Ids(7))));
        }
        return (chunks, files);
    }

    [GeneratedRegex("^0x[0-9a-fA-F]{64}$")] private static partial Regex KeyShape();
    [GeneratedRegex("^[0-9A-F]{16}$")] private static partial Regex ManifestShape();
}
