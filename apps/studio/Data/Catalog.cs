namespace Astra.Data;

internal sealed class Catalog(Store store)
{
    private sealed record Index(string Format, int Version, Listing[] Scenes);
    private static string Short(Exception e) => e.Message.Length <= 220 ? e.Message : e.Message[..217] + "…";
    private readonly HashSet<string> reserved = new(StringComparer.OrdinalIgnoreCase);
    public bool IsReserved(string id) => reserved.Contains(id);
    public IReadOnlyList<Scene> Discover()
    {
        var found = new List<Scene>();
        reserved.Clear();
        // Reserve generator aliases even when a built-in preview needs repair.
        reserved.UnionWith(["meridian", "orbital", "orbital-megastructure", "rt64", "crystal-cavern", "cavern", "mirror", "studio"]);
        string folder = store.Paths.Library;
        try
        {
            var index = Store.Read<Index>(Path.Combine(folder, "index.json"));
            Check.That(index is { Format: "astra.library", Version: 1, Scenes.Length: > 0 and <= 128 },
                "Unknown library format.");
            Dictionary<string, Dictionary<string, double>> moments = [];
            try { moments = Store.Read<Dictionary<string, Dictionary<string, double>>>(Path.Combine(folder, "moments.json")); }
            catch (Exception error) { store.Record("Preview times unavailable / " + Short(error)); }
            foreach (var listing in index.Scenes)
            {
                try
                {
                    Check.That(listing != null && Check.Id(listing.Id), "Invalid built-in scene ID.");
                    reserved.Add(listing!.Id);
                    Check.That(found.All(s => s.Id != listing.Id), "Duplicate scene ID.");
                    var previews = Path.Combine(folder, "previews", listing.Id);
                    var data = Store.Read<Descriptor>(Path.Combine(previews, "scene.json"));
                    data.Validate();
                    listing.Validate(data);
                    if (listing.Id != "orbital-megastructure")
                        Check.That(File.Exists(Path.Combine(store.Paths.Root, "scenes", listing.Id + ".json")),
                            "The scene file is missing. Extract the complete package.");
                    var scene = new Scene { Listing = listing, Project = listing.Id, Data = data, Previews = previews,
                        Moments = moments.GetValueOrDefault(listing.Id) ?? [], Profile = store.LoadProfile(listing, data) };
                    found.Add(scene);
                }
                catch (Exception ex) { store.Notice($"Could not open {listing?.Title ?? "a built-in scene"}. {Short(ex)}"); }
            }
        }
        catch (Exception ex) { store.Notice($"The built-in library needs repair. {Short(ex)}"); }
        foreach (var directory in Directory.EnumerateDirectories(store.Paths.Packages).Order(StringComparer.OrdinalIgnoreCase))
        {
            try
            {
                if (IsReserved(Path.GetFileName(directory))) throw new InvalidDataException("This ID is reserved.");
                var item = Packages.ReadInstalled(store, directory);
                Check.That(found.All(s => s.Id != item.Id), "Duplicate package.");
                found.Add(item);
            }
            catch (Exception ex) { store.Notice($"Skipped {Path.GetFileName(directory)}. {Short(ex)}"); }
        }
        return found;
    }
}
