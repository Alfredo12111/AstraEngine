using System.ComponentModel;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using Astra.Data;
using Astra.Runtime;
using Astra.UI;

namespace Astra;

internal enum Page { Library, Customize, Wallpaper, Export }

public partial class MainWindow : Window
{
    private readonly Store store;
    private readonly Catalog catalog;
    private readonly Renderer renderer;
    private readonly Packages packages;
    private readonly bool testing;
    private Preferences prefs;
    private IReadOnlyList<Scene> scenes = [];
    private Scene? selected;
    private Page page;
    private int scans;
    private bool picking, loading, closing, closed, startup = true;
    private CancellationTokenSource? importing;
    private Task importDone = Task.CompletedTask;
    private readonly Dictionary<string, ExportPlan> exports = [];
    private readonly DispatcherTimer saveTimer = new() { Interval = TimeSpan.FromMilliseconds(350) };
    private readonly HashSet<Scene> dirty = [];
    private readonly DispatcherTimer toastTimer = new() { Interval = TimeSpan.FromSeconds(5) };
    private Action? toastAction;
    internal bool Ready { get; private set; }
    internal Scene? Selection => selected;
    internal Renderer Engine => renderer;
    internal IReadOnlyList<Scene> Scenes => scenes;

    internal MainWindow(Store storage, bool test = false)
    {
        store = storage;
        testing = test;
        catalog = new Catalog(store);
        renderer = new Renderer(store);
        packages = new Packages(store, catalog, renderer);
        prefs = store.LoadPreferences();
        InitializeComponent();
        if (!test)
        {
            Width = Math.Min(Width, Math.Max(720, SystemParameters.WorkArea.Width - 58));
            Height = Math.Min(Height, Math.Max(490, SystemParameters.WorkArea.Height - 70));
            MinHeight = Math.Min(MinHeight, SystemParameters.WorkArea.Height);
            MinWidth = Math.Min(MinWidth, SystemParameters.WorkArea.Width);
        }
        Minimize.Click += (_, _) => WindowState = WindowState.Minimized;
        Maximize.Click += (_, _) => WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized;
        Quit.Click += (_, _) => Close();
        StateChanged += (_, _) => WindowChanged();
        SizeChanged += (_, _) => LayoutPanels();
        Loaded += async (_, _) => await Initialize();
        Closing += OnClosing;
        Closed += (_, _) => { DisposeTray(); closed = true; };
        PreviewKeyDown += OnKey;
        Deactivated += (_, _) => PauseMotion();
        Activated += (_, _) => { if (prefs.AutoPreview && page == Page.Library && renderer.Current == null) ResumeIfAllowed(); };
        LibraryNav.Click += (_, _) => Go(Page.Library);
        WallpaperNav.Click += (_, _) => Go(Page.Wallpaper);
        ExportNav.Click += (_, _) => Go(Page.Export);
        Customize.Click += (_, _) => Go(page == Page.Customize ? Page.Library : Page.Customize);
        Info.Click += (_, _) => ShowInfo();
        Help.Click += (_, _) => ShowHelp();
        Settings.Click += (_, _) => ShowPreferences();
        Dismiss.Click += (_, _) => CloseSheet();
        Back.Click += (_, _) => Go(Page.Library);
        Refresh.Click += async (_, _) => await RefreshScenes();
        FindScene.Click += (_, _) => SearchOpen(SearchBar.Visibility != Visibility.Visible);
        ClearSearch.Click += (_, _) => SearchOpen(false);
        Search.TextChanged += (_, _) => Filter();
        ImportScene.Click += async (_, _) => await PickPackage();
        Shelf.SelectionChanged += (_, _) =>
        {
            if (!picking && Shelf.SelectedItem is Scene scene && scene != selected) Select(scene);
        };
        Shelf.MouseDoubleClick += async (_, e) =>
        {
            if (e.OriginalSource is DependencyObject item &&
                ItemsControl.ContainerFromElement(Shelf, item) is ListBoxItem) await OpenDefault();
        };
        Camera.SelectionChanged += (_, _) => ChooseCamera();
        BrowseCameras.Click += (_, _) => ShowCameras();
        PreviewBed.SizeChanged += (_, _) => UpdateStrip();
        Previous.Click += (_, _) => Step(-1);
        Next.Click += (_, _) => Step(1);
        Proof.Click += async (_, _) => await RenderPreview();
        Open.Click += async (_, _) => await OpenDefault();
        Terminal.Click += async (_, _) => await Launch(Mode.Terminal);
        Fullscreen.Click += async (_, _) => await Launch(Mode.Viewer, true);
        Apply.Click += async (_, _) => await ApplyOrStop();
        CloseToast.Click += (_, _) => ClearToast();
        ToastAction.Click += (_, _) => { var action = toastAction; ClearToast(); action?.Invoke(); };
        toastTimer.Tick += (_, _) => ClearToast();
        saveTimer.Tick += (_, _) => Flush();
        WireImport();
        WirePlayer();
        WireTransport();
    }

    private async Task Initialize()
    {
        store.Record("Astra 2.0 / library started");
        await RefreshScenes();
        startup = false;
        if (closed || closing) return;
        if (!File.Exists(store.Paths.Engine))
            Notify("The renderer is missing. Extract the complete Windows package.", true);
        if (prefs.RestoreWallpaper && prefs.LastWallpaper.Length > 0 && !testing && !ExplicitStart)
        {
            var restore = scenes.FirstOrDefault(s => s.Id == prefs.LastWallpaper);
            if (restore != null) await Launch(Mode.Wallpaper, scene: restore);
            else Notify("The previous wallpaper is no longer installed.", true);
        }
    }

    internal async Task RefreshScenes(string? preferred = null)
    {
        if (loading || importing != null || closing) return;
        Flush();
        int current = ++scans;
        loading = true;
        Ready = false;
        Refresh.IsEnabled = ImportScene.IsEnabled = false;
        if (scenes.Count == 0) Empty.Visibility = Visibility.Visible;
        try
        {
            string id = preferred ?? selected?.Id ?? prefs.LastScene;
            var collection = await Task.Run(catalog.Discover);
            if (current != scans || closing) return;
            scenes = collection;
            SearchOpen(false);
            var scene = scenes.FirstOrDefault(x => x.Id == id) ?? scenes.FirstOrDefault();
            if (scene != null)
            {
                Empty.Visibility = Visibility.Collapsed;
                if (scene != selected) Select(scene);
                _ = ReadThumbnails(collection, current);
            }
            else
            {
                selected = null;
                EmptyText.Text = "No installed scenes could be loaded. Import a package or extract a fresh copy of Astra.";
                Empty.Visibility = Visibility.Visible;
                Go(Page.Library);
            }
            foreach (var notice in store.Drain()) Notify(notice, true);
            ShowSession();
        }
        catch (Exception ex) { Problem(ex); }
        finally
        {
            loading = false;
            Refresh.IsEnabled = ImportScene.IsEnabled = true;
            Ready = true;
        }
    }

    private async Task ReadThumbnails(IReadOnlyList<Scene> collection, int version)
    {
        foreach (var scene in collection.OrderByDescending(s => s == selected))
        {
            if (closing || scans != version) return;
            try
            {
                scene.Thumbnail = await Task.Run(() => CellStream.Load(scene.Poster(scene.Listing.Entry)).Poster(true));
                if (closing || scans != version) return;
                scene.RefreshThumbnail();
                if (renderer.Current?.Plan.Id == scene.Id) LiveThumb.Source = scene.Thumbnail;
            }
            catch (Exception ex)
            {
                store.Record($"Thumbnail {scene.Id} / {ex.Message}");
                Notify($"Could not read the preview for {scene.Title}. Reinstall its scene files.", true);
            }
        }
    }

    private void Filter()
    {
        var query = Search.Text.Trim();
        SearchHint.Visibility = VisibleIf(query.Length == 0);
        var list = scenes.Where(item => (item.Title + " " + item.Subtitle + " " + item.Listing.Author)
            .Contains(query, StringComparison.OrdinalIgnoreCase)).ToList();
        picking = true;
        Shelf.ItemsSource = list;
        Shelf.SelectedItem = selected;
        picking = false;
        NoMatches.Visibility = VisibleIf(list.Count == 0 && query.Length != 0);
    }
    private void SearchOpen(bool open)
    {
        SearchBar.Visibility = VisibleIf(open);
        if (open) { Search.Focus(); Search.SelectAll(); }
        else { Search.Text = ""; Filter(); }
    }
    internal void Select(Scene scene)
    {
        if (scene != selected) Flush();
        selected = scene;
        prefs.LastScene = scene.Id;
        if (!startup) Remember();
        picking = true;
        Shelf.SelectedItem = scene;
        Shelf.ScrollIntoView(scene);
        picking = false;
        SceneTitle.Text = scene.Subtitle;
        SceneTitle.ToolTip = scene.Subtitle;
        Description.Text = scene.Listing.Description;
        Description.ToolTip = scene.Listing.Description;
        Title = scene.Title + "  ·  Astra";
        Go(page);
    }

    private ExportPlan ExportFor(Scene scene)
    {
        if (!exports.TryGetValue(scene.Id, out var job))
        {
            job = new ExportPlan { Camera = scene.Profile.Camera, Duration = scene.Listing.Seconds, Instant = scene.Moment(scene.Profile.Camera) };
            exports.Add(scene.Id, job);
        }
        return job;
    }
    private string CameraFor(Scene item) => page switch
    {
        Page.Wallpaper => item.Profile.WallpaperCamera,
        Page.Export => ExportFor(item).Camera,
        _ => item.Profile.Camera
    };
    internal void Go(Page destination)
    {
        if (selected == null) destination = Page.Library;
        sceneTime = null;
        if (destination == Page.Export && page != Page.Export && selected != null && !ExportFor(selected).Video)
            SetExportCamera(selected, CameraFor(selected));
        page = destination;
        LibraryNav.Tag = page is Page.Library or Page.Customize ? "selected" : "";
        WallpaperNav.Tag = page == Page.Wallpaper ? "selected" : "";
        ExportNav.Tag = page == Page.Export ? "selected" : "";
        Proof.Visibility = Back.Visibility = Inspector.Visibility = VisibleIf(page != Page.Library);
        QuickLaunch.Visibility = VisibleIf(page == Page.Library);
        Customize.Visibility = VisibleIf(page != Page.Customize);
        Options.Children.Clear(); Commands.Children.Clear();
        Scroller.ScrollToTop();
        LayoutPanels();
        if (selected is not { } item) return;
        picking = true;
        Camera.ItemsSource = item.Data.Cameras;
        Camera.SelectedValue = CameraFor(item);
        Camera.IsEnabled = Previous.IsEnabled = Next.IsEnabled = item.Data.Cameras.Length > 1;
        picking = false;
        PrepareCameras(item);
        SetPanel(item);
        ShowSession();
        _ = ShowCamera(item, CameraFor(item));
    }

    private void ChooseCamera()
    {
        if (picking || selected is not { } item || Camera.SelectedItem is not CameraInfo view) return;
        if (page == Page.Wallpaper) item.Profile.WallpaperCamera = view.Id;
        else if (page == Page.Export) SetExportCamera(item, view.Id);
        else item.Profile.Camera = view.Id;
        if (page != Page.Export) Remember(item);
        UpdateStrip();
        _ = ShowCamera(item, view.Id);
        if (renderer.Current is { Active:true } live && live.Plan.Id == item.Id &&
            (page == Page.Wallpaper && live.Plan.Mode == Mode.Wallpaper ||
             page is Page.Library or Page.Customize && live.Plan.Mode is Mode.Terminal or Mode.Viewer))
            _ = renderer.Send("camera " + view.Id);
    }
    private void Step(int delta)
    {
        int count = Camera.Items.Count;
        if (count > 0) Camera.SelectedIndex = (Camera.SelectedIndex + count + delta) % count;
    }

    private void LayoutPanels()
    {
        if (!IsInitialized || Actions == null) return;
        double w = Math.Max(1, ActualWidth), h = Math.Max(1, ActualHeight);
        bool panel = page != Page.Library;
        double rail = w >= 1510 ? 287 : w < 1070 ? 210 : w < 1200 ? 237 : 264;
        if (w < 910 && !panel) rail = 185;
        if (w < 1120 && panel) rail = 0;
        double inspector = panel ? w > 1250 ? 336 : 306 : 0;
        RailColumn.Width = new GridLength(rail);
        Rail.Visibility = VisibleIf(rail > 0);
        InspectorColumn.Width = new GridLength(inspector);
        double available = w - rail - inspector;
        double margin = available < 800 ? 19 : w > 1540 ? 44 : 32;
        bool shortWindow = h < 696 || (Transport.IsVisible && h < 770);
        ContentArea.Margin = new Thickness(margin, shortWindow ? 13 : 23, margin, shortWindow ? 14 : 24);
        Heading.Margin = new Thickness(0, 0, 0, shortWindow ? 12 : 20);
        Actions.Margin = new Thickness(0, shortWindow ? 12 : 20, 0, 0);
        SceneTitle.FontSize = available < 740 ? 21 : 25;
        Description.Visibility = VisibleIf(!shortWindow || available > 830);
        SettingsLabel.Visibility = VisibleIf(available > 680);
        ApplyText.Visibility = VisibleIf(available > 812);
        Previous.Visibility = Next.Visibility = VisibleIf(available > 795 || panel);
        Arrows.Visibility = VisibleIf(available > 585 || panel);
        Actions.ColumnDefinitions[0].Width = page == Page.Library
            ? new GridLength(available > 885 ? 272 : available > 735 ? 223 : 185)
            : new GridLength(1, GridUnitType.Star);
        PlateLabel.Visibility = VisibleIf(available > 610);
        Help.Visibility = VisibleIf(w >= 900);
        Sheet.MaxHeight = Math.Min(744, Math.Max(330, h - 82));
        Sheet.MaxWidth = Math.Max(420, w - 62);
        Toast.Margin = new Thickness(20, 0, 20, Transport.Visibility == Visibility.Visible ? 83 : 19);
    }

    private void Remember(Scene? scene = null)
    {
        if (scene != null) dirty.Add(scene);
        saveTimer.Stop(); saveTimer.Start();
    }
    private void Flush()
    {
        if (!saveTimer.IsEnabled && dirty.Count == 0) return;
        saveTimer.Stop();
        try
        {
            foreach (var scene in dirty) store.Save(scene);
            dirty.Clear();
            store.Save(prefs);
        }
        catch (Exception ex) { Problem(ex); }
    }
    internal static Visibility VisibleIf(bool visible) => visible ? Visibility.Visible : Visibility.Collapsed;
    private Brush Tone(string name) => (Brush)FindResource(name);
    private void ClearToast() { toastTimer.Stop(); Toast.Visibility = Visibility.Collapsed; toastAction = null; }
    private void Problem(Exception ex)
    {
        store.Record(ex.ToString());
        Notify(ex.Message, true);
    }
    private void Notify(string text, bool error = false, string? action = null, Action? callback = null)
    {
        toastTimer.Stop();
        toastAction = callback;
        ToastMessage.Text = text; ToastMessage.ToolTip = text;
        ToastIcon.Kind = error ? "Alert" : "Check";
        System.Windows.Documents.TextElement.SetForeground(ToastIcon, Tone(error ? "Danger" : "Text"));
        ToastAction.Content = action;
        ToastAction.Visibility = VisibleIf(action != null);
        Toast.Visibility = Visibility.Visible;
        toastTimer.Interval = TimeSpan.FromSeconds(error ? 12 : 5);
        toastTimer.Start();
    }
}
