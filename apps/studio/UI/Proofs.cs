using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media.Imaging;
using Astra.Data;
using Astra.Runtime;
using Forms = System.Windows.Forms;

namespace Astra;

public partial class MainWindow
{
    private bool proofing;
    private Task proofDone = Task.CompletedTask;
    private Slider? sceneTime;
    private void SetExportCamera(Scene scene, string camera)
    {
        var job = ExportFor(scene);
        job.Camera = camera;
        job.Instant = scene.Moment(camera);
        if (sceneTime != null) sceneTime.Value = job.Instant;
    }

    private (int Width, int Height) DesktopSize(Scene scene)
    {
        var display = Forms.Screen.AllScreens.FirstOrDefault(d => d.DeviceName == prefs.Display) ?? Forms.Screen.PrimaryScreen;
        if (display == null) throw new InvalidOperationException("Select an available display.");
        int scale = scene.Profile.WallpaperScale;
        return (display.Bounds.Width * scale / 100, display.Bounds.Height * scale / 100);
    }

    internal async Task RenderPreview()
    {
        if (selected is not { } scene || page == Page.Library || closing || Busy || renderer.Current != null) return;
        Keyboard.ClearFocus();
        PauseMotion();
        Flush();
        var source = page;
        var target = page switch { Page.Wallpaper => Mode.Wallpaper, Page.Export => Mode.Export, _ => Mode.Viewer };
        string camera = CameraFor(scene);
        var export = page == Page.Export ? ExportFor(scene) with { } : null;
        double instant = export != null ? export.Video ? 0 : export.Instant : scene.Moment(camera);
        string file = Path.Combine(store.Paths.Home, $"preview-{Guid.NewGuid():N}.png");
        int version = ++revision;
        var done = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        proofDone = done.Task;
        proofing = true;
        ShowSession();
        try
        {
            ClearToast();
            var (width, height) = source == Page.Wallpaper ? DesktopSize(scene) :
                export == null ? (prefs.WindowWidth, prefs.WindowHeight) : (export.Width, export.Height);
            if (scene.InstalledAt != null) await Task.Run(() => Packages.VerifyInstalled(scene.InstalledAt));
            if (version != revision || closing) return;
            var plan = RenderPlan.Frame(scene, prefs, target, file, width, height, instant, export);
            var session = await renderer.Start(plan);
            var result = await session.Completion;
            if (!result.Success || closing || version != revision || page != source) return;
            var bitmap = await Task.Run(() =>
            {
                // Only this process's just-completed native PNG is read here.
                var image = new BitmapImage();
                using var stream = File.OpenRead(file);
                image.BeginInit();
                image.CacheOption = BitmapCacheOption.OnLoad;
                if (width > 4096 || height > 4096)
                {
                    if (width >= height) image.DecodePixelWidth = 4096;
                    else image.DecodePixelHeight = 4096;
                }
                image.StreamSource = stream;
                image.EndInit();
                image.Freeze();
                return image;
            });
            if (closing || version != revision || page != source) return;
            preview = default;
            canPlay = false; resumePreview = false;
            clip = null; back = null; buffer = null;
            PictureMessage.Text = "";
            PlayPreview.Visibility = Timeline.Visibility = Timecode.Visibility = Visibility.Collapsed;
            StillHint.Visibility = Visibility.Visible;
            StillHint.Text = $"Rendered preview   ·   {instant:0.0} s";
            PlateLabel.Text = $"{width} × {height}  px";
            SetArtwork(bitmap);
        }
        catch (Exception ex) { if (!closing) Problem(ex); }
        finally
        {
            try { File.Delete(file); }
            catch (IOException ex) { store.Record(ex.Message); }
            catch (UnauthorizedAccessException ex) { store.Record(ex.Message); }
            proofing = false;
            done.TrySetResult();
            ShowSession();
        }
    }
}
