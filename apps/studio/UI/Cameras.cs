using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Astra.Data;
using Astra.UI;

namespace Astra;

public partial class MainWindow
{
    // Keep only small stills for the currently selected scene. A long list
    // of cameras must not queue work behind a user switching environments.
    private readonly Dictionary<string, BitmapSource> contact = [];
    private readonly SemaphoreSlim cameraReads = new(1, 1);
    private Scene? contactScene;
    private CameraInfo[] favorites = [], available = [];
    private int stripVersion, sheetVersion;
    private string stripKey = "";

    private void PrepareCameras(Scene item)
    {
        if (contactScene != item)
        {
            ++stripVersion; ++sheetVersion;
            contactScene = item;
            contact.Clear();
            stripKey = "";
            available = item.Data.Cameras.Where(c => File.Exists(item.Poster(c.Id))).ToArray();
            favorites = item.Listing.Highlights.Select(k => available.FirstOrDefault(c => c.Id == k))
                .OfType<CameraInfo>().Concat(available).Distinct().ToArray();
        }
        BrowseCameras.IsEnabled = available.Length > 1;
        UpdateStrip();
    }

    private void UpdateStrip()
    {
        if (selected is not { } scene || closing || scene != contactScene) return;
        double width = PreviewBed.ActualWidth;
        double room = PreviewBed.ActualHeight - 46 - width * 9 / 16;
        int count = Math.Min(favorites.Length, Math.Clamp((int)(width / 152), 3, 6));
        bool visible = count > 1 && room > 43 + (width / count - 12) * 9 / 16;
        Strip.Visibility = VisibleIf(visible);
        if (!visible) return;
        string key = $"{count}:{Camera.SelectedValue}";
        if (key == stripKey) return;
        stripKey = key;
        int generation = ++stripVersion;
        Strip.Columns = count;
        var views = favorites.Take(count).ToArray();
        var activeView = available.FirstOrDefault(c => c.Id == (string?)Camera.SelectedValue);
        if (activeView != null && !views.Contains(activeView)) views[^1] = activeView;
        _ = LoadViews(scene, Strip, views, () => generation == stripVersion);
    }

    private void ShowCameras()
    {
        if (selected is not { } scene || available.Length < 2 || closing) return;
        SheetOpen("Choose a camera", 870);
        int generation = sheetVersion;
        var grid = new UniformGrid { Columns = Math.Min(available.Length, 3), Margin = new Thickness(-5, 0, -5, 2) };
        SheetContent.Children.Add(grid);
        if (available.Length < scene.Data.Cameras.Length)
            Hint(SheetContent, "This package has more views in the camera menu. Start the viewer to see them live.");
        Choice("Cancel", CloseSheet);
        _ = LoadViews(scene, grid, available, () => generation == sheetVersion && Shade.IsVisible);
        var active = grid.Children.OfType<Button>().FirstOrDefault(button => (string)button.Tag == (string?)Camera.SelectedValue);
        active?.Focus();
        active?.BringIntoView();
    }

    private async Task LoadViews(Scene scene, UniformGrid parent, CameraInfo[] views, Func<bool> current)
    {
        bool sheet = parent != Strip;
        parent.Children.Clear();
        var images = new List<(CameraInfo camera, Image image)>();
        foreach (var camera in views)
        {
            bool chosen = camera.Id == (string?)Camera.SelectedValue;
            var picture = new Image { Stretch = Stretch.Uniform };
            RenderOptions.SetBitmapScalingMode(picture, BitmapScalingMode.HighQuality);
            var frame = new Border { Background = Brushes.Black, Child = new FilmAspect { Child = picture } };
            var body = new StackPanel();
            body.Children.Add(frame);
            body.Children.Add(new TextBlock
            {
                Text = camera.Name, FontSize = sheet ? 13 : 12, Foreground = Tone(chosen ? "Text" : "Label"),
                Margin = new Thickness(3, 5, 3, 2), TextTrimming = TextTrimming.CharacterEllipsis
            });
            var button = new Button
            {
                Height = double.NaN, Tag = camera.Id,
                HorizontalContentAlignment = HorizontalAlignment.Stretch,
                Padding = new Thickness(4), Margin = new Thickness(4, 0, 4, sheet ? 11 : 0),
                Background = chosen ? Tone("Raised") : Brushes.Transparent,
                BorderBrush = chosen ? Tone("Label") : Brushes.Transparent, Content = body,
                ToolTip = camera.Name + (camera.Moving ? "  ·  Camera path" : "  ·  Fixed viewpoint")
            };
            Accessible(button, camera.Name);
            button.Click += (_, _) =>
            {
                if (sheet) CloseSheet();
                if (scene == selected) Camera.SelectedValue = camera.Id;
            };
            parent.Children.Add(button);
            if (camera.Id == scene.Listing.Entry && scene.Thumbnail != null) picture.Source = scene.Thumbnail;
            else if (contact.TryGetValue(camera.Id, out var image)) picture.Source = image;
            else images.Add((camera, picture));
        }
        foreach (var (camera, image) in images)
        {
            if (!current() || closing) return;
            await cameraReads.WaitAsync();
            try
            {
                if (!current() || closing) return;
                if (!contact.TryGetValue(camera.Id, out var bitmap))
                {
                    bitmap = await Task.Run(() => CellStream.Load(scene.Poster(camera.Id)).Poster(true));
                    if (contactScene != scene || closing) return;
                    if (contact.Count < 36) contact[camera.Id] = bitmap;
                }
                image.Source = bitmap;
            }
            catch (Exception ex)
            {
                store.Record($"Camera preview {camera.Id} / {ex.Message}");
                image.ToolTip = "Preview unavailable";
            }
            finally { cameraReads.Release(); }
        }
    }
}
