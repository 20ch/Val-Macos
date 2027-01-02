// Settings of this computer: the environment variable if set, then the .env file of VAL_ENV, or the one found from the extractor's folder up.
static class Settings {
    static readonly string? file = Find();
    static readonly Dictionary<string, string> values = Read();

    static string? Find() {
        if (Environment.GetEnvironmentVariable("VAL_ENV") is { Length: > 0 } said) return File.Exists(said) ? said : null;
        for (var d = new DirectoryInfo(AppContext.BaseDirectory); d != null; d = d.Parent)
            if (File.Exists(Path.Combine(d.FullName, ".env"))) return Path.Combine(d.FullName, ".env");
        return null;
    }

    static Dictionary<string, string> Read() {
        var r = new Dictionary<string, string>();
        foreach (var line in file == null ? [] : File.ReadLines(file)) {
            var at = line.IndexOf('=');
            if (at > 0 && !line.TrimStart().StartsWith('#')) r[line[..at].Trim()] = line[(at + 1)..].Trim().Trim('"');
        }
        return r;
    }

    public static string? Get(string name) =>
        Environment.GetEnvironmentVariable(name) is { Length: > 0 } v ? v
            : values.GetValueOrDefault(name) is { Length: > 0 } f ? f : null;

    public static string Need(string name) => Get(name)
        ?? throw new SettingsException(file == null ? "no .env file: copy .env.example to .env and fill it in" : $"{name} is empty in {file}");

    // a relative path starts at the .env file
    public static string NeedFile(string name) {
        var path = Path.GetFullPath(Need(name), Path.GetDirectoryName(file) ?? Environment.CurrentDirectory);
        return File.Exists(path) ? path : throw new SettingsException($"{name}: there is no file {path}");
    }
}

sealed class SettingsException(string message) : Exception(message);

// Started by the game with VAL_PARENT: when it closes, there is nobody to read for.
static partial class Parent {
    [System.Runtime.InteropServices.LibraryImport("libc")] private static partial int getppid();
    public static void Watch() {
        if (Environment.GetEnvironmentVariable("VAL_PARENT") is not { Length: > 0 } || OperatingSystem.IsWindows()) return;
        var first = getppid();
        new Thread(() => {
            while (getppid() == first) Thread.Sleep(1000);
            Environment.Exit(4);
        }) { IsBackground = true }.Start();
    }
}
