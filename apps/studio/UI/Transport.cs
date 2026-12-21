using Astra.Data;
using Astra.Runtime;
using System.ComponentModel;
using System.Windows;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Threading;
using Forms = System.Windows.Forms;

namespace Astra;

public partial class MainWindow
{
    private Forms.NotifyIcon? tray;
    private System.Drawing.Icon? trayIcon;
    private bool transitioning, consent, closeQueued;
    private string? applied;
    private bool Busy => proofing || importing != null || transitioning || renderer.Busy ||
        renderer.Current?.Plan.Mode is Mode.Export or Mode.Install;
    private void WireTransport()
    {
        renderer.Changed += ShowSession;
        renderer.Ended += SessionEnded;
        renderer.Capture += text =>
        {
            if (text.StartsWith("Saved ", StringComparison.Ordinal)) Saved(text[6..]);
            else Notify(text, true);
        };
        Restart.Click += async (_, _) => await RestartScene();
        Stop.Click += async (_, _) => await StopCurrent();
        Pause.Click += async (_, _) => await PauseCurrent();
        TakePicture.Click += async (_, _) => await renderer.Send("capture");
        ToggleFull.Click += async (_, _) => await renderer.Send(renderer.Current?.Fullscreen == true ? "windowed" : "fullscreen");
        BringForward.Click += async (_, _) => await renderer.Send("focus");
        LiveThumb.Cursor = Cursors.Hand;
        LiveThumb.ToolTip = "Show active scene";
        LiveThumb.MouseLeftButtonUp += (_, _) =>
        {
            var active = scenes.FirstOrDefault(x => x.Id == renderer.Current?.Plan.Id);
            if (active != null) { SearchOpen(false); Select(active); }
        };
    }
    private async Task PauseCurrent()
    {
        if (renderer.Current is { Active: true } session) await renderer.Send(session.Paused ? "resume" : "pause");
    }
    internal async Task StopCurrent()
    {
        if (renderer.Current?.Plan.Mode == Mode.Wallpaper)
        {
            prefs.LastWallpaper = "";
            Remember();
        }
        importing?.Cancel();
        await renderer.Stop();
    }
    private async Task ApplyOrStop()
    {
        if (selected is not { } scene) return;
        if (renderer.Current?.Plan is { Mode: Mode.Wallpaper } plan && plan.Id == scene.Id) await StopCurrent();
        else await Launch(Mode.Wallpaper);
    }
    private async Task RestartScene()
    {
        if (Busy || renderer.Current is not { } live || !live.Plan.Interactive) return;
        var active = scenes.FirstOrDefault(s => s.Id == live.Plan.Id);
        if (active != null) await Launch(live.Plan.Mode, live.Fullscreen, active, force: true);
    }
    private async Task OpenDefault()
    {
        if (renderer.Current is { Active: true, Plan.Mode: Mode.Viewer } session && session.Plan.Id == selected?.Id)
        {
            await renderer.Send("focus");
            return;
        }
        await Launch(prefs.LaunchMode == "terminal" ? Mode.Terminal : Mode.Viewer, prefs.LaunchMode == "fullscreen");
    }
    internal async Task Launch(Mode mode, bool fullscreen = false, Scene? scene = null,
        ExportPlan? export = null, string? camera = null, bool force = false)
    {
        scene ??= selected;
        if (closing || scene == null || Busy) return;
        if (!force && renderer.Current is { Active: true } active &&
            active.Plan.Id == scene.Id && active.Plan.Mode == mode)
        {
            if (mode == Mode.Viewer) await renderer.Send(fullscreen ? "fullscreen" : "windowed");
            else if (mode == Mode.Terminal) Notify("This terminal is already open.");
            return;
        }
        transitioning = true;
        PauseMotion();
        Flush();
        ShowSession();
        try
        {
            ClearToast();
            if (scene.InstalledAt != null) await Task.Run(() => Packages.VerifyInstalled(scene.InstalledAt));
            if (mode == Mode.Export && export != null) ProtectFiles(export);
            var plan = RenderPlan.Create(scene, prefs, mode, fullscreen, export, camera);
            await renderer.Start(plan);
        }
        catch (Exception ex) { if (!closing) Problem(ex); }
        finally { transitioning = false; ShowSession(); }
    }
    private void ProtectFiles(ExportPlan plan)
    {
        foreach (var file in plan.Destinations())
        {
            string full = Path.GetFullPath(file);
            foreach (string directory in new[] { store.Paths.Packages, store.Paths.Profiles,
                Path.Combine(store.Paths.Root, "scenes"), Path.Combine(store.Paths.Root, "assets"), Path.Combine(store.Paths.Root, "presets") })
                Check.That(!full.StartsWith(Path.TrimEndingDirectorySeparator(directory) + "\\", StringComparison.OrdinalIgnoreCase),
                    "Choose a personal folder outside the application files.");
            Check.That(!full.Equals(store.Paths.Preferences, StringComparison.OrdinalIgnoreCase), "Choose a different filename.");
        }
    }
    private void Saved(string path)
    {
        Notify("Saved " + Path.GetFileName(path), false, "Open folder", () => Reveal(Path.GetDirectoryName(path)!));
    }
    private void Reveal(string directory)
    {
        try
        {
            if (!Directory.Exists(directory)) throw new DirectoryNotFoundException("Folder unavailable.");
            Process.Start(new ProcessStartInfo { FileName = Path.GetFullPath(directory), UseShellExecute = true });
        }
        catch (Exception error) { Problem(error); }
    }
    private (int Pid, string Camera) reported;
    private void FollowCamera(Scene scene, Session live)
    {
        if (!live.Active || reported == (live.Pid, live.Camera) || scene.CameraIndex(live.Camera) < 0) return;
        bool first = reported.Pid != live.Pid;
        reported = (live.Pid, live.Camera);
        bool wallpaper = live.Plan.Mode == Mode.Wallpaper;
        var previous = wallpaper ? scene.Profile.WallpaperCamera : scene.Profile.Camera;
        // An edit during startup wins over the renderer's initial state packet.
        if (first && previous != live.Plan.Camera)
        {
            _ = renderer.Send("camera " + previous);
            return;
        }
        if (previous == live.Camera) return;
        if (wallpaper) scene.Profile.WallpaperCamera = live.Camera;
        else scene.Profile.Camera = live.Camera;
        Remember(scene);
        if (scene != selected || page == Page.Export || (page == Page.Wallpaper) != wallpaper) return;
        picking = true;
        Camera.SelectedValue = live.Camera;
        picking = false;
        UpdateStrip();
        _ = ShowCamera(scene, live.Camera);
    }
    private void ShowSession()
    {
        if (closed) return;
        var session = renderer.Current;
        bool show = session != null || importing != null;
        bool live = session?.Active == true && importing == null;
        bool viewer = session?.Plan.Mode == Mode.Viewer;
        bool wallpaper = session?.Plan.Mode == Mode.Wallpaper;
        bool here = session != null && session.Plan.Id == selected?.Id;
        bool sameWallpaper = wallpaper && here;
        foreach (var scene in scenes)
            scene.State = scene.Id == session?.Plan.Id ? session.Phase switch
            {
                Phase.Loading => "Loading", Phase.Paused => "Paused", Phase.Closing => "Closing",
                Phase.Exporting => "Exporting", Phase.Wallpaper => "Wallpaper", Phase.Running => "Playing", _ => ""
            } : "";
        Transport.Visibility = VisibleIf(show);
        QuickLaunch.IsEnabled = !Busy;
        Options.IsEnabled = !proofing;
        Proof.IsEnabled = !Busy && session == null;
        Proof.ToolTip = session != null && !proofing ? "Stop the active session to render a preview" :
            "Render a still with the current settings";
        OpenLabel.Text = here && viewer && live ? "Show viewer" : prefs.LaunchMode switch
        {
            "fullscreen" => "Open fullscreen", "terminal" => "Open terminal", _ => "Open viewer"
        };
        OpenGlyph.Kind = here && viewer && live ? "Open" : "Play";
        ApplyText.Text = sameWallpaper ? "Stop wallpaper" : "Set wallpaper";
        Apply.ToolTip = sameWallpaper ? "Remove from the desktop" : "Apply behind desktop icons";
        if (panelApply != null)
        {
            panelApply.IsEnabled = !Busy && selected != null;
            if (page == Page.Customize)
                panelApply.Content = here && session?.Plan.Interactive == true ? "Restart with settings" : "Done";
            if (page == Page.Wallpaper)
                panelApply.Content = sameWallpaper ? "Update wallpaper" : "Set wallpaper";
        }
        ImportScene.IsEnabled = !loading && !Busy;
        Refresh.IsEnabled = !loading && importing == null;
        if (show)
        {
            var current = scenes.FirstOrDefault(item => item.Id == session?.Plan.Id);
            if (session != null && current != null) FollowCamera(current, session);
            LiveThumb.Source = current?.Thumbnail;
            LiveThumb.Visibility = VisibleIf(current != null);
            string heading = importing != null ? "Installing scene" : session?.Plan.Name ?? "";
            if (heading.Length > 32) heading = heading[..31] + "…";
            NowPlaying.Text = heading + (session != null ? "   ·   " + session.Status : "");
            string cameraName = current?.Data.Cameras.FirstOrDefault(c => c.Id == session?.Camera)?.Name ?? "";
            SessionText.Text = importing != null ? "Checking models and generating previews" :
                session?.Plan.Mode == Mode.Export ? Path.GetFileName(session.Plan.Output) :
                session?.Plan.Label + (cameraName.Length > 0 ? "   /   " + cameraName : "");
            SessionText.ToolTip = session?.Device;
            Beacon.Fill = Tone(live && session?.Paused == false ? "Live" : "Muted");
            BringForward.Visibility = ToggleFull.Visibility = VisibleIf(viewer && live);
            Pause.Visibility = Restart.Visibility = TakePicture.Visibility = VisibleIf(live);
            TransportGlyph.Kind = session?.Paused == true ? "Play" : "Pause";
            Pause.ToolTip = session?.Paused == true ? "Resume" : "Pause";
            FullGlyph.Kind = session?.Fullscreen == true ? "ExitFull" : "Full";
            StopLabel.Text = wallpaper ? "Stop wallpaper" : session?.Plan.Mode is Mode.Export or Mode.Preview || importing != null ? "Cancel" : "Close scene";
            Stop.IsEnabled = session?.Phase != Phase.Closing;
            Progress.Visibility = VisibleIf(session?.Fraction >= 0);
            Progress.Value = Math.Max(0, session?.Fraction ?? 0);
            if (session is { Active:true, Plan.Mode:Mode.Wallpaper } && applied != session.Plan.Id)
            {
                prefs.LastWallpaper = applied = session.Plan.Id;
                Remember();
            }
        }
        if (!wallpaper) applied = null;
        if (session == null) reported = default;
        UpdateTray();
        LayoutPanels();
    }
    private void SessionEnded(Outcome outcome)
    {
        if (closing || outcome.Plan.Mode == Mode.Install) return;
        if (outcome.Error != null)
        {
            RestoreLibrary();
            string message = outcome.Error;
            if (message.Contains("FFmpeg", StringComparison.OrdinalIgnoreCase))
                message = "The selected video encoder is unavailable. " + message;
            if (outcome.Plan.Mode == Mode.Wallpaper)
                Notify(message, true, "Export instead", () => Go(Page.Export));
            else Notify(message, true, "Diagnostics", () => Reveal(store.Paths.Home));
        }
        else if (outcome.Success && outcome.Plan.Mode == Mode.Export) Saved(outcome.Plan.Output);
        else if (outcome.Cancelled && outcome.Plan.Mode == Mode.Export) Notify("Export cancelled.");
        else if (!outcome.Cancelled && outcome.Plan.Mode is Mode.Viewer or Mode.Terminal)
        {
            RestoreLibrary();
            if (outcome.Wallpaper != null) _ = ToWallpaper(outcome);
            else if (page == Page.Library && prefs.AutoPreview) ResumeIfAllowed();
        }
    }
    private async Task ToWallpaper(Outcome outcome)
    {
        var scene = scenes.FirstOrDefault(item => item.Id == outcome.Plan.Id);
        if (scene == null) return;
        if (scene.Data.Cameras.Any(c => c.Id == outcome.Wallpaper))
        {
            scene.Profile.WallpaperCamera = outcome.Wallpaper!;
            Remember(scene);
        }
        await Launch(Mode.Wallpaper, scene: scene);
    }

    private void WindowChanged()
    {
        if (WindowState == WindowState.Minimized)
        {
            PauseMotion();
            if (tray?.Visible == true && prefs.Tray && !testing) Hide();
        }
        MaxGlyph.Kind = WindowState == WindowState.Maximized ? "Restore" : "Maximize";
        Surface.Margin = WindowState == WindowState.Maximized ? new Thickness(7) : default;
        LayoutPanels();
    }
    internal void RestoreLibrary()
    {
        if (testing || closed || closing) return;
        if (!IsVisible) Show();
        if (WindowState == WindowState.Minimized) WindowState = WindowState.Normal;
        Activate();
    }
    private void UpdateTray()
    {
        if (testing || closing) return;
        if (renderer.Current?.Plan.Mode != Mode.Wallpaper || !prefs.Tray)
        {
            if (tray?.Visible == true)
            {
                tray.Visible = false;
                if (!IsVisible) RestoreLibrary();
            }
            return;
        }
        if (tray == null)
        {
            trayIcon = System.Drawing.Icon.ExtractAssociatedIcon(Environment.ProcessPath!) ?? System.Drawing.SystemIcons.Application;
            tray = new Forms.NotifyIcon { Icon = trayIcon };
            var menu = new Forms.ContextMenuStrip();
            menu.Items.Add("Open Astra", null, (_, _) => RestoreLibrary());
            menu.Items.Add("Pause or resume", null, async (_, _) => await PauseCurrent());
            menu.Items.Add("Stop wallpaper", null, async (_, _) => await StopCurrent());
            menu.Items.Add(new Forms.ToolStripSeparator());
            menu.Items.Add("Quit Astra", null, (_, _) => Close());
            tray.ContextMenuStrip = menu;
            tray.DoubleClick += (_, _) => RestoreLibrary();
        }
        tray.Text = "Astra  ·  " + renderer.Current.Status;
        tray.Visible = true;
    }
    private void DisposeTray()
    {
        if (tray == null) return;
        tray.Visible = false; tray.ContextMenuStrip?.Dispose(); tray.Dispose();
        trayIcon?.Dispose();
        tray = null;
    }
    internal async Task Finish()
    {
        if (closing) return;
        closing = true;
        PauseMotion(); ++revision;
        Work.IsEnabled = false;
        importing?.Cancel();
        Flush();
        await renderer.Stop(true);
        await Task.WhenAll(importDone, proofDone);
        DisposeTray();
    }
    private async void OnClosing(object? sender, CancelEventArgs e)
    {
        if (closed) return;
        e.Cancel = true;
        if (closing || closeQueued) return;
        if (!consent && !testing && (importing != null || renderer.Current?.Plan.Mode == Mode.Export))
        {
            RestoreLibrary();
            Confirm("Close Astra?", "This will cancel the current job. Completed files will be kept.", "Cancel job and quit",
                () => { consent = true; Close(); });
            return;
        }
        closeQueued = true;
        // Let this Closing notification unwind before issuing the final Close.
        await Dispatcher.Yield(DispatcherPriority.Normal);
        await Finish();
        if (closed) return;
        closed = true;
        Close();
        if (!testing) Application.Current?.Shutdown();
    }
}
