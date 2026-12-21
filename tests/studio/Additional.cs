using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Astra.Data;
using Astra.UI;
using PanelPage = Astra.Page;

namespace Astra.Tests;
internal static partial class Program
{

    private static partial async Task Additional(string[] args)
    {
        if (!args.Contains("--ui") && !args.Contains("--icon")) return;
        var app = new Application
        {
            ShutdownMode = ShutdownMode.OnExplicitShutdown,
            Resources = new ResourceDictionary { Source = new Uri("/Astra;component/UI/Theme.xaml", UriKind.Relative) }
        };
        if (args.Contains("--icon")) IconFile(Path.Combine(scratch, "Astra.ico"));
        if (!args.Contains("--ui")) return;
        var window = new MainWindow(store, true)
        {
            WindowStartupLocation = WindowStartupLocation.Manual, Left = -9000, Top = -7000,
            ShowActivated = false, ShowInTaskbar = false, Width = 1280, Height = 838
        };
        async Task Snapshot(string name)
        {
            await Task.Delay(160);
            await Dispatcher.Yield(DispatcherPriority.ApplicationIdle);
            CellStream.Save(window.Surface, Path.Combine(scratch, name + ".png"));
            Say("UI " + name);
        }
        void Click(Button button) => button.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        window.Show();
        try
        {
            await Wait(() => window.Ready && window.LoadedPlate && window.Scenes.All(s => s.Thumbnail != null), "Library load");
            await Snapshot("library");
            Require(window.Timeline.ActualWidth > 200, "Preview timeline collapsed");
            Click(window.PlayPreview);
            await Wait(() => window.CurrentFrame >= 5, "Preview animation");
            Click(window.PlayPreview);
            Require(!window.Playing, "Preview did not pause");
            window.Timeline.Value = 80;
            await Wait(() => window.CurrentFrame == 80, "Scrub");
            Click(window.Enlarge);
            Click(window.ZoomButton);
            await Snapshot("inspect");
            Click(window.CloseInspection);
            window.Shelf.SelectedIndex = 1;
            await Wait(() => window.LoadedPlate && window.Selection?.Id == "rt64", "Select observatory");
            await Snapshot("observatory");
            Click(window.BrowseCameras);
            var choices = window.SheetContent.Children.OfType<System.Windows.Controls.Primitives.UniformGrid>().Single();
            Require(choices.Children.Count == 30, "Missing camera tiles");
            await Wait(() => choices.Children.OfType<Button>().All(b =>
                ((Image)((FilmAspect)((Border)((StackPanel)b.Content).Children[0]).Child).Child).Source != null), "Camera selection grid");
            await Snapshot("cameras");
            Click((Button)choices.Children[6]);
            await Wait(() => window.LoadedPlate && window.Camera.SelectedIndex == 6, "Grid camera selection");
            window.Camera.SelectedIndex = 0;
            Click(window.Customize);
            await Wait(() => window.Strip.Children.Count >= 3 && window.Strip.IsVisible, "Shortcut tiles");
            await Snapshot("weather");
            Click(window.WallpaperNav); await Snapshot("wallpaper");
            Click(window.ExportNav); await Snapshot("export");
            Click(window.Settings); await Snapshot("settings");
            Click(window.Dismiss);
            Click(window.LibraryNav);
            window.Width = 922; window.Height = 615;
            window.Camera.SelectedIndex = 6;
            await Wait(() => window.LoadedPlate, "Alternate camera");
            await Snapshot("compact");
            Click(window.ExportNav); await Snapshot("compact-export");
            window.Width = 1640; window.Height = 932;
            window.Go(PanelPage.Library);
            window.Select(window.Scenes[0]);
            await Snapshot("wide");
            Click(window.Help); await Snapshot("help"); Click(window.Dismiss);
            Click(window.Info); await Snapshot("info"); Click(window.Dismiss);
            if (args.Contains("--workflow")) await WindowFlow(window, Snapshot);
        }
        finally { await window.Finish(); window.Hide(); }
    }

    private static void IconFile(string path)
    {
        int[] sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256];
        using var output = File.Create(path);
        using var file = new BinaryWriter(output);
        file.Write((short)0); file.Write((short)1); file.Write((short)sizes.Length);
        int offset = 6 + sizes.Length * 16;
        foreach (int size in sizes)
        {
            var visual = new DrawingVisual();
            using (var context = visual.RenderOpen()) Mark.Draw(context, size, true);
            var bitmap = new RenderTargetBitmap(size, size, 96, 96, PixelFormats.Pbgra32);
            bitmap.Render(visual);
            using var encoded = new MemoryStream();
            var coder = new PngBitmapEncoder();
            coder.Frames.Add(BitmapFrame.Create(bitmap));
            coder.Save(encoded);
            file.Write((byte)size); file.Write((byte)size); file.Write((ushort)0);
            file.Write((short)1); file.Write((short)32); file.Write((int)encoded.Length); file.Write(offset);
            long end = file.BaseStream.Position;
            file.BaseStream.Position = offset; file.Write(encoded.ToArray());
            file.BaseStream.Position = end;
            offset += (int)encoded.Length;
        }
    }
}
