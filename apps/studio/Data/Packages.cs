using Astra.Runtime;
using System.Security.Cryptography;
using System.IO.Compression;
using System.Text.RegularExpressions;

namespace Astra.Data;

internal sealed class Packages(Store store, Catalog catalog, Renderer renderer)
{
    private const int MaxFiles = 192;
    private const int MaxBytes = 64 * 1024 * 1024;
    private const int MaxScene = 1024 * 1024;
    private static readonly JsonSerializerOptions Strict = new(Store.Json)
    {
        UnmappedMemberHandling = JsonUnmappedMemberHandling.Disallow
    };
    private sealed record Package
    {
        public string Format { get; init; } = "";
        public int Version { get; init; }
        public int Engine { get; init; }
        public string Id { get; init; } = "";
        public string Title { get; init; } = "";
        public string Subtitle { get; init; } = "";
        public string Description { get; init; } = "";
        public string Entry { get; init; } = "";
        public string Wallpaper { get; init; } = "";
        public int Seconds { get; init; } = 30;
        public string Author { get; init; } = "";
        public string License { get; init; } = "";
        public string Revision { get; init; } = "1.0";
        public Listing Listing(Descriptor data)
        {
            var row = new Listing
            {
                Id = Id, Title = Title, Subtitle = Subtitle, Author = Author, License = License,
                Revision = Revision, Description = Description, Seconds = Seconds,
                Entry = Entry == "" ? data.Entry : Entry,
                Wallpaper = Wallpaper == "" ? data.Entry : Wallpaper
            };
            row.Validate(data);
            return row;
        }
    }
    private sealed record Receipt(int Version, Dictionary<string,string> Files);
    private static Package Header(string directory)
    {
        var bytes = Store.ReadBounded(Path.Combine(directory, "manifest.json"), 32768);
        var doc = JsonSerializer.Deserialize<Package>(bytes, Strict);
        Check.That(doc is { Format: "astra.package", Version: 1, Engine: 2 },
            "Choose an Astra package for engine 2.");
        Check.That(Check.Id(doc!.Id), "Invalid package ID.");
        Check.Text(doc.Title, 64); Check.Text(doc.Subtitle, 96); Check.Text(doc.Description, 480);
        Check.Text(doc.Author, 96); Check.Text(doc.Revision, 32);
        if (doc.License != "") Check.Text(doc.License, 160);
        Check.Range(doc.Seconds, 1, 3600);
        if (doc.Entry != "") Check.That(Check.Key(doc.Entry), "Invalid entry camera.");
        if (doc.Wallpaper != "") Check.That(Check.Key(doc.Wallpaper), "Invalid wallpaper camera.");
        return doc;
    }
    private static void NoLink(string path)
    {
        Check.That((File.GetAttributes(path) & FileAttributes.ReparsePoint) == 0, "Links are not allowed in a scene.");
    }
    private static bool Allowed(string relative)
    {
        if (relative is "manifest.json" or "scene.json") return true;
        return relative.StartsWith("assets/", StringComparison.Ordinal) &&
            Path.GetExtension(relative).ToLowerInvariant() is ".gltf" or ".glb" or ".obj" or ".stl" or ".bin";
    }
    private static string Local(string root, string name, bool existing = false)
    {
        Check.That(name.Length is > 0 and <= 180, "Invalid package path.");
        string[] parts = name.Split('/');
        Check.That(parts.Length <= 8, "Too many nested folders.");
        string path = root;
        foreach (string part in parts)
        {
            Check.That(Regex.IsMatch(part, @"\A[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,71}\z") &&
                !part.EndsWith('.') && !Check.Reserved(part), "Use simple relative file names in a scene package.");
            path = Path.Combine(path, part);
            if (existing)
            {
                if (!File.Exists(path) && !Directory.Exists(path))
                    throw new InvalidDataException($"The package is missing {name}.");
                NoLink(path);
            }
        }
        return path;
    }
    private static IEnumerable<string> FilesUnder(string root)
    {
        NoLink(root);
        var queue = new Queue<string>();
        queue.Enqueue(root);
        int entries = 0;
        while (queue.TryDequeue(out var dir))
        {
            foreach (var item in Directory.EnumerateFileSystemEntries(dir))
            {
                Check.That(++entries <= MaxFiles + 32, "Too many package entries.");
                NoLink(item);
                string relative = Path.GetRelativePath(root, item).Replace('\\', '/');
                _ = Local(root, relative);
                if (Directory.Exists(item)) queue.Enqueue(item);
                else yield return relative;
            }
        }
    }
    private static void Extract(string source, string stage, CancellationToken token)
    {
        Directory.CreateDirectory(stage);
        long total = 0;
        var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        void Copy(string name, long size, Stream input)
        {
            token.ThrowIfCancellationRequested();
            string destination = Local(stage, name);
            Check.That(Allowed(name) && used.Add(name), "Unsupported or duplicate file in package.");
            Check.That(used.Count <= MaxFiles && size > 0 && size <= MaxBytes - total, "The package exceeds the import limit.");
            total += size;
            Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
            using var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None);
            var buffer = new byte[65536];
            for (long left = size; left > 0;)
            {
                token.ThrowIfCancellationRequested();
                int n = input.Read(buffer.AsSpan(0, (int)Math.Min(left, buffer.Length)));
                Check.That(n > 0, "Incomplete package entry.");
                left -= n;
                output.Write(buffer, 0, n);
            }
            Check.That(input.ReadByte() == -1, "Incorrect package size.");
        }
        NoLink(source);
        if (Path.GetFileName(source).Equals("manifest.json", StringComparison.OrdinalIgnoreCase))
        {
            string root = Path.GetDirectoryName(Path.GetFullPath(source))!;
            foreach (var name in FilesUnder(root))
            {
                Check.That(Allowed(name), "Use a dedicated folder containing the manifest, scene and model data only.");
                using var input = File.OpenRead(Local(root, name, true));
                Copy(name, input.Length, input);
            }
        }
        else
        {
            Check.That(Path.GetExtension(source).Equals(".astra", StringComparison.OrdinalIgnoreCase), "Choose an .astra file or manifest.json.");
            using var file = File.OpenRead(source);
            Check.That(file.Length <= MaxBytes + 1048576, "The package exceeds 64 MiB.");
            using var zip = new ZipArchive(file, ZipArchiveMode.Read);
            Check.That(zip.Entries.Count <= MaxFiles + 32, "Too many files.");
            foreach (var entry in zip.Entries)
            {
                Check.That(((entry.ExternalAttributes >> 16) & 0xf000) != 0xa000 &&
                    (entry.ExternalAttributes & (int)FileAttributes.ReparsePoint) == 0, "Links are not supported.");
                string name = entry.FullName;
                if (name.EndsWith('/'))
                {
                    _ = Local(stage, name[..^1]);
                    Check.That(name.StartsWith("assets/", StringComparison.Ordinal) && entry.Length == 0,
                        "Only the assets directory is allowed.");
                    continue;
                }
                using var input = entry.Open();
                Copy(name, entry.Length, input);
            }
        }
        Check.That(used.Contains("manifest.json") && used.Contains("scene.json"), "A manifest and scene.json are required.");
        VerifyProject(stage);
    }
    private static void VerifyProject(string directory)
    {
        var scene = Store.Read<JsonElement>(Local(directory, "scene.json", true), MaxScene);
        Check.That(scene.ValueKind == JsonValueKind.Object &&
            scene.TryGetProperty("format", out var format) && format.ValueKind == JsonValueKind.String &&
            format.GetString() == "astra.scene" && scene.TryGetProperty("version", out var version) &&
            version.ValueKind == JsonValueKind.Number && version.TryGetInt32(out int number) && number == 1,
            "A package must contain a version 1 Astra scene.");
        if (!scene.TryGetProperty("assets", out var assets)) return;
        Check.That(assets.ValueKind == JsonValueKind.Array && assets.GetArrayLength() <= 256,
            "Use an array of up to 256 assets in scene.json.");
        foreach (var asset in assets.EnumerateArray())
        {
            Check.That(asset.ValueKind == JsonValueKind.Object, "An asset in scene.json is incomplete.");
            if (!asset.TryGetProperty("file", out var property)) continue;
            Check.That(property.ValueKind == JsonValueKind.String, "An asset file name must be a string.");
            string name = property.GetString() ?? "";
            Check.That(Allowed(name) && name.StartsWith("assets/", StringComparison.Ordinal), "Models must be under assets/.");
            string model = Local(directory, name, true);
            Check.That(File.Exists(model), "A model referenced by this scene is missing.");
            if (!name.EndsWith(".gltf", StringComparison.OrdinalIgnoreCase)) continue;
            var gltf = Store.Read<JsonElement>(model, 16 * 1024 * 1024);
            Check.That(gltf.ValueKind == JsonValueKind.Object, $"Invalid model in {name}.");
            if (!gltf.TryGetProperty("buffers", out var buffers)) continue;
            Check.That(buffers.ValueKind == JsonValueKind.Array, $"Invalid buffers in {name}.");
            foreach (var buffer in buffers.EnumerateArray())
            {
                Check.That(buffer.ValueKind == JsonValueKind.Object, $"Missing buffer details in {name}.");
                if (!buffer.TryGetProperty("uri", out var uri)) continue;
                Check.That(uri.ValueKind == JsonValueKind.String, $"Invalid buffer path in {name}.");
                string value = uri.GetString() ?? "";
                if (value.StartsWith("data:", StringComparison.Ordinal)) continue;
                Check.That(value.EndsWith(".bin", StringComparison.OrdinalIgnoreCase) &&
                    File.Exists(Local(Path.GetDirectoryName(model)!, value, true)), "Invalid glTF buffer.");
            }
        }
    }

    private static Receipt Seal(string stage)
    {
        var files = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        long total = 0;
        foreach (var name in FilesUnder(stage))
        {
            if (name == "receipt.json") continue;
            Check.That(Allowed(name) || Regex.IsMatch(name, @"\Apreviews/(scene\.json|[0-9]{2,3}\.agz)\z"), "Unexpected installed file.");
            using var file = File.OpenRead(Local(stage, name, true));
            total += file.Length;
            Check.That(total <= MaxBytes + 12 * 1024 * 1024, "Installed package exceeds its data budget.");
            files.Add(name, Convert.ToHexString(SHA256.HashData(file)));
        }
        return new Receipt(1, files);
    }
    public static void VerifyInstalled(string root)
    {
        NoLink(root);
        var saved = Store.Read<Receipt>(Local(root, "receipt.json", true));
        var actual = Seal(root);
        Check.That(saved.Version == 1 && saved.Files.Count == actual.Files.Count &&
            saved.Files.All(pair => actual.Files.TryGetValue(pair.Key, out string? hash) && hash == pair.Value),
            "This package changed after installation. Import a clean copy.");
        VerifyProject(root);
    }
    public static Scene ReadInstalled(Store store, string root)
    {
        VerifyInstalled(root);
        var manifest = Header(root);
        Check.That(manifest.Id == Path.GetFileName(root), "The package folder has the wrong ID.");
        var previews = Path.Combine(root, "previews");
        var data = Store.Read<Descriptor>(Path.Combine(previews, "scene.json"));
        data.Validate();
        var info = manifest.Listing(data);
        var scene = new Scene { Listing = info, Project = Path.Combine(root, "scene.json"), Data = data,
            Previews = previews, InstalledAt = root, Profile = store.LoadProfile(info, data) };
        Check.That(File.Exists(scene.Poster(info.Entry)), "Missing generated thumbnail.");
        return scene;
    }

    private async Task Inspect(string id, string title, string[] args, CancellationToken token)
    {
        token.ThrowIfCancellationRequested();
        var session = await renderer.Start(new RenderPlan(Mode.Install, id, title, args));
        try
        {
            var outcome = await session.Completion.WaitAsync(TimeSpan.FromSeconds(60), token);
            if (outcome.Cancelled) throw new OperationCanceledException();
            if (outcome.Error != null) throw new InvalidDataException(outcome.Error);
        }
        finally { if (!session.Completion.IsCompleted) await session.Stop(); }
    }

    public async Task<Scene> Import(string path, CancellationToken token)
    {
        Check.That(renderer.Current is null, "Stop the current scene before installing a package.");
        string stage = Path.Combine(store.Paths.Home, "staging-" + Guid.NewGuid().ToString("N"));
        try
        {
            var manifest = await Task.Run(() =>
            {
                Extract(path, stage, token);
                return Header(stage);
            }, token);
            Check.That(!catalog.IsReserved(manifest.Id), "Built-in scenes cannot be replaced.");
            var root = Path.Combine(store.Paths.Packages, manifest.Id);
            Check.That(!Directory.Exists(root), "This scene is already installed.");
            string project = Path.Combine(stage, "scene.json");
            string previews = Path.Combine(stage, "previews");
            Directory.CreateDirectory(previews);
            string file = Path.Combine(previews, "scene.json");
            await Inspect(manifest.Id, manifest.Title, ["describe", "--scene", project, "--output", file], token);
            var data = Store.Read<Descriptor>(file);
            data.Validate();
            var info = manifest.Listing(data);
            // Do not give an imported archive control of file names, the
            // graphics adapter or an external encoder during validation.
            var views = new[] { info.Entry, info.Wallpaper }.Concat(data.Cameras.Take(4).Select(c => c.Id)).Distinct();
            foreach (string view in views)
            {
                int index = Array.FindIndex(data.Cameras, c => c.Id == view);
                string cells = Path.Combine(previews, $"{index:00}.acells");
                await Inspect(info.Id, info.Title, ["preview", "--scene", project, "--preset", view, "--backend", "cpu",
                    "--quality", "performance", "--threads", "4", "--width", "1280", "--height", "720",
                    "--glyph-width", "5", "--glyph-height", "9", "--frames", "1", "--output", cells], token);
                await Task.Run(() =>
                {
                    _ = CellStream.Load(cells);
                    using (var original = File.OpenRead(cells))
                    using (var output = File.Create(Path.ChangeExtension(cells, ".agz")))
                    using (var stream = new GZipStream(output, CompressionLevel.Fastest)) original.CopyTo(stream);
                    File.Delete(cells);
                }, token);
            }
            return await Task.Run(() =>
            {
                Store.Write(Path.Combine(stage, "receipt.json"), Seal(stage));
                VerifyInstalled(stage);
                token.ThrowIfCancellationRequested();
                NoLink(store.Paths.Packages);
                Directory.Move(stage, root);
                return ReadInstalled(store, root);
            }, token);
        }
        finally
        {
            if (Directory.Exists(stage))
            {
                try { Directory.Delete(stage, true); }
                catch (Exception ex) { store.Record($"Could not clear import staging. {ex.Message}"); }
            }
        }
    }

    public void Remove(Scene scene)
    {
        Check.That(!scene.BuiltIn && Check.Id(scene.Id) && !catalog.IsReserved(scene.Id), "Built-in scenes are protected.");
        string root = Path.Combine(store.Paths.Packages, scene.Id);
        NoLink(store.Paths.Packages);
        Check.That(root == scene.InstalledAt, "Unexpected scene location.");
        Check.That(renderer.Current?.Plan.Id != scene.Id, "Stop this scene before removing it.");
        NoLink(root);
        // Only retire the app-owned copy. Source downloads and personal
        // artwork are never removed. The removed copy can be recovered.
        string removed = Path.Combine(store.Paths.Home, "Removed");
        Directory.CreateDirectory(removed);
        NoLink(removed);
        Directory.Move(root, Path.Combine(removed, scene.Id + "-" + Guid.NewGuid().ToString("N")));
    }
}
