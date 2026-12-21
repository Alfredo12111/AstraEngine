using Astra.Data;
using Astra.Runtime;
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Astra.Tests;

internal static partial class Program
{
    private static async Task WindowFlow(MainWindow window, Func<string,Task> snapshot)
    {
        void Press(Button button)
        {
            Require(button.IsEnabled, "Unavailable action " + button.Name);
            button.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        }
        T Field<T>(string title) where T : FrameworkElement => window.Options.Children.OfType<T>()
            .Single(element => AutomationProperties.GetName(element) == title);
        static byte[] Pixels(BitmapSource source)
        {
            var converted = new FormatConvertedBitmap(source, PixelFormats.Bgr24, null, 0);
            byte[] pixels = new byte[converted.PixelWidth * converted.PixelHeight * 3];
            converted.CopyPixels(pixels, converted.PixelWidth * 3, 0);
            return pixels;
        }
        async Task Probe(string label)
        {
            var watch = Stopwatch.StartNew();
            var outcome = window.RenderPreview();
            int pumps = 0;
            while (!outcome.IsCompleted && watch.Elapsed < TimeSpan.FromSeconds(80))
            {
                await Task.Delay(25);
                ++pumps;
            }
            await outcome.WaitAsync(TimeSpan.FromSeconds(5));
            Require(window.StillHint.Text.StartsWith("Rendered preview") && window.Engine.Current == null,
                "No rendered proof for " + label + " / " + window.ToastMessage.Text);
            Require(!Directory.EnumerateFiles(store.Paths.Home, "preview-*.png").Any(), "Leaked render proof");
            Say($"{label} preview in {watch.ElapsedMilliseconds} ms with {pumps} dispatches");
        }
        window.Width = 1280; window.Height = 838;
        window.Go(Page.Library);
        window.Select(window.Scenes[1]);
        var site = window.Selection!;
        Require(window.Camera.SelectedIndex == 6, "Previous camera was not remembered");
        window.Camera.SelectedValue = "winter";
        await Wait(() => window.Camera.SelectedIndex == 0 && window.LoadedPlate, "Return to winter opening");
        Press(window.Customize);
        Field<Slider>("Snowfall").Value = 2.4;
        Field<Slider>("Fog density").Value = 1.45;
        Field<Slider>("Daylight").Value = .72;
        await Probe("Weather");
        await snapshot("custom");
        Require(site.Profile.Weather!.Snow == 2.4, "Widget did not apply snowfall");
        Press(window.ExportNav);
        Require(Field<Slider>("Scene time").Value == 32.5, "Preview and export times disconnected");
        Field<ComboBox>("Resolution").SelectedIndex = 2;
        await Probe("Print");
        var shown = Pixels((BitmapSource)window.Artwork.Source);
        Require(shown.Length == 1920 * 1080 * 3, "Resolution not applied to preview");
        var target = new ExportPlan
        {
            Path = Path.Combine(store.Paths.Home, "Same as preview.png"),
            Width = 1920, Height = 1080, Camera = "winter", Instant = 32.5
        };
        await window.Launch(Mode.Export, scene:site, export:target);
        await Wait(() => window.Engine.Current == null, "Export completion", 45);
        Require(File.Exists(target.Path), "Export missing " + window.ToastMessage.Text);
        using (var stream = File.OpenRead(target.Path))
        {
            var output = BitmapFrame.Create(stream, BitmapCreateOptions.PreservePixelFormat, BitmapCacheOption.OnLoad);
            Require(Pixels(output).SequenceEqual(shown), "Preview differed from exported pixels");
        }
        await snapshot("print");
        Press(window.CloseToast);
        Field<ComboBox>("Format").SelectedIndex = 1;
        await Probe("MP4");
        await snapshot("video");
        Press(window.WallpaperNav);
        await Probe("Wallpaper");
        Press(window.LibraryNav);
        var live = await window.Engine.Start(Hidden(site));
        await Wait(() => live.Active || live.Completion.IsCompleted, "Active viewer", 30);
        Require(live.Active && window.Transport.IsVisible, "No transport " + window.ToastMessage.Text);
        await window.Engine.Send("camera motherland");
        await Wait(() => window.Camera.SelectedIndex == 6 && window.LoadedPlate, "Mirrored camera");
        await snapshot("live");
        Press(window.Pause);
        await Wait(() => live.Paused && site.State == "Paused", "UI pause");
        window.Width = 860; window.Height = 576;
        await snapshot("minimum");
        Press(window.Pause);
        await Wait(() => !live.Paused, "UI resume");
        window.Select(window.Scenes[0]);
        Require(window.NowPlaying.Text.StartsWith("RT-64"), "Selection changed the active scene");
        Press(window.Stop);
        await Wait(() => window.Engine.Current == null && !window.Transport.IsVisible, "Close active viewer");
        Require(!Alive(live.Pid), "Stopped viewer still running");
        window.Width = 1280; window.Height = 838;
        window.Go(Page.Library);
        window.Select(window.Scenes[2]);
        await Wait(() => window.LoadedPlate && window.Selection?.Id == "crystal-cavern", "Select Selenite");
        var lake = window.Selection!;
        window.Camera.SelectedValue = "spring";
        await Wait(() => window.LoadedPlate && lake.Profile.Camera == "spring", "Spring view");
        Press(window.Customize);
        Field<Slider>("Flow speed").Value = .73;
        Field<Slider>("Caustic light").Value = 1.62;
        Field<Slider>("Refraction steps").Value = 8;
        Field<Slider>("Mist density").Value = .62;
        Field<ComboBox>("Palette").SelectedIndex = 1;
        Require(lake.Profile.Palette == "silver" && lake.Profile.Hydrology is
            { Flow: .73, Caustics: 1.62, Interfaces: 8, Mist: .62 }, "Cavern widgets did not update their profile");
        Require(!window.Options.Children.OfType<Slider>().Any(s => AutomationProperties.GetName(s) == "Snowfall"),
            "Cavern inherited winter controls");
        await Probe("Cavern");
        var silver = Pixels((BitmapSource)window.Artwork.Source);
        for (int i = 0; i < silver.Length; i += 3)
            Require(silver[i] == silver[i + 1] && silver[i] == silver[i + 2], "Unexpected hue in monochrome proof");
        await snapshot("silver");
        Press(window.LibraryNav);
        var example = Path.Combine(store.Paths.Examples, "Resonance.astra");
        Require(File.Exists(example), "Missing example " + example);
        await window.AddPackage(example);
        await Wait(() => window.Scenes.Count == 4 && window.LoadedPlate && window.Scenes.All(s => s.Thumbnail != null), "Package opened");
        Press(window.CloseToast);
        await snapshot("imported");
        var installed = window.Selection!;
        Require(installed.Id == "resonance", "Did not select new package");
        Press(window.Customize);
        Require(!window.Options.Children.OfType<Slider>().Any(s => AutomationProperties.GetName(s) == "Snowfall"),
            "Imported scene inherited winter controls");
        await Probe("Package");
        Press(window.LibraryNav);
        var extra = await window.Engine.Start(Hidden(installed));
        await Wait(() => extra.Active || extra.Completion.IsCompleted, "Imported viewer", 30);
        Require(extra.Active, "Imported scene failed");
        await window.StopCurrent();
        Press(window.Info);
        Press((Button)window.SheetActions.Children[0]);
        Require(Directory.Exists(installed.InstalledAt), "Removed without confirmation");
        Press((Button)window.SheetActions.Children[1]);
        await Wait(() => window.Ready && window.Scenes.Count == 3, "Remove imported scene");
        Require(!Directory.Exists(installed.InstalledAt) && File.Exists(example), "Removal changed source");
        Say("PASS visual workflow, pixel-exact preview, live controls, camera, package and removal");
    }
}
