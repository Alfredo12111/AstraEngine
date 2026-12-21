using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Threading;
using Astra.Data;
using Astra.Runtime;

namespace Astra.Tests;

internal static partial class Program
{
    private static string root = "", scratch = "";
    private static Store store = null!;
    private static Catalog catalog = null!;
    private static Renderer renderer = null!;
    private static Scene orbit = null!, winter = null!, cavern = null!;
    private static Preferences preferences = null!;
    private static readonly Stopwatch clock = Stopwatch.StartNew();
    private static void Say(string message) => Console.WriteLine($"{clock.Elapsed.TotalSeconds:F2}s   {message}");
    private static void Require(bool value, string message)
    {
        if (!value) throw new Exception(message);
    }
    private static async Task Reject(Func<Task> operation)
    {
        try { await operation(); }
        catch (Exception ex) when (ex is InvalidDataException or IOException or JsonException or ArgumentException)
        { Say("Correctly rejected " + ex.Message.Split('\n')[0]); return; }
        throw new Exception("Invalid input was accepted");
    }
    private static async Task Wait(Func<bool> ready, string why, int seconds = 15)
    {
        var timer = Stopwatch.StartNew();
        while (!ready())
        {
            if (timer.Elapsed.TotalSeconds > seconds)
                throw new TimeoutException(why + " / " + (renderer.Current?.Status ?? "no active session"));
            await Task.Delay(35);
        }
    }
    [STAThread]
    public static int Main(string[] args)
    {
        int code = 1;
        var dispatcher = Dispatcher.CurrentDispatcher;
        SynchronizationContext.SetSynchronizationContext(new DispatcherSynchronizationContext(dispatcher));
        dispatcher.BeginInvoke(new Action(async () =>
        {
            try
            {
                root = Path.GetFullPath(args[0]);
                scratch = Path.GetFullPath(args[1]);
                Directory.CreateDirectory(scratch);
                store = new Store(new Folders(Path.Combine(scratch, "Astra fixture " + Guid.NewGuid().ToString("N")), root));
                Say(store.Paths.Home);
                catalog = new Catalog(store);
                renderer = new Renderer(store);
                renderer.Ended += r => Say($"{r.Plan.Label} {r.Plan.Name} ended {(r.Cancelled ? "by request" : r.Error ?? "ok")}");
                var collection = catalog.Discover();
                Require(collection.Count == 3, "Initial library. " + string.Join(" ", store.Notices));
                orbit = collection[0]; winter = collection[1]; cavern = collection[2];
                Require(orbit.Id == "orbital-megastructure" && winter.Id == "rt64" &&
                    cavern.Id == "crystal-cavern" && cavern.Data.Hydrology != null, "Unexpected library order");
                preferences = new Preferences { Folder = Path.Combine(store.Paths.Home, "Gallery α"), WindowWidth = 1024, WindowHeight = 576 };
                if (args.Contains("--data")) await CheckData();
                if (args.Contains("--live")) await CheckLive();
                if (args.Contains("--export")) await CheckExports();
                if (args.Contains("--terminal")) await CheckTerminal();
                if (args.Contains("--wallpaper")) await CheckWallpaper();
                await CheckStability(args);
                await Additional(args);
                Say("PASS");
                code = 0;
            }
            catch (Exception ex) { Console.Error.WriteLine(ex.ToString()); }
            finally
            {
                if (renderer != null) await renderer.Stop(true);
                dispatcher.BeginInvokeShutdown(DispatcherPriority.Background);
            }
        }));
        Dispatcher.Run();
        return code;
    }
    private static partial Task Additional(string[] args);

    private static async Task CheckData()
    {
        int count = 0;
        foreach (var scene in new[] { orbit, winter, cavern })
        {
            foreach (var camera in scene.Data.Cameras)
            {
                var poster = CellStream.Load(scene.Poster(camera.Id));
                Require(poster.Columns == 384 && poster.Rows == 120, "Thumbnail dimensions");
                count++;
            }
            var motion = CellStream.Load(scene.MotionFile);
            Require(motion.Frames == 120 && motion.Fps == 15, "Wrong animation duration");
            var first = new int[motion.Width * motion.Height];
            var other = new int[first.Length];
            CellStream.Load(scene.Poster(scene.Listing.Entry)).Copy(0, other);
            motion.Copy(0, first);
            Require(first.SequenceEqual(other), "Poster differs from frame zero");
            motion.Copy(motion.Frames - 1, other);
            Require(!first.SequenceEqual(other), "Motion sample is frozen");
        }
        Say($"{count} camera plates and three animated grids validated");
        store.Save(preferences);
        Require(store.LoadPreferences() == preferences, "Global settings changed");
        var old = orbit.Profile.Copy();
        orbit.Profile.Camera = "exterior";
        orbit.Profile.Stars = 2.35;
        orbit.Profile.WallpaperScale = 75;
        store.Save(orbit);
        winter.Profile.Weather!.Snow = 2.6;
        store.Save(winter);
        var original = cavern.Profile.Copy();
        var water = cavern.Profile.Hydrology!;
        water.Sparkle = .8; water.Transparency = .55; water.Flow = .75; water.Ripples = 1.6;
        water.Falls = 1.4; water.Caustics = 1.8; water.Mist = .39; water.Visibility = 850;
        water.Particles = 1.9; water.Biology = .3; water.Steps = 9; water.Interfaces = 6; water.Reflect = false;
        cavern.Profile.Palette = "silver";
        cavern.Profile.Camera = "spring";
        cavern.Profile.WallpaperCamera = "submerged";
        store.Save(cavern);
        Require(cavern.Data.Hydrology!.Reflect && original.Hydrology!.Reflect,
            "Scene edits leaked into the descriptor or its backup");
        foreach (var mode in new[] { Mode.Viewer, Mode.Terminal, Mode.Wallpaper, Mode.Export })
        {
            var request = mode == Mode.Export ? new ExportPlan { Camera = "passage", Width = 1920, Height = 1080,
                Path = Path.Combine(preferences.Folder, "lake.png") } : null;
            var args = RenderPlan.Create(cavern, preferences, mode, export: request).Arguments;
            foreach (var name in new[] { "sparkle", "transparency", "flow", "ripples", "falls", "caustics",
                "mist", "water-visibility", "particles", "biology", "mist-steps", "interfaces", "no-reflections", "palette" })
                Require(args.Contains("--" + name), "Control missing in " + mode + " / " + name);
            Require(!args.Contains("--snow") && !args.Contains("--stars"), "Incompatible environment controls");
        }
        var copy = catalog.Discover();
        Require(copy[0].Profile == orbit.Profile && copy[1].Profile == winter.Profile && copy[2].Profile == cavern.Profile, "Independent scene settings");
        File.WriteAllText(store.Paths.Profile(orbit.Id), "{corrupt");
        copy = catalog.Discover();
        Require(copy[0].Profile == old && copy[1].Profile == winter.Profile && copy[2].Profile == cavern.Profile, "Per-scene defaults");
        Require(store.Drain().Length == 1, "Report corruption once");
        File.WriteAllText(store.Paths.Preferences, "{\"fps\":900}");
        Require(store.LoadPreferences().Fps == 30 && store.Drain().Length == 1, "Recover global settings");
        cavern.Profile = original;
        store.Save(cavern);
        orbit.Profile = old;
        winter.Profile = SceneProfile.From(winter.Listing, winter.Data);
        store.Save(winter);
        Say("Profile separation, validation, backup and recovery passed");
        var packages = new Packages(store, catalog, renderer);
        var example = Path.Combine(root, "examples/Resonance.astra");
        if (!File.Exists(example)) example = Path.GetFullPath("examples/Resonance.astra");
        var good = await packages.Import(example, default);
        Require(!good.BuiltIn && good.Data.Cameras.Length == 2 && catalog.Discover().Count == 4, "Imported scene");
        Require(CellStream.Load(good.Poster("detail")).Frames == 1, "Generated model thumbnail");
        await Reject(() => packages.Import(example, default));
        await Reject(() => { packages.Remove(orbit); return Task.CompletedTask; });
        var model = Path.Combine(good.InstalledAt!, "assets/crystal.gltf");
        File.AppendAllText(model, " ");
        Require(catalog.Discover().Count == 3 && store.Drain().Length == 1, "Tamper detection");
        packages.Remove(good);
        Require(File.Exists(example) && !Directory.Exists(good.InstalledAt), "Source removal boundary");
        foreach (var name in new[] { "../escaped.obj", @"assets\..\payload.obj", "assets/cOn.stl", "assets/autorun.bat",
            "assets/body.obj:evil", "assets/mesh.obj.", "scene.json" })
        {
            string broken = Path.Combine(store.Paths.Home, "Invalid.astra");
            File.Copy(example, broken, true);
            using (var zip = ZipFile.Open(broken, ZipArchiveMode.Update))
            {
                using var text = new StreamWriter(zip.CreateEntry(name).Open());
                text.Write("rejected");
            }
            await Reject(() => packages.Import(broken, default));
        }
        Require(!File.Exists(Path.Combine(store.Paths.Home, "escaped.obj")), "Extracted beyond staging");
        string unpacked = Path.Combine(store.Paths.Home, "New package");
        ZipFile.ExtractToDirectory(example, unpacked);
        string manifest = Path.Combine(unpacked, "manifest.json");
        string json = File.ReadAllText(manifest);
        string project = Path.Combine(unpacked, "scene.json");
        string sceneJson = File.ReadAllText(project);
        string mesh = Path.Combine(unpacked, "assets", "crystal.gltf");
        void EditHeader(string key, int value)
        {
            var doc = System.Text.Json.Nodes.JsonNode.Parse(json)!.AsObject();
            doc[key] = value;
            File.WriteAllText(manifest, doc.ToJsonString());
        }
        foreach (var key in new[] { "engine", "version", "unknown" })
        {
            EditHeader(key, 999);
            await Reject(() => packages.Import(manifest, default));
        }
        File.WriteAllText(manifest, json);
        foreach (string invalid in new[] { "{}", "null", """{"format":"astra.scene","version":1,"assets":{}}""",
            """{"format":"astra.scene","version":1,"assets":[{"file":42}]}""" })
        {
            File.WriteAllText(project, invalid);
            await Reject(() => packages.Import(manifest, default));
        }
        File.WriteAllText(project, sceneJson);
        string source = File.ReadAllText(mesh);
        File.Delete(mesh);
        await Reject(() => packages.Import(manifest, default));
        File.WriteAllText(mesh, """{"buffers":[{"uri":"absent.bin"}]}""");
        await Reject(() => packages.Import(manifest, default));
        File.WriteAllText(mesh, source);
        using (var cancel = new CancellationTokenSource())
        {
            cancel.Cancel();
            try { await packages.Import(manifest, cancel.Token); throw new Exception("Cancelled package installed"); }
            catch (OperationCanceledException) { }
        }
        Require(!Directory.EnumerateDirectories(store.Paths.Home, "staging-*").Any() &&
            catalog.Discover().Count == 3 && renderer.Current == null, "A failed import left state behind");
        var fromFolder = await packages.Import(manifest, default);
        Require(fromFolder.Id == good.Id && catalog.Discover().Count == 4, "Folder install after rejection");
        packages.Remove(fromFolder);
        Require(File.Exists(mesh) && catalog.Discover().Count == 3, "Removed original project");
        Say("Archive and folder install, version checks, missing models, cancellation and import recovery passed");
    }
    private static RenderPlan Hidden(Scene scene)
    {
        var plan = RenderPlan.Create(scene, preferences, Mode.Viewer);
        return plan with { Arguments = [.. plan.Arguments, "--hidden", "--frames", "100000"] };
    }
    private static async Task<Session> Play(RenderPlan plan)
    {
        var session = await renderer.Start(plan);
        await Wait(() => session.Active || session.Completion.IsCompleted, "First presentation", 45);
        Require(session.Active, "No presentation. " + (session.Completion.IsCompleted ? (await session.Completion).Error : ""));
        Say($"{plan.Name} {plan.Label} ready in {session.FirstFrameMs:F0} ms / {session.Device}");
        return session;
    }
    private static bool Alive(int id)
    {
        try { using var process = Process.GetProcessById(id); return !process.HasExited; }
        catch (ArgumentException) { return false; }
    }
    private static async Task CheckLive()
    {
        int previous = 0;
        foreach (var scene in new[] { orbit, cavern, winter, orbit, winter, cavern })
        {
            var session = await Play(Hidden(scene));
            if (previous != 0) Require(!Alive(previous), "Two renderers alive");
            previous = session.Pid;
            await renderer.Send("pause"); await Wait(() => session.Paused, "Pause");
            await renderer.Send("fullscreen"); await Wait(() => session.Fullscreen, "Enter fullscreen");
            await renderer.Send("windowed"); await Wait(() => !session.Fullscreen, "Exit fullscreen");
            string camera = scene.Data.Cameras[2].Id;
            await renderer.Send("camera " + camera); await Wait(() => session.Camera == camera, "Camera change");
            string receipt = "";
            session.Capture += text => receipt = text;
            await renderer.Send("capture"); await Wait(() => receipt.Length > 0, "Async capture");
            Require(receipt.StartsWith("Saved ") && File.Exists(receipt[6..]), "Capture missing " + receipt);
            await renderer.Send("resume"); await Wait(() => session.Active && !session.Paused, "Resume");
        }
        await renderer.Stop();
        Require(!Alive(previous), "Orphaned viewer");
        var broken = Hidden(orbit);
        var failed = await renderer.Start(broken with { Arguments = [.. broken.Arguments, "--preset", "missing-view"] });
        Require((await failed.Completion).Error is { Length: > 0 }, "Renderer failure not reported");
        foreach (var item in new[] { winter, cavern })
        {
            var early = await renderer.Start(Hidden(item));
            await renderer.Stop();
            Require(!Alive(early.Pid), "Orphaned loading job");
        }
        await Play(Hidden(orbit));
        await renderer.Stop();
        Say("Switch, pause, fullscreen, capture, recovery and shutdown passed");
    }
    private static async Task CheckTerminal()
    {
        foreach (var scene in new[] { orbit, winter, cavern })
        {
            var session = await Play(RenderPlan.Create(scene, preferences, Mode.Terminal) with { HiddenConsole = true });
            await renderer.Send("pause");
            await Wait(() => session.Paused, "Terminal pause");
            await renderer.Send("resume");
            await Wait(() => !session.Paused, "Terminal resume");
            await renderer.Stop();
            Require(!Alive(session.Pid), "Orphaned console");
        }
    }
    private static async Task CheckWallpaper()
    {
        int prior = 0;
        foreach (var scene in new[] { orbit, winter, cavern })
        {
            var session = await Play(RenderPlan.Create(scene, preferences, Mode.Wallpaper));
            if (prior > 0) Require(!Alive(prior), "Previous wallpaper retained");
            prior = session.Pid;
            Require(session.Host is "Progman" or "WorkerW", "Missing wallpaper host");
            await renderer.Send("pause"); await Wait(() => session.Paused, "Wallpaper pause");
            await renderer.Send("resume"); await Wait(() => !session.Paused, "Wallpaper resume");
            await Task.Delay(600);
        }
        await renderer.Stop();
        Require(!Alive(prior), "Wallpaper process retained");
        Say("All three wallpapers verified and removed");
    }

    private static async Task CheckExports()
    {
        foreach (var scene in new[] { orbit, winter, cavern })
        {
            foreach (string ext in new[] { ".png", ".ans", ".txt", ".json", ".mp4" })
            {
                string path = Path.Combine(preferences.Folder, scene.Id + (ext == ".png" ? "-archive" : "") + ext);
                var job = new ExportPlan
                {
                    Camera = scene.Listing.Wallpaper, Width = ext == ".png" ? 1920 : 768, Height = ext == ".png" ? 1080 : 432,
                    Quality = "quality", Extension = ext, Path = path, Duration = 3, Fps = 12, Archive = true
                };
                var session = await renderer.Start(RenderPlan.Create(scene, preferences, Mode.Export, export: job));
                var result = await session.Completion;
                Require(result.Success && job.Destinations().All(File.Exists), "Export " + ext + " " + result.Error);
                if (ext == ".txt") Require(File.ReadAllBytes(path).All(b => b is 10 or 13 or >= 32 and <= 126), "Invalid plain text");
            }
        }
        var movie = new ExportPlan { Camera = "winter", Path = Path.Combine(preferences.Folder, "cancel.mp4"),
            Extension = ".mp4", Duration = 120 };
        var pending = await renderer.Start(RenderPlan.Create(winter, preferences, Mode.Export, export: movie));
        await Wait(() => pending.Fraction >= 0 || pending.Completion.IsCompleted, "Movie progress", 30);
        await renderer.Stop();
        Require((await pending.Completion).Cancelled && !File.Exists(movie.Path) &&
            !Directory.EnumerateFiles(preferences.Folder, "*.partial-*").Any(), "Video cancelled with leftovers");
        Say("Exports and cancellation passed");
    }
}
