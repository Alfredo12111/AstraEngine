using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Astra.Data;
using Astra.Runtime;
using Forms = System.Windows.Forms;
using Microsoft.Win32;

namespace Astra;

public partial class MainWindow
{
    private void SetPanel(Scene scene)
    {
        panelApply = null;
        switch (page)
        {
            case Page.Customize: CustomizePanel(scene); break;
            case Page.Wallpaper: WallpaperPanel(scene); break;
            case Page.Export: ExportPanel(scene); break;
        }
    }
    private void CustomizePanel(Scene item)
    {
        InspectorTitle.Text = "Scene settings";
        var p = item.Profile;
        var data = item.Data;
        void Save() => Remember(item);
        Hint(Options, $"Changes are saved for {item.Title} and take effect on the next launch.");
        Pick(Options, "Render quality", [new("Use preferences", "inherit"), new("Scene default", "original"), .. Qualities],
            p.Quality, value => { p.Quality = value; Save(); });
        Pick(Options, "Character density", [new("Use preferences", "inherit"), .. Densities],
            p.Density, value => { p.Density = value; Save(); });
        Slide(Options, "Frame limit", p.Fps, 0, 144, 1, n => { p.Fps = (int)n; Save(); }, " fps", "Default");
        Toggle(Options, "Follow camera path", p.Tour, on => { p.Tour = on; Save(); });

        Group(Options, "Motion");
        Slide(Options, "Animation speed", p.Motion, 0, Math.Max(3, p.Motion), .05, n => { p.Motion = n; Save(); }, "×", "Still");
        if (p.Weather is { } air)
        {
            Toggle(Options, "Telescope tracking", air.Tracking, on => { air.Tracking = on; Save(); });
            Toggle(Options, "Obstruction lights", air.Beacons, on => { air.Beacons = on; Save(); });
            Toggle(Options, "Wind in the trees", air.Vegetation, on => { air.Vegetation = on; Save(); });
            Toggle(Options, "Aircraft flyovers", air.Traffic, on => { air.Traffic = on; Save(); });
            Slide(Options, "Flyover interval", air.Interval, 60, 3600, 30, n => { air.Interval = n; Save(); }, " s");
            Group(Options, "Weather");
            Slide(Options, "Snowfall", air.Snow, 0, 4, .01, n => { air.Snow = n; Save(); });
            Slide(Options, "Wind", air.Wind, 0, 4, .01, n => { air.Wind = n; Save(); });
            Slide(Options, "Fog density", air.Fog, 0, 4, .01, n => { air.Fog = n; Save(); });
            Slide(Options, "Visibility", air.Visibility, 60, 5000, 1, n => { air.Visibility = n; Save(); }, " m");
            Slide(Options, "Cloud base", air.CloudBase, 60, 1500, 1, n => { air.CloudBase = n; Save(); }, " m");
            Slide(Options, "Daylight", air.Daylight, .05, 1.5, .01, n => { air.Daylight = n; Save(); });
            Slide(Options, "Atmosphere samples", air.Steps, 3, 48, 1, n => { air.Steps = (int)n; Save(); });
            if (data.Base == "rt64")
                Slide(Options, "Forest density", p.Forest, .05, 2, .05, n => { p.Forest = n; Save(); }, "×");
        }
        if (p.Hydrology is { } water)
        {
            Group(Options, "Crystal optics");
            Pick(Options, "Palette", [new("Scene colors", "original"), new("Monochrome", "silver"),
                    new("Steel", "steel"), new("Amber", "amber")],
                p.Palette, n => { p.Palette = n; Save(); });
            Slide(Options, "Sparkle", water.Sparkle, 0, 3, .01, n => { water.Sparkle = n; Save(); });
            Slide(Options, "Transparency", water.Transparency, 0, 3, .01, n => { water.Transparency = n; Save(); });
            Slide(Options, "Refraction steps", water.Interfaces, 1, 12, 1, n => { water.Interfaces = (int)n; Save(); });
            Toggle(Options, "Trace reflections", water.Reflect, on => { water.Reflect = on; Save(); });
            Hint(Options, "Quality and higher trace a second ray for reflected detail.");
            Group(Options, "Water");
            Slide(Options, "Flow speed", water.Flow, 0, 3, .01, n => { water.Flow = n; Save(); }, "×", "Still");
            Slide(Options, "Lake ripples", water.Ripples, 0, 3, .01, n => { water.Ripples = n; Save(); });
            Slide(Options, "Waterfalls", water.Falls, 0, 3, .01, n => { water.Falls = n; Save(); });
            Slide(Options, "Caustic light", water.Caustics, 0, 3, .01, n => { water.Caustics = n; Save(); });
            Group(Options, "Atmosphere and life");
            Slide(Options, "Mist density", water.Mist, 0, 3, .01, n => { water.Mist = n; Save(); });
            Slide(Options, "Visibility", water.Visibility, 20, 20000, 10, n => { water.Visibility = n; Save(); }, " m");
            Slide(Options, "Mist samples", water.Steps, 3, 48, 1, n => { water.Steps = (int)n; Save(); });
            Slide(Options, "Suspended particles", water.Particles, 0, 3, .01, n => { water.Particles = n; Save(); });
            Slide(Options, "Bioluminescence", water.Biology, 0, 3, .01, n => { water.Biology = n; Save(); });
        }
        if (data.Base is "orbital-megastructure" or "rt64" or "crystal-cavern")
        {
            Group(Options, "Structure");
            Picker<int>(Options, "Geometry detail", [new("Low", 0), new("Medium", 1), new("Full", 2)],
                p.Detail, n => { p.Detail = n; Save(); });
        }
        Group(Options, "Light and type");
        if (p.Weather == null && p.Hydrology == null) Slide(Options, "Starfield", p.Stars, 0, 3, .01, n => { p.Stars = n; Save(); });
        Slide(Options, "Sun intensity", p.Sun, 0, Math.Max(p.Sun, 4), .01, n => { p.Sun = n; Save(); });
        Slide(Options, "Sky intensity", p.Sky, 0, Math.Max(p.Sky, 4), .01, n => { p.Sky = n; Save(); });
        Slide(Options, "Exposure", p.Exposure, .01, Math.Max(p.Exposure, 6), .01, n => { p.Exposure = n; Save(); });
        Slide(Options, "Contrast", p.Contrast, .25, 3, .01, n => { p.Contrast = n; Save(); });
        Hint(Options, "Choose Render preview to see a still with your changes. Press Tab in the viewer to edit a live scene.");
        Place(Options, ActionButton("Restore scene defaults", () => Confirm("Restore scene defaults?",
            $"Reset {item.Title} camera, wallpaper, motion and artwork settings?", "Restore defaults", () =>
            {
                item.Profile = SceneProfile.From(item.Listing, item.Data);
                Remember(item);
                Go(Page.Customize);
            }), "Quiet", "Reset"));
        panelApply = ActionButton(renderer.Current?.Plan.Id == item.Id ? "Restart with settings" : "Done", async () =>
        {
            Flush();
            if (renderer.Current is { } current && current.Plan.Id == item.Id && current.Plan.Interactive) await RestartScene();
            Go(Page.Library);
        }, "Primary");
        Place(Commands, panelApply);
    }

    private void WallpaperPanel(Scene scene)
    {
        InspectorTitle.Text = "Wallpaper";
        var p = scene.Profile;
        void Save() => Remember(scene);
        var displays = Forms.Screen.AllScreens.OrderByDescending(s => s.Primary).ToList();
        var choices = displays.Select((s, i) => new Option<string>(
            $"Display {i + 1}  ·  {s.Bounds.Width} × {s.Bounds.Height}" + (s.Primary ? "  ·  Main" : ""), s.DeviceName)).ToArray();
        if (!displays.Any(s => s.DeviceName == prefs.Display)) prefs.Display = "";
        Pick(Options, "Display", [new("Follow primary display", ""), .. choices], prefs.Display,
            value => { prefs.Display = value; Remember(); });
        Pick(Options, "Render quality", Qualities, p.WallpaperQuality, value => { p.WallpaperQuality = value; Save(); });
        Picker<int>(Options, "Render resolution", [new("Native  ·  100%", 100), new("Reduced  ·  75%", 75), new("Half size  ·  50%", 50)],
            p.WallpaperScale, value => { p.WallpaperScale = value; Save(); });
        Pick(Options, "Character density", Densities, p.WallpaperDensity, value => { p.WallpaperDensity = value; Save(); });
        Slide(Options, "Frame limit", p.WallpaperFps, 1, 60, 1, n => { p.WallpaperFps = (int)n; Save(); }, " fps");
        Toggle(Options, "Follow camera path", p.WallpaperTour, value => { p.WallpaperTour = value; Save(); });
        Group(Options, "Background behavior");
        Pick(Options, "Power policy", Policies, prefs.Activity, value => { prefs.Activity = value; Remember(); });
        Toggle(Options, "Restore when Astra opens", prefs.RestoreWallpaper, value => { prefs.RestoreWallpaper = value; Remember(); });
        Hint(Options, "Minimize Astra to keep the scene behind your icons. Stop the wallpaper or quit to reveal your original background.");
        Place(Options, ActionButton("Export a still or video", () => Go(Page.Export), "Quiet", "Export"));
        panelApply = ActionButton("Set wallpaper", async () => await Launch(Mode.Wallpaper, force: true), "Primary");
        Place(Commands, panelApply);
    }

    private void ExportPanel(Scene scene)
    {
        InspectorTitle.Text = "Export";
        sceneTime = null;
        var export = ExportFor(scene);
        void Rebuild() { Options.Children.Clear(); Commands.Children.Clear(); ExportPanel(scene); ShowSession(); }
        Pick(Options, "Format", [new("PNG image", ".png"), new("MP4 video", ".mp4"), new("WebM video", ".webm"),
            new("Plain ASCII text", ".txt"), new("ANSI true color", ".ans"), new("Replayable grid  ·  JSON", ".json")],
            export.Extension, value =>
            {
                bool wasVideo = export.Video;
                export.Extension = value;
                export.Codec = value == ".webm" ? "vp9" : "h264";
                if (wasVideo != export.Video)
                {
                    export.Quality = export.Video ? "wallpaper" : "fine";
                    if (export.Video && export.Camera == scene.Listing.Entry)
                    {
                        export.Camera = scene.Listing.Wallpaper;
                        Camera.SelectedValue = export.Camera;
                    }
                }
                Rebuild();
            });
        bool custom = !Sizes.Any(size => size.Value == (export.Width, export.Height));
        var dimensions = Columns(0, 26, 0);
        var width = At(dimensions, 0, Number("Width", export.Width, value => export.Width = value));
        var cross = At(dimensions, 1, Label("×")); cross.HorizontalAlignment = HorizontalAlignment.Center;
        var height = At(dimensions, 2, Number("Height", export.Height, value => export.Height = value));
        dimensions.Visibility = VisibleIf(custom);
        Picker<(int Width, int Height)>(Options, "Resolution", [.. Sizes, new("Custom size", (0, 0))],
            custom ? (0, 0) : (export.Width, export.Height), value =>
            {
                dimensions.Visibility = VisibleIf(value.Width == 0);
                if (value.Width == 0) return;
                export.Width = value.Width; export.Height = value.Height;
                width.Text = value.Width.ToString(); height.Text = value.Height.ToString();
            });
        Place(Options, dimensions, 0, 12);
        Pick(Options, "Render quality", [.. Qualities, new("Ultra · path traced", "ultra")],
            export.Quality, value => export.Quality = value);
        Pick(Options, "Character density", Densities, export.Density, value => export.Density = value);
        if (export.Video)
        {
            Group(Options, "Animation");
            if (export.Extension == ".mp4")
                Pick(Options, "Encoding", [new("H.264  ·  Standard", "h264"), new("H.264  ·  4:4:4", "h264-444"),
                    new("RGB master", "rgb"), new("Lossless RGB", "lossless")], export.Codec, value => export.Codec = value);
            var timing = Columns(0, 12, 0);
            var time = At(timing, 0, new StackPanel());
            var rate = At(timing, 2, new StackPanel());
            FieldLabel(time, "Seconds");
            FieldLabel(rate, "Frames / sec");
            time.Children.Add(Number("Duration", export.Duration, value => export.Duration = value, 1, 3600));
            rate.Children.Add(Number("Frame rate", export.Fps, value => export.Fps = value, 1, 144));
            Place(Options, timing, 0, 14);
            Toggle(Options, "Seamless loop", export.Loop, value => export.Loop = value);
            Hint(Options, "MP4 uses FFmpeg or the Windows H.264 encoder. Other codecs need FFmpeg. Loop export verifies the closing frame.");
        }
        else
        {
            sceneTime = Slide(Options, "Scene time", export.Instant, 0, Math.Max(Math.Max(scene.Listing.Seconds, 120), export.Instant), .1, value => export.Instant = value, " s");
            if (export.Extension == ".png")
                Toggle(Options, "Include text and replay grid", export.Archive, value => export.Archive = value);
            if (export.Extension is ".txt" or ".ans")
                Hint(Options, "The resolution sets the character grid. Open the file in a monospaced font with wrapping off.");
        }
        Hint(Options, "Uses the selected camera and saved scene settings. Export replaces the current live session.");
        panelApply = ActionButton("Export " + export.Extension[1..].ToUpperInvariant() + "…", async () =>
        {
            Keyboard.ClearFocus();
            await SaveExport(scene, export);
        }, "Primary", "Export");
        Place(Commands, panelApply);
    }
    private async Task SaveExport(Scene scene, ExportPlan draft)
    {
        if (Busy) return;
        try
        {
            string extension = draft.Extension;
            var picker = new SaveFileDialog
            {
                AddExtension = true, DefaultExt = extension, OverwritePrompt = false,
                Filter = $"{extension[1..].ToUpperInvariant()} files|*{extension}", InitialDirectory = prefs.Folder,
                FileName = $"{scene.Id}-{draft.Camera}{extension}", Title = $"Export {scene.Title}"
            };
            if (picker.ShowDialog(this) != true) return;
            var request = draft with { Path = Path.ChangeExtension(picker.FileName, extension) };
            var existing = request.Destinations().Where(File.Exists).Select(Path.GetFileName).ToList();
            if (existing.Count > 0)
            {
                Confirm("Replace existing files?", string.Join("\n", existing), "Replace", async () =>
                {
                    request.Overwrite = true;
                    await Launch(Mode.Export, scene: scene, export: request);
                });
                return;
            }
            await Launch(Mode.Export, scene: scene, export: request);
        }
        catch (Exception ex) { Problem(ex); }
    }
}
