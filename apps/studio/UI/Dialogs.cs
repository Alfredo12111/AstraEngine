using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Astra.Data;
using Astra.Runtime;
using Microsoft.Win32;

namespace Astra;

public partial class MainWindow
{
    private IInputElement? returnFocus;
    private void SheetOpen(string title, double width = 514)
    {
        PauseMotion();
        ClearToast();
        if (Shade.Visibility != Visibility.Visible) returnFocus = Keyboard.FocusedElement;
        ++sheetVersion;
        SheetTitle.Text = title;
        Sheet.Width = width;
        SheetContent.Children.Clear(); SheetActions.Children.Clear();
        SheetScroller.ScrollToTop();
        Shade.Visibility = Visibility.Visible;
        Work.IsEnabled = false;
        Dismiss.Focus();
    }
    private void CloseSheet()
    {
        ++sheetVersion;
        Shade.Visibility = Visibility.Collapsed;
        SheetContent.Children.Clear(); SheetActions.Children.Clear();
        Work.IsEnabled = true;
        if (returnFocus is UIElement { IsVisible: true, IsEnabled: true } control) control.Focus();
        returnFocus = null;
        if (prefs.AutoPreview && renderer.Current == null) ResumeIfAllowed();
    }
    private Button Choice(string title, Action action, string? style = null)
    {
        var button = ActionButton(title, action, style);
        button.Margin = new Thickness(9, 0, 0, 0);
        SheetActions.Children.Add(button);
        return button;
    }
    private void Confirm(string title, string message, string verb, Action accept)
    {
        SheetOpen(title, 460);
        Hint(SheetContent, message);
        Choice("Cancel", CloseSheet).Focus();
        Choice(verb, () => { CloseSheet(); actionAfterClose(); }, "Primary");
        void actionAfterClose() { try { accept(); } catch (Exception ex) { Problem(ex); } }
    }
    internal void ShowInfo()
    {
        if (selected is not { } item) return;
        SheetOpen(item.Title);
        var data = item.Data;
        var listing = item.Listing;
        Hint(SheetContent, listing.Description);
        Pair(SheetContent, "Environment", item.Subtitle);
        Pair(SheetContent, "Cameras", $"{data.Cameras.Length} views, {data.Cameras.Count(c => c.Moving)} moving");
        Pair(SheetContent, "Geometry", $"{data.Triangles:N0} unique triangles");
        Pair(SheetContent, "Instances", $"{data.Instances:N0}");
        Pair(SheetContent, "Source", item.BuiltIn ? "Included with Astra" : $"{listing.Author}  ·  v{listing.Revision}");
        if (listing.License.Length > 0) Pair(SheetContent, "License", listing.License);
        Group(SheetContent, "About the preview");
        Hint(SheetContent, "Every frame comes from printable ASCII characters on black. Use the camera selector to inspect another view. Scene changes are visible in the live viewer and exports.");
        if (!item.BuiltIn)
            Choice("Remove scene", () => Confirm("Remove " + item.Title + "?", "Astra will retire its installed copy. Your source package and exports will stay in place.",
                "Remove", async () => await RemovePackage(item)), "Quiet").Foreground = Tone("Danger");
        Choice("Done", CloseSheet, "Primary");
    }
    internal void ShowHelp()
    {
        SheetOpen("Keyboard shortcuts", 554);
        Group(SheetContent, "Library");
        Pair(SheetContent, "Enter   /   F11", "Open the viewer   /   Open fullscreen");
        Pair(SheetContent, "Space   /   Z", "Play preview   /   Inspect at full size");
        Pair(SheetContent, "C", "Browse camera previews");
        Pair(SheetContent, "Comma   /   Period", "Previous camera   /   Next camera");
        Pair(SheetContent, "Ctrl+T   /   Ctrl+E", "Open the terminal   /   Export");
        Pair(SheetContent, "Ctrl+F   /   F5", "Find a scene   /   Refresh the library");
        Pair(SheetContent, "Ctrl+I   /   Ctrl+,", "Import a scene   /   Preferences");
        Group(SheetContent, "Live viewer");
        Pair(SheetContent, "W A S D   /   Q E", "Travel   /   Move down or up");
        Pair(SheetContent, "Drag   /   Wheel", "Look around   /   Zoom");
        Pair(SheetContent, "1–9   /   L", "Pick a view   /   Rejoin the camera path");
        Pair(SheetContent, "Space   /   R", "Pause or resume   /   Reset");
        Pair(SheetContent, "C   /   J", "Change ink or lamps   /   Watch the flyover at RT-64");
        Pair(SheetContent, "P   /   Tab", "Cycle quality   /   Open the live inspector");
        Pair(SheetContent, "K   /   F8", "Capture a PNG   /   Use this camera for wallpaper");
        Pair(SheetContent, "F   /   H", "Fullscreen   /   Show or hide help");
        Pair(SheetContent, "B   /   Esc", "Return to the scene library");
        Choice("Done", CloseSheet, "Primary");
    }
    internal void ShowPreferences()
    {
        SheetOpen("Preferences", 548);
        var p = prefs with { };
        void Build()
        {
            SheetContent.Children.Clear();
            Group(SheetContent, "Viewer defaults");
            Pick(SheetContent, "Open scenes in", [new("Windowed viewer", "windowed"), new("Fullscreen viewer", "fullscreen"),
                new("Terminal", "terminal")], p.LaunchMode, v => p.LaunchMode = v);
            Picker<(int Width, int Height)>(SheetContent, "Window size", Sizes, (p.WindowWidth, p.WindowHeight),
                v => { p.WindowWidth = v.Width; p.WindowHeight = v.Height; });
            Pick(SheetContent, "Render quality", [new("Scene default", "original"), .. Qualities], p.Quality, v => p.Quality = v);
            Pick(SheetContent, "Character density", Densities, p.Density, v => p.Density = v);
            Pick(SheetContent, "JetBrains Mono weight", [new("Scene default", "original"), new("Regular", "Regular"),
                new("Medium", "Medium"), new("Bold", "Bold"), new("Extra Bold", "ExtraBold")], p.Font, v => p.Font = v);
            Slide(SheetContent, "Frame limit", p.Fps, 1, 144, 1, n => p.Fps = (int)n, " fps");
            Toggle(SheetContent, "Show keyboard help on launch", p.ShowHelp, on => p.ShowHelp = on);
            Toggle(SheetContent, "Play motion previews on selection", p.AutoPreview, on => p.AutoPreview = on);
            Group(SheetContent, "Wallpaper");
            Toggle(SheetContent, "Restore the last wallpaper when Astra opens", p.RestoreWallpaper, on => p.RestoreWallpaper = on);
            Toggle(SheetContent, "Minimize to the tray when wallpaper is active", p.Tray, on => p.Tray = on);
            Pick(SheetContent, "Background behavior", Policies, p.Activity, v => p.Activity = v);
            Slide(SheetContent, "Reduce activity after", p.IdleMinutes, 0, 90, 1, n => p.IdleMinutes = (int)n, " min", "Never");
            Hint(SheetContent, "Adaptive slows down under large windows and pauses under fullscreen apps. Power saver pauses sooner. Always animate ignores coverage and idle time. Sleep pauses all modes.");
            Group(SheetContent, "Captures and exports");
            var row = Columns(0, 104);
            var location = At(row, 0, Label(p.Folder, "Body"));
            location.Margin = new Thickness(0, 0, 12, 0);
            At(row, 1, ActionButton("Browse…", () =>
            {
                var dialog = new OpenFolderDialog { Title = "Choose an artwork folder", InitialDirectory = p.Folder };
                if (dialog.ShowDialog(this) == true) location.Text = p.Folder = dialog.FolderName;
            }));
            Place(SheetContent, row, 0, 18);
            Group(SheetContent, "Terminal");
            Pick(SheetContent, "Color mode", [new("Automatic", "auto"), new("True color", "truecolor"), new("256 colors", "256"),
                new("16 colors", "16"), new("Plain ASCII", "mono")], p.TerminalInk, v => p.TerminalInk = v);
            Pick(SheetContent, "Terminal quality", [new("Scene default", "original"), new("Compact", "compact"),
                new("Performance", "performance"), new("Quality", "quality"), new("Balanced", "wallpaper")], p.TerminalQuality, v => p.TerminalQuality = v);
            Group(SheetContent, "Advanced rendering");
            Pick(SheetContent, "Backend", [new("Automatic · Vulkan with CPU fallback", "auto"),
                new("Vulkan ray queries", "vulkan"), new("CPU ray tracer", "cpu")], p.Backend, v => p.Backend = v);
            Slide(SheetContent, "CPU threads", p.Threads, 0, 24, 1, n => p.Threads = (int)n, "", "Automatic");
            var adapters = new List<Option<int>> { new("Automatic", -1) };
            if (p.Adapter >= 0) adapters.Add(new("Adapter " + p.Adapter, p.Adapter));
            var adapter = Picker(SheetContent, "Vulkan adapter", adapters, p.Adapter, v => p.Adapter = v);
            var detect = ActionButton("Find compatible GPUs", async () => await DetectDevices(adapter, p), "Quiet", "Display");
            Place(SheetContent, detect, 0, 14);
            Hint(SheetContent, "Preferences apply the next time you launch. Per-scene overrides take priority.");
            Group(SheetContent, "Astra 2.0");
            Place(SheetContent, ActionButton("Open diagnostics folder", () => Reveal(store.Paths.Home), "Quiet", "Folder"));
        }
        Build();
        Choice("Restore defaults", () =>
        {
            p = new Preferences { LastScene = prefs.LastScene, LastWallpaper = prefs.LastWallpaper };
            Build(); SheetScroller.ScrollToTop();
        }, "Quiet");
        Choice("Cancel", CloseSheet);
        Choice("Save preferences", () =>
        {
            try
            {
                store.Save(p);
                prefs = p;
                CloseSheet();
                if (page != Page.Library) Go(page);
                else if (p.AutoPreview && renderer.Current == null) BeginMotion();
                ShowSession();
            }
            catch (Exception ex) { Problem(ex); }
        }, "Primary");
    }

    internal async Task DetectDevices(ComboBox target, Preferences prefsInDialog)
    {
        if (!target.IsEnabled) return;
        target.IsEnabled = false;
        try
        {
            using var probe = Process.Start(new ProcessStartInfo(store.Paths.Engine, "devices")
            {
                UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
                WorkingDirectory = store.Paths.Root
            }) ?? throw new IOException("Could not query display adapters.");
            var output = probe.StandardOutput.ReadToEndAsync();
            var errors = probe.StandardError.ReadToEndAsync();
            try { await probe.WaitForExitAsync().WaitAsync(TimeSpan.FromSeconds(10)); }
            catch (TimeoutException) { probe.Kill(true); throw; }
            if (probe.ExitCode != 0) throw new IOException(await errors);
            var choices = new List<Option<int>> { new("Automatic", -1) };
            foreach (string line in (await output).Split('\n'))
            {
                var match = System.Text.RegularExpressions.Regex.Match(line, @"^\[(\d+)\]\s+(.+?) / Vulkan ");
                if (match.Success) choices.Add(new(match.Groups[2].Value, int.Parse(match.Groups[1].Value)));
            }
            int old = prefsInDialog.Adapter;
            target.ItemsSource = choices;
            target.SelectedIndex = Math.Max(0, choices.FindIndex(item => item.Value == old));
            if (choices.Count == 1) Notify("The driver reported no Vulkan adapters. CPU rendering remains available.");
        }
        catch (Exception ex) { Problem(ex); }
        finally { target.IsEnabled = true; }
    }


    private static string? DropPath(IDataObject data)
    {
        if (!data.GetDataPresent(DataFormats.FileDrop, false)) return null;
        if (data.GetData(DataFormats.FileDrop, false) is not string[] { Length: 1 } files) return null;
        return Path.GetExtension(files[0]).Equals(".astra", StringComparison.OrdinalIgnoreCase) ||
            Path.GetFileName(files[0]).Equals("manifest.json", StringComparison.OrdinalIgnoreCase) ? files[0] : null;
    }

    private void WireImport()
    {
        AllowDrop = true;
        PreviewDragOver += (_, e) =>
        {
            if (!e.Data.GetDataPresent(DataFormats.FileDrop, false)) return;
            e.Handled = true;
            e.Effects = !Busy && !loading && !Shade.IsVisible && !Lightbox.IsVisible && DropPath(e.Data) != null
                ? DragDropEffects.Copy : DragDropEffects.None;
        };
        PreviewDrop += async (_, e) =>
        {
            if (!e.Data.GetDataPresent(DataFormats.FileDrop, false)) return;
            e.Handled = true;
            if (Busy || loading || Shade.IsVisible || Lightbox.IsVisible) return;
            if (DropPath(e.Data) is { } path) await RequestImport(path);
            else Notify("Drop one .astra file or a package manifest.json here.", true);
        };
    }

    private async Task RequestImport(string path)
    {
        if (renderer.Current == null) await AddPackage(path);
        else Confirm("Import scene?", "Astra will stop the current renderer while it checks this package and renders its camera previews.",
            "Stop and import", async () => { await StopCurrent(); await AddPackage(path); });
    }

    private async Task PickPackage()
    {
        if (Busy || loading) return;
        var picker = new OpenFileDialog
        {
            Filter = "Astra scenes|*.astra;manifest.json|Astra package|*.astra|Package manifest|manifest.json",
            Title = "Import scene", CheckFileExists = true,
            InitialDirectory = store.Paths.Examples
        };
        if (picker.ShowDialog(this) == true) await RequestImport(picker.FileName);
    }
    internal async Task AddPackage(string path)
    {
        if (importing != null || closing || loading) return;
        PauseMotion();
        using var cancellation = new CancellationTokenSource();
        importing = cancellation;
        var completion = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        importDone = completion.Task;
        ShowSession();
        Scene? scene = null;
        try { scene = await packages.Import(path, cancellation.Token); }
        catch (OperationCanceledException) { Notify("Import cancelled."); }
        catch (Exception error) { Problem(error); }
        finally { importing = null; completion.TrySetResult(); ShowSession(); }
        if (scene == null || closing) return;
        Go(Page.Library);
        await RefreshScenes(scene.Id);
        Notify($"Added {scene.Title} to the library.");
    }
    private async Task RemovePackage(Scene item)
    {
        try
        {
            packages.Remove(item);
            exports.Remove(item.Id);
            if (prefs.LastWallpaper == item.Id) { prefs.LastWallpaper = ""; Remember(); }
            await RefreshScenes();
            Notify($"Removed {item.Title} from the library.");
        }
        catch (Exception error) { Problem(error); }
    }

    private async void OnKey(object sender, KeyEventArgs e)
    {
        if (e.Handled || e.IsRepeat || closing) return;
        if (Shade.Visibility == Visibility.Visible)
        {
            if (e.Key == Key.Escape) { CloseSheet(); e.Handled = true; }
            return;
        }
        if (Keyboard.FocusedElement is ComboBox { IsDropDownOpen: true }) return;
        if (e.Key == Key.Escape)
        {
            if (Lightbox.IsVisible) Inspect(false);
            else if (SearchBar.IsVisible) SearchOpen(false);
            else if (Toast.IsVisible) ClearToast();
            else if (page != Page.Library) Go(Page.Library);
            e.Handled = true;
            return;
        }
        if (Keyboard.FocusedElement is TextBox)
        {
            if (e.Key == Key.Enter && Search.IsKeyboardFocused && Shelf.Items.Count > 0)
            {
                e.Handled = true;
                Shelf.SelectedIndex = 0;
                Shelf.Focus();
            }
            return;
        }
        if (e.Key == Key.Z && Keyboard.Modifiers == ModifierKeys.None) { Inspect(!Lightbox.IsVisible); e.Handled = true; return; }
        if (Lightbox.IsVisible)
        {
            if (e.Key == Key.Space) { TogglePlay(); e.Handled = true; }
            return;
        }
        if (Keyboard.Modifiers == ModifierKeys.Control)
        {
            e.Handled = true;
            switch (e.Key)
            {
                case Key.F: Go(Page.Library); SearchOpen(true); break;
                case Key.I: await PickPackage(); break;
                case Key.E: Go(Page.Export); break;
                case Key.T: await Launch(Mode.Terminal); break;
                case Key.OemComma: ShowPreferences(); break;
                default: e.Handled = false; break;
            }
            return;
        }
        if (Keyboard.Modifiers != ModifierKeys.None) return;
        e.Handled = true;
        switch (e.Key)
        {
            case Key.C: ShowCameras(); break;
            case Key.F1: ShowHelp(); break;
            case Key.F5: await RefreshScenes(); break;
            case Key.F11: await Launch(Mode.Viewer, true); break;
            case Key.OemComma: Step(-1); break;
            case Key.OemPeriod: Step(1); break;
            case Key.Enter when page == Page.Library && Keyboard.FocusedElement is not (Button or ComboBox):
                await OpenDefault(); break;
            case Key.Space when Keyboard.FocusedElement is not (Button or CheckBox or ComboBox):
                TogglePlay(); break;
            default: e.Handled = false; break;
        }
    }
}
