using System.Windows;
using System.Windows.Threading;
using Astra.Data;
using Astra.Runtime;

namespace Astra;

public partial class MainWindow
{
    internal bool ExplicitStart { get; init; }
    internal async Task<string> Command(string[] args)
    {
        if (closing || closed) throw new InvalidOperationException("Astra is closing.");
        var timer = Stopwatch.StartNew();
        while (!Ready && !closing && timer.ElapsedMilliseconds < 10000) await Task.Delay(20);
        Check.That(Ready && !closing, "The library is still loading.");
        if (args.Length == 0 || args is ["--show"]) { RestoreLibrary(); return ""; }
        if (args is ["--quit"])
        {
            _ = Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)Close);
            return "";
        }
        if (args is ["--status"])
        {
            var current = renderer.Current;
            return JsonSerializer.Serialize(new
            {
                app = Environment.ProcessId, scene = selected?.Id, active = current?.Plan.Id,
                mode = current?.Plan.Mode.ToString(), phase = current?.Phase.ToString() ?? "Ready",
                status = current?.Status ?? "Ready",
                camera = current?.Camera, renderer = current?.Pid, fullscreen = current?.Fullscreen,
                minimized = WindowState == WindowState.Minimized
            });
        }
        if (args is ["--stop"]) { await StopCurrent(); return ""; }
        if (args is ["--pause" or "--resume" or "--restart"])
        {
            while (renderer.Current?.Phase == Phase.Loading && timer.ElapsedMilliseconds < 12000)
                await Task.Delay(40);
            Check.That(renderer.Current?.Active == true && !Busy, "No active scene.");
            if (args[0] == "--restart") await RestartScene();
            else await renderer.Send(args[0][2..]);
            return "";
        }
        string? id = null, camera = null;
        Mode? mode = null;
        bool fullscreen = false, minimized = false;
        for (int i = 0; i < args.Length; ++i)
        {
            switch (args[i])
            {
                case "--scene" when id == null && i + 1 < args.Length: id = args[++i]; break;
                case "--camera" when camera == null && i + 1 < args.Length: camera = args[++i]; break;
                case "--viewer" when mode == null: mode = Mode.Viewer; break;
                case "--fullscreen" when mode == null: mode = Mode.Viewer; fullscreen = true; break;
                case "--terminal" when mode == null: mode = Mode.Terminal; break;
                case "--wallpaper" when mode == null: mode = Mode.Wallpaper; break;
                case "--minimized": minimized = true; break;
                default: throw new InvalidDataException("Use --scene ID [--camera ID] [--viewer | --fullscreen | --terminal | --wallpaper].");
            }
        }
        if (minimized) WindowState = WindowState.Minimized;
        if (id == null && camera == null && mode == null) return "";
        Check.That(!Busy && Shade.Visibility != Visibility.Visible, "Finish the current action before opening another scene.");
        var scene = (id == null ? selected : scenes.FirstOrDefault(s => s.Id == id)) ??
            throw new InvalidDataException("Scene unavailable. Use --list to check installed scenes.");
        if (camera != null) Check.That(scene.Data.Cameras.Any(c => c.Id == camera), "Camera unavailable.");
        if (Lightbox.IsVisible) Inspect(false);
        SearchOpen(false);
        page = mode == Mode.Wallpaper ? Page.Wallpaper : Page.Library;
        Select(scene);
        if (camera != null) Camera.SelectedValue = camera;
        if (!minimized && !IsVisible) RestoreLibrary();
        await Launch(mode ?? Mode.Viewer, fullscreen, scene, camera: camera);
        return "";
    }
}
