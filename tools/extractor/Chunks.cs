using System.Numerics;
using System.Security.Cryptography;
using K4os.Compression.LZ4;

// The colors of a skin repeat almost everything: model, animations, hands and most textures. Here the skin file is cut into
// chunks and each equal chunk is stored only once, compressed, in "chunks".
// The skin file becomes a list: usual tag, "JUNT", how many, total size and, per chunk, 16 bytes of identity and the size. The
// app rebuilds it in the engine's Chunks module.
static class Chunks {
    const int Smallest = 32 << 10, Largest = 1 << 20;
    const uint Cut = (1u << 18) - 1;
    static readonly uint[] Table = Rolled();

    static uint[] Rolled() {
        var t = new uint[256];
        var x = 0x9E3779B97F4A7C15ul;
        for (var i = 0; i < 256; i++) {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            t[i] = (uint)(x >> 32);
        }
        return t;
    }

    public static bool IsSplit(string file) {
        using var f = File.OpenRead(file);
        var b = new byte[8];
        return f.ReadAtLeast(b, 8, false) == 8 && b.AsSpan(4, 4).SequenceEqual("JUNT"u8);
    }

    // What no skin uses anymore, after many were read again. Only with no other reading of skins going on. What is recent stays.
    public static void Clean(string cache) {
        var folder = Path.Combine(cache, "chunks");
        if (!Directory.Exists(folder)) return;
        var used = new HashSet<string>();
        foreach (var file in Directory.GetFiles(Path.Combine(cache, "skins"), "*.weapon")) {
            if (!IsSplit(file)) continue;
            var b = File.ReadAllBytes(file);
            for (var i = 20; i + 20 <= b.Length; i += 20) used.Add(Convert.ToHexStringLower(b, i, 16));
        }
        foreach (var f in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories))
            if (!used.Contains(Path.GetFileName(f)) && File.GetLastWriteTimeUtc(f) < DateTime.UtcNow.AddHours(-1))
                try { File.Delete(f); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) {}
    }

    public static void Split(string file, string cache) {
        var b = File.ReadAllBytes(file);
        if (b.Length < 8 || b.AsSpan(4, 4).SequenceEqual("JUNT"u8)) return;

        var leftover = new byte[LZ4Codec.MaximumOutputSize(Largest)];
        var list = new List<(byte[] Id, int N)>();
        for (int ini = 4, i = 4; ini < b.Length; ini = i) {
            // The cut depends only on the surrounding content, so equal parts in different files land in the same chunks.
            var end = Math.Min(b.Length, ini + Largest);
            uint g = 0;
            for (i = Math.Min(end, ini + Smallest); i < end;) {
                g = BitOperations.RotateLeft(g, 1) ^ Table[b[i]] ^ (i - 32 >= ini + Smallest ? Table[b[i - 32]] : 0);
                i++;
                if ((g & Cut) == 0) break;
            }
            var p = b.AsSpan(ini, i - ini);
            var id = SHA256.HashData(p)[..16];
            list.Add((id, p.Length));
            var name = Convert.ToHexStringLower(id);
            var folder = Path.Combine(cache, "chunks", name[..2]);
            var target = Path.Combine(folder, name);
            if (File.Exists(target)) continue;
            Directory.CreateDirectory(folder);
            var tmp = $"{target}.{Environment.ProcessId}.{Environment.CurrentManagedThreadId}";
            // LZ4, which the engine opens by itself under Wine too. What does not get smaller stays as it is, and its size says so.
            var gave = LZ4Codec.Encode(p, leftover, LZ4Level.L09_HC);
            using (var f = File.Create(tmp)) f.Write(gave > 0 && gave < p.Length ? leftover.AsSpan(0, gave) : p);
            // another worker stored the same chunk before
            try { File.Move(tmp, target); } catch (IOException) when (File.Exists(target)) { File.Delete(tmp); }
        }
        var isNew = file + ".parcial";
        using (var w = new BinaryWriter(File.Create(isNew))) {
            w.Write(b, 0, 4);
            w.Write("JUNT"u8);
            w.Write(list.Count);
            w.Write((long)b.Length);
            foreach (var (id, n) in list) {
                w.Write(id);
                w.Write(n);
            }
        }
        File.Move(isNew, file, true);
    }
}
