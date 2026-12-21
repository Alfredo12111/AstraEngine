namespace Astra.Data;

internal sealed class Folders
{
    public static string Pictures => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.MyPictures) is { Length: > 0 } path
            ? path : Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Astra");
    public string Root { get; }
    public string Engine => Path.Combine(Root, "ascii-render.exe");
    public string Examples { get; }
    public string Library => Path.Combine(Root, "assets", "library");
    public string Home { get; }
    public string Packages => Path.Combine(Home, "Scenes");
    public string Profiles => Path.Combine(Home, "Settings");
    public string Preferences => Path.Combine(Home, "preferences.json");
    public string Log => Path.Combine(Home, "Astra.log");
    public string Profile(string id)
    {
        Check.That(Check.Id(id), "Invalid scene ID.");
        return Path.Combine(Profiles, id + ".json");
    }
    public Folders(string? data = null, string? installation = null)
    {
        var root = Path.GetFullPath(installation ?? AppContext.BaseDirectory);
        Root = File.Exists(Path.Combine(root, "Runtime", "ascii-render.exe")) ? Path.Combine(root, "Runtime") : root;
        Examples = Path.Combine(root, "examples");
        Home = Path.GetFullPath(data ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Astra"));
        Directory.CreateDirectory(Home);
        Directory.CreateDirectory(Profiles);
        Directory.CreateDirectory(Packages);
    }
}

internal sealed class Store
{
    public Folders Paths { get; }
    private readonly object io = new();
    public readonly List<string> Notices = [];
    public Store(Folders paths) { Paths = paths; }
    public static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.General)
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase, MaxDepth = 40,
        WriteIndented = true, AllowDuplicateProperties = false
    };

    public static byte[] ReadBounded(string path, int max)
    {
        using var file = File.OpenRead(path);
        Check.That(file.Length is > 0 && file.Length <= max, $"Invalid file size for {Path.GetFileName(path)}.");
        var bytes = new byte[(int)file.Length];
        file.ReadExactly(bytes);
        return bytes;
    }
    public static T Read<T>(string path, int max = 262144) =>
        JsonSerializer.Deserialize<T>(ReadBounded(path, max), Json) ?? throw new InvalidDataException("Empty JSON.");
    public static void Write<T>(string path, T value)
    {
        var temp = path + ".tmp-" + Guid.NewGuid().ToString("N");
        try
        {
            using (var file = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                JsonSerializer.Serialize(file, value, Json);
                file.Flush(true);
            }
            File.Move(temp, path, true);
        }
        finally { File.Delete(temp); }
    }
    public void Record(string message)
    {
        lock (io)
        {
            try
            {
                if (File.Exists(Paths.Log) && new FileInfo(Paths.Log).Length > 1048576)
                    File.Move(Paths.Log, Paths.Log + ".1", true);
                File.AppendAllText(Paths.Log, $"{DateTimeOffset.Now:O}  {message}{Environment.NewLine}", Encoding.UTF8);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { Debug.WriteLine(ex); }
        }
    }
    public void Notice(string message)
    {
        lock (io) Notices.Add(message);
        Record(message);
    }
    public string[] Drain()
    {
        lock (io)
        {
            string[] messages = [.. Notices];
            Notices.Clear();
            return messages;
        }
    }
    private T Load<T>(string path, Func<T> defaults, Action<T> validate)
    {
        if (!File.Exists(path)) return defaults();
        try
        {
            T data = Read<T>(path);
            validate(data);
            return data;
        }
        catch (Exception exception)
        {
            string note;
            try
            {
                File.Move(path, path + ".invalid-" + Guid.NewGuid().ToString("N"));
                note = "The original file was set aside.";
            }
            catch (Exception error) { note = error.Message; }
            Notice($"Restored defaults for {Path.GetFileName(path)}. {exception.Message} {note}");
            return defaults();
        }
    }
    public Preferences LoadPreferences() => Load(Paths.Preferences, () => new Preferences(), p => p.Validate());
    public SceneProfile LoadProfile(Listing info, Descriptor d) =>
        Load(Paths.Profile(info.Id), () => SceneProfile.From(info, d), p => p.Validate(d));

    public void Save(Preferences preferences)
    {
        preferences.Validate();
        Write(Paths.Preferences, preferences);
    }
    public void Save(Scene scene)
    {
        scene.Profile.Validate(scene.Data);
        Write(Paths.Profile(scene.Id), scene.Profile);
    }
}
