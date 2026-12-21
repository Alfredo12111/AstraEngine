using Astra.Data;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Astra;

public partial class MainWindow
{
    private (Scene? Scene, string? Id) preview;
    private int revision, shownFrame, requestedFrame;
    private bool seekGuard, decoding, playing, canPlay, resumePreview;
    private string? clipFile;
    private readonly DispatcherTimer clock = new(DispatcherPriority.Background);
    private readonly Stopwatch playback = new();
    private readonly SemaphoreSlim reads = new(1, 1);
    private int firstFrame;
    private CellStream? clip;
    private int[]? buffer;
    private WriteableBitmap? back;
    private Point? drag;
    private int totalFrames = 120, rate = 15;
    internal int CurrentFrame => shownFrame;
    internal bool Playing => playing;
    internal bool LoadedPlate => Artwork.Source != null && PictureMessage.Text == "";

    private void WirePlayer()
    {
        PlayPreview.Click += (_, _) => TogglePlay();
        Timeline.ValueChanged += (_, _) =>
        {
            if (seekGuard) return;
            PauseMotion();
            resumePreview = false;
            Seek((int)Math.Round(Timeline.Value));
        };
        Frame.MouseLeftButtonUp += (_, _) => Inspect(true);
        Enlarge.Click += (_, _) => Inspect(true);
        CloseInspection.Click += (_, _) => Inspect(false);
        ZoomButton.Click += (_, _) => ZoomActual();
        InspectionArea.MouseWheel += (_, e) =>
        {
            var at = e.GetPosition(InspectionArea);
            ZoomTo(Zoom.ScaleX * (e.Delta > 0 ? 1.25 : .8), at);
        };
        InspectionArea.MouseLeftButtonDown += (_, e) =>
        {
            if (e.ClickCount == 2) { ZoomActual(); return; }
            drag = e.GetPosition(InspectionArea);
            InspectionArea.CaptureMouse();
        };
        InspectionArea.MouseMove += (_, e) =>
        {
            if (drag is not { } start || !InspectionArea.IsMouseCaptured) return;
            var next = e.GetPosition(InspectionArea);
            Pan.X += next.X - start.X; Pan.Y += next.Y - start.Y;
            ClampPan(); drag = next;
        };
        InspectionArea.MouseLeftButtonUp += (_, _) => { drag = null; InspectionArea.ReleaseMouseCapture(); };
        clock.Interval = TimeSpan.FromMilliseconds(26);
        clock.Tick += (_, _) =>
        {
            if (!playing) return;
            int desired = firstFrame + (int)(playback.Elapsed.TotalSeconds * rate);
            if (desired >= totalFrames)
            {
                desired = totalFrames - 1;
                PauseMotion(); resumePreview = false;
            }
            if (desired != shownFrame) Seek(desired);
        };
    }

    private async Task ShowCamera(Scene scene, string id)
    {
        if (preview == (scene, id) && LoadedPlate)
        {
            if (page != Page.Library) PauseMotion();
            else if (prefs.AutoPreview && renderer.Current == null) ResumeIfAllowed();
            return;
        }
        preview = (scene, id);
        int generation = ++revision;
        PauseMotion(); resumePreview = false;
        clip = null; back = null; buffer = null;
        bool fallback = !File.Exists(scene.Poster(id));
        string path = scene.Poster(fallback ? scene.Listing.Entry : id);
        canPlay = !fallback && id == scene.Listing.Entry && File.Exists(scene.MotionFile);
        clipFile = canPlay ? scene.MotionFile : null;
        PlayPreview.Visibility = Timeline.Visibility = Timecode.Visibility = VisibleIf(canPlay);
        StillHint.Visibility = VisibleIf(!canPlay);
        StillHint.Text = fallback ? "Opening view · launch to see this camera" : "Camera preview";
        PictureMessage.Text = "";
        if (scene.Thumbnail != null && id == scene.Listing.Entry) Artwork.Source = scene.Thumbnail;
        else if (contact.TryGetValue(id, out var thumbnail)) Artwork.Source = thumbnail;
        else Artwork.Source = null;
        totalFrames = 120; rate = 15;
        requestedFrame = 0;
        Position(0);
        InspectTitle.Text = scene.Title + "    /    " + scene.Camera(id).Name;
        try
        {
            await reads.WaitAsync();
            try
            {
                if (revision != generation || closing) return;
                var frame = await Task.Run(() =>
                {
                    var stream = CellStream.Load(path);
                    return (image:stream.Poster(), stream.Columns, stream.Rows);
                });
                if (revision != generation || closing) return;
                PlateLabel.Text = $"{frame.Columns} × {frame.Rows}  ASCII";
                SetArtwork(frame.image);
                if (canPlay && prefs.AutoPreview && page == Page.Library && renderer.Current == null && IsActive && !testing)
                    BeginMotion();
            }
            finally { reads.Release(); }
        }
        catch (Exception ex)
        {
            if (revision != generation) return;
            store.Record(ex.ToString());
            PictureMessage.Text = "Preview unavailable. You can still open the scene in the viewer.";
            PlateLabel.Text = "";
            canPlay = false;
            PlayPreview.Visibility = Timeline.Visibility = Timecode.Visibility = Visibility.Collapsed;
        }
    }
    private void SetArtwork(ImageSource source)
    {
        Artwork.Source = source;
        if (Lightbox.Visibility == Visibility.Visible) Magnified.Source = source;
    }
    private void Position(int index)
    {
        shownFrame = index;
        seekGuard = true;
        Timeline.Maximum = totalFrames - 1;
        Timeline.Value = index;
        seekGuard = false;
        static string Stamp(int second) => $"{second / 60}:{second % 60:00}";
        Timecode.Text = Stamp((index == totalFrames - 1 ? totalFrames : index) / rate) +
            " / " + Stamp(totalFrames / rate);
    }
    private void BeginMotion()
    {
        if (!canPlay || playing || closing || !IsVisible) return;
        firstFrame = shownFrame == totalFrames - 1 ? 0 : shownFrame;
        playing = true;
        PlayGlyph.Kind = "Pause";
        PlayPreview.ToolTip = "Pause preview  ·  Space";
        playback.Restart();
        clock.Start();
        Seek(firstFrame);
    }
    private void TogglePlay()
    {
        if (playing) { PauseMotion(); resumePreview = false; }
        else BeginMotion();
    }
    private void PauseMotion()
    {
        if (playing) resumePreview = true;
        clock.Stop();
        playback.Stop();
        playing = false;
        PlayGlyph.Kind = "Play";
        PlayPreview.ToolTip = "Play preview  ·  Space";
    }
    private void ResumeIfAllowed()
    {
        if (resumePreview && IsActive && Shade.Visibility != Visibility.Visible && !testing) BeginMotion();
    }
    private async void Seek(int frame)
    {
        if (!canPlay || clipFile == null) return;
        requestedFrame = Math.Clamp(frame, 0, totalFrames - 1);
        if (decoding) return;
        decoding = true;
        int generation = revision;
        try
        {
            if (clip == null)
            {
                string path = clipFile;
                var loaded = await Task.Run(() => CellStream.Load(path));
                if (generation != revision || closing) return;
                clip = loaded; totalFrames = loaded.Frames; rate = loaded.Fps;
                requestedFrame = Math.Clamp(requestedFrame, 0, totalFrames - 1);
                back = new WriteableBitmap(loaded.Width, loaded.Height, 96, 96, PixelFormats.Bgr32, null);
                buffer = new int[loaded.Width * loaded.Height];
                if (playing) playback.Restart();
            }
            var stream = clip;
            var pixels = buffer!;
            do
            {
                int target = Math.Clamp(requestedFrame, 0, totalFrames - 1);
                await Task.Run(() => stream.Copy(target, pixels));
                if (generation != revision || closing) return;
                back!.WritePixels(new Int32Rect(0, 0, stream.Width, stream.Height), pixels, stream.Width * 4, 0);
                SetArtwork(back);
                Position(target);
            } while (requestedFrame != shownFrame && !playing);
        }
        catch (Exception ex)
        {
            if (generation != revision) return;
            PauseMotion(); canPlay = false;
            PlayPreview.Visibility = Timeline.Visibility = Timecode.Visibility = Visibility.Collapsed;
            StillHint.Text = "Camera preview";
            StillHint.Visibility = Visibility.Visible;
            store.Record(ex.ToString());
            Notify("This motion preview is damaged. The full viewer is still available.", true);
        }
        finally { decoding = false; }
    }

    private void Inspect(bool show)
    {
        if (show && Artwork.Source == null) return;
        Lightbox.Visibility = VisibleIf(show);
        Work.IsEnabled = !show;
        Magnified.Source = show ? Artwork.Source : null;
        if (show) { ClearToast(); CloseInspection.Focus(); }
        ZoomTo(1, default);
    }
    private void ZoomActual()
    {
        if (Magnified.Source is not BitmapSource bitmap || InspectionArea.ActualWidth == 0) return;
        double scale = Math.Max(bitmap.PixelWidth / InspectionArea.ActualWidth, bitmap.PixelHeight / InspectionArea.ActualHeight);
        scale /= VisualTreeHelper.GetDpi(this).DpiScaleX;
        ZoomTo(Zoom.ScaleX > 1.01 ? 1 : Math.Max(1, scale), new(InspectionArea.ActualWidth / 2, InspectionArea.ActualHeight / 2));
    }
    private void ZoomTo(double factor, Point at)
    {
        factor = Math.Clamp(factor, 1, 6);
        double ratio = factor / Zoom.ScaleX;
        Pan.X = Pan.X * ratio + (at.X - InspectionArea.ActualWidth / 2) * (1 - ratio);
        Pan.Y = Pan.Y * ratio + (at.Y - InspectionArea.ActualHeight / 2) * (1 - ratio);
        Zoom.ScaleX = Zoom.ScaleY = factor;
        ZoomButton.Content = factor > 1.01 ? "Fit preview" : "Actual size";
        InspectionArea.Cursor = factor > 1 ? Cursors.SizeAll : Cursors.Arrow;
        RenderOptions.SetBitmapScalingMode(Magnified, factor >= 2 ? BitmapScalingMode.NearestNeighbor : BitmapScalingMode.HighQuality);
        ClampPan();
    }
    private void ClampPan()
    {
        double x = Math.Max(0, (Magnified.ActualWidth * Zoom.ScaleX - InspectionArea.ActualWidth) / 2);
        double y = Math.Max(0, (Magnified.ActualHeight * Zoom.ScaleY - InspectionArea.ActualHeight) / 2);
        Pan.X = Math.Clamp(Pan.X, -x, x);
        Pan.Y = Math.Clamp(Pan.Y, -y, y);
    }
}
