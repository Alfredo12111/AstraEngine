using Astra.Data;

namespace Astra.Runtime;

internal enum Mode { Viewer, Wallpaper, Terminal, Export, Preview, Install }

internal sealed record RenderPlan(Mode Mode, string Id, string Name, string[] Arguments,
    string Camera = "", string Output = "", bool Fullscreen = false, bool HiddenConsole = false)
{
    public bool Interactive => Mode is Mode.Viewer or Mode.Wallpaper or Mode.Terminal;
    public string Label => Mode switch
    {
        Mode.Wallpaper => "Wallpaper", Mode.Terminal => "Terminal",
        Mode.Export => "Export", Mode.Preview => "Preview", Mode.Install => "Import", _ => "Viewer"
    };


    // A still render uses the same camera and scene overrides as its target.
    // A video proof samples the start of the cycle before any encoding.
    public static RenderPlan Frame(Scene scene, Preferences prefs, Mode destination, string outputPath,
        int width, int height, double instant, ExportPlan? export)
    {
        var profile = scene.Profile;
        bool desktop = destination == Mode.Wallpaper;
        bool movie = export?.Video == true;
        string quality = desktop ? profile.WallpaperQuality : profile.Quality == "inherit" ? prefs.Quality : profile.Quality;
        string density = desktop ? profile.WallpaperDensity : profile.Density == "inherit" ? prefs.Density : profile.Density;
        bool fine = export == null && quality == "original" && scene.BuiltIn &&
            (scene.Data.Base == "rt64" || scene.Data.Hydrology != null);
        var still = new ExportPlan
        {
            Path = outputPath,
            Quality = export?.Quality ?? (quality == "original" ? fine ? "fine" : "quality" : quality),
            Density = export?.Density ?? density,
            Width = width, Height = height, Instant = instant,
            Camera = export?.Camera ?? (desktop ? profile.WallpaperCamera : profile.Camera),
            Fps = export?.Fps ?? (desktop ? profile.WallpaperFps : profile.Fps == 0 ? prefs.Fps : profile.Fps)
        };
        var render = Create(scene, prefs, Mode.Export, export: still);
        var args = render.Arguments.ToList();
        if (desktop)
        {
            args.Remove("--no-tour");
            if (!profile.WallpaperTour) args.Add("--no-tour");
        }
        if (fine && scene.Data.Base == "rt64") args.AddRange(["--spp", "4"]);
        if (movie && export!.Loop) args.AddRange(["--loop", "--duration", export.Duration.ToString(CultureInfo.InvariantCulture)]);
        if (export?.Extension == ".txt") args.AddRange(["--color", "mono"]);
        return render with { Mode = Mode.Preview, Arguments = [.. args] };
    }

    public static RenderPlan Create(Scene scene, Preferences p, Mode mode,
        bool fullscreen = false, ExportPlan? export = null, string? overrideCamera = null)
    {
        p.Validate();
        var d = scene.Data;
        var s = scene.Profile;
        s.Validate(d);
        var camera = overrideCamera ?? export?.Camera ?? (mode == Mode.Wallpaper ? s.WallpaperCamera : s.Camera);
        Check.That(d.Cameras.Any(c => c.Id == camera), "Choose an available camera.");
        var args = new List<string>();
        void Arg(string name, object value)
        {
            args.Add("--" + name);
            args.Add(value is double number ? number.ToString("0.#######", CultureInfo.InvariantCulture) :
                Convert.ToString(value, CultureInfo.InvariantCulture)!);
        }
        void Flag(string option) => args.Add("--" + option);
        string quality = s.Quality == "inherit" ? p.Quality : s.Quality;
        string density = s.Density == "inherit" ? p.Density : s.Density;
        var fps = s.Fps == 0 ? p.Fps : s.Fps;
        bool tour = s.Tour;
        int spp = 0;
        switch (mode)
        {
            case Mode.Viewer:
                args.Add("desktop");
                Arg("width", p.WindowWidth); Arg("height", p.WindowHeight);
                if (fullscreen) Flag("fullscreen");
                if (p.ShowHelp) Flag("hud");
                if (quality == "original")
                {
                    quality = scene.BuiltIn && (d.Base == "rt64" || d.Hydrology != null) ? "fine" : "quality";
                    if (quality == "fine")
                    {
                        if (d.Base == "rt64") spp = 4;
                        Arg("target-ms", Math.Min(27, 850.0 / fps));
                    }
                }
                break;
            case Mode.Wallpaper:
                args.Add("wallpaper");
                fps = s.WallpaperFps;
                tour = s.WallpaperTour;
                quality = s.WallpaperQuality; density = s.WallpaperDensity;
                Arg("activity", p.Activity); Arg("idle-minutes", p.IdleMinutes);
                Arg("wallpaper-scale", s.WallpaperScale);
                if (p.Display.Length > 0) Arg("display-device", p.Display);
                Arg("target-ms", Math.Min(16, 750.0 / fps));
                break;
            case Mode.Terminal:
                args.Add("terminal");
                Arg("color", p.TerminalInk);
                if (p.ShowHelp) Flag("hud");
                quality = p.TerminalQuality;
                if (quality == "original")
                {
                    quality = scene.BuiltIn && d.Base == "rt64" ? "wallpaper" : d.Hydrology != null ? "quality" : "compact";
                    if (quality == "wallpaper")
                    {
                        if (s.Contrast == d.Contrast) Arg("contrast", 1.9);
                        if (s.Exposure == d.Exposure) Arg("exposure", 2.25);
                    }
                }
                // Physical cells in a terminal follow the user's console font.
                density = "original";
                break;
            case Mode.Export:
                ArgumentNullException.ThrowIfNull(export);
                export.Validate();
                args.Add(export.Video ? "export" : "render");
                density = export.Density;
                quality = export.Quality;
                fps = export.Fps;
                Arg("output", export.Path);
                Arg("width", export.Width); Arg("height", export.Height);
                if (export.Overwrite) Flag("overwrite");
                if (export.Video)
                {
                    Arg("duration", export.Duration);
                    Arg("codec", export.Codec);
                    Arg("crf", 13);
                    Flag(export.Loop ? "loop" : "no-loop");
                }
                else
                {
                    Arg("time", export.Instant);
                    if (export.Archive && export.Extension == ".png") Flag("metadata");
                    if (export.Extension == ".ans") Arg("color", "truecolor");
                }
                break;
            default: throw new ArgumentException("Use a separate validation job.");
        }
        Arg("scene", scene.Project); Arg("preset", camera);
        Arg("fps", fps); Arg("quality", quality);
        if (spp != 0) Arg("spp", spp);
        Arg("backend", p.Backend);
        if (p.Threads > 0) Arg("threads", p.Threads);
        if (p.Adapter >= 0 && p.Backend != "cpu") Arg("adapter", p.Adapter);
        if (mode != Mode.Export) Arg("capture-dir", p.Folder);
        if (!tour) Flag("no-tour");
        if (p.Font != "original") Arg("font", p.Font);
        if (density != "original")
        {
            var (w, h) = density switch
            {
                "large" => (12, 20), "regular" => (9, 15), "fine" => (7, 12),
                "dense" => (5, 9), _ => throw new InvalidDataException("Unknown glyph pitch.")
            };
            Arg("glyph-width", w); Arg("glyph-height", h);
        }
        // Leave unchanged values in the original project, including the exact
        // floating point defaults, so an untouched profile remains reproducible.
        if (s.Exposure != d.Exposure) Arg("exposure", s.Exposure);
        if (s.Contrast != d.Contrast) Arg("contrast", s.Contrast);
        if (s.Sun != d.Sun) Arg("sun-scale", s.Sun);
        if (s.Sky != d.Sky) Arg("sky-scale", s.Sky);
        if (s.Motion != d.Motion) Arg("motion", s.Motion);
        if (s.Stars != d.Stars) Arg("stars", s.Stars);
        if (s.Detail != d.Detail) Arg("detail", s.Detail);
        if (s.Forest != d.Forest) Arg("forest", s.Forest);
        if (s.Palette != "original") Arg("palette", s.Palette);
        if (s.Hydrology is { } water && d.Hydrology is { } defaults)
        {
            if (water.Sparkle != defaults.Sparkle) Arg("sparkle", water.Sparkle);
            if (water.Transparency != defaults.Transparency) Arg("transparency", water.Transparency);
            if (water.Flow != defaults.Flow) Arg("flow", water.Flow);
            if (water.Ripples != defaults.Ripples) Arg("ripples", water.Ripples);
            if (water.Falls != defaults.Falls) Arg("falls", water.Falls);
            if (water.Caustics != defaults.Caustics) Arg("caustics", water.Caustics);
            if (water.Mist != defaults.Mist) Arg("mist", water.Mist);
            if (water.Visibility != defaults.Visibility) Arg("water-visibility", water.Visibility);
            if (water.Particles != defaults.Particles) Arg("particles", water.Particles);
            if (water.Biology != defaults.Biology) Arg("biology", water.Biology);
            if (water.Steps != defaults.Steps) Arg("mist-steps", water.Steps);
            if (water.Interfaces != defaults.Interfaces) Arg("interfaces", water.Interfaces);
            if (water.Reflect != defaults.Reflect) Flag(water.Reflect ? "reflections" : "no-reflections");
        }
        if (s.Weather is { } wtr && d.Weather is { } original)
        {
            if (wtr.Fog != original.Fog) Arg("fog", wtr.Fog);
            if (wtr.Wind != original.Wind) Arg("wind", wtr.Wind);
            if (wtr.Snow != original.Snow) Arg("snow", wtr.Snow);
            if (wtr.Visibility != original.Visibility) Arg("visibility", wtr.Visibility);
            if (wtr.Daylight != original.Daylight) Arg("daylight", wtr.Daylight);
            if (wtr.CloudBase != original.CloudBase) Arg("cloud-base", wtr.CloudBase);
            if (wtr.Interval != original.Interval) Arg("interval", wtr.Interval);
            if (wtr.Steps != original.Steps) Arg("air-steps", wtr.Steps);
            if (wtr.Tracking != original.Tracking) Flag(wtr.Tracking ? "tracking" : "no-tracking");
            if (wtr.Traffic != original.Traffic) Flag(wtr.Traffic ? "traffic" : "no-traffic");
            if (wtr.Beacons != original.Beacons) Flag(wtr.Beacons ? "beacons" : "no-beacons");
            if (wtr.Vegetation != original.Vegetation) Flag(wtr.Vegetation ? "vegetation" : "no-vegetation");
        }
        return new(mode, scene.Id, scene.Title, [.. args], camera, export?.Path ?? "", fullscreen);
    }
}

internal sealed record ExportPlan
{
    public string Camera { get; set; } = "";
    public string Extension { get; set; } = ".png";
    public string Codec { get; set; } = "h264";
    public bool Video => Extension is ".mp4" or ".webm";
    public int Fps { get; set; } = 24;
    public int Duration { get; set; } = 30;
    public double Instant { get; set; }
    public bool Loop { get; set; } = true;
    public bool Archive { get; set; }
    public string Quality { get; set; } = "fine";
    public string Density { get; set; } = "original";
    public int Width { get; set; } = 2560;
    public int Height { get; set; } = 1440;
    public string Path { get; set; } = "";
    public bool Overwrite { get; set; }

    public IEnumerable<string> Destinations()
    {
        yield return Path;
        if (Archive && Extension == ".png")
        {
            yield return System.IO.Path.ChangeExtension(Path, ".grid.json");
            yield return System.IO.Path.ChangeExtension(Path, ".txt");
        }
    }
    public void Validate()
    {
        Check.That(System.IO.Path.IsPathFullyQualified(Path) && Path.EndsWith(Extension, StringComparison.Ordinal),
            "Choose a filename that matches the output format.");
        Check.One(Extension, ".png", ".txt", ".ans", ".json", ".mp4", ".webm");
        Check.One(Quality, "performance", "quality", "wallpaper", "fine", "ultra");
        Check.One(Density, "original", "large", "regular", "fine", "dense");
        Check.Range(Width, 64, 8192); Check.Range(Height, 64, 8192);
        Check.Range(Instant, 0, 100000000);
        Check.Range(Fps, 1, 144); Check.Range(Duration, 1, 3600);
        if (Video)
        {
            Check.One(Codec, "h264", "h264-444", "rgb", "lossless", "vp9");
            Check.That((Codec == "vp9") == (Extension == ".webm"), "Use WebM for VP9 or MP4 for H.264.");
            Check.That(Codec != "h264" || ((Width | Height) & 1) == 0, "H.264 needs an even width and height.");
        }
        foreach (var destination in Destinations())
        {
            Check.That(!Directory.Exists(destination), "Select a file instead of a folder.");
            if (!Overwrite) Check.That(!File.Exists(destination), "The destination already exists. Choose another filename.");
        }
    }
}
