using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;

namespace Astra.UI;

// The same paths are used in the title bar, keyboard-accessible buttons,
// compact rail and settings panels. All coordinates share a 24-unit grid.
public sealed class Glyph : FrameworkElement
{
    private static readonly Dictionary<string, string> Shapes = new()
    {
        ["Library"] = "M3,4 H10 V10 H3 Z M14,4 H21 V10 H14 Z M3,14 H10 V20 H3 Z M14,14 H21 V20 H14 Z",
        ["Wallpaper"] = "M4,4 H20 Q22,4 22,6 V16 Q22,18 20,18 H4 Q2,18 2,16 V6 Q2,4 4,4 Z M2,14 L7,9 13,15 16,12 22,17 M9,21 H15 M14,8 H14.3",
        ["Display"] = "M4,4 H20 Q22,4 22,6 V16 Q22,18 20,18 H4 Q2,18 2,16 V6 Q2,4 4,4 Z M12,18 V21 M8,21 H16",
        ["Export"] = "M12,3 V15 M7,10 L12,15 17,10 M3,15 V19 Q3,21 5,21 H19 Q21,21 21,19 V15",
        ["Import"] = "M4,14 V19 Q4,21 6,21 H18 Q20,21 20,19 V14 M7,8 L12,3 17,8 M12,3 V15",
        ["Add"] = "M12,4 V20 M4,12 H20",
        ["Search"] = "M3,10.5 A7.5,7.5 0 1 0 18,10.5 A7.5,7.5 0 1 0 3,10.5 M16,16 L21,21",
        ["Refresh"] = "M20,10 A8.2,8.2 0 1 0 19.5,15 M20,4 V10 H14",
        ["Reset"] = "M4,10 A8.2,8.2 0 1 1 4.5,15 M4,4 V10 H10",
        ["Settings"] = "M10,2 H14 L15,4.6 17.4,6 20.2,5.6 22.2,9 20.5,11.2 V13 L22.2,15 20.2,18.4 17.4,18 15,19.4 14,22 H10 L9,19.4 6.6,18 3.8,18.4 1.8,15 3.5,13 V11.2 L1.8,9 3.8,5.6 6.6,6 9,4.6 Z M8.6,12 A3.4,3.4 0 1 0 15.4,12 A3.4,3.4 0 1 0 8.6,12",
        ["Tune"] = "M3,7 H12 M17,7 H21 M3,17 H7 M12,17 H21 M12,7 A2.5,2.5 0 1 0 17,7 A2.5,2.5 0 1 0 12,7 M7,17 A2.5,2.5 0 1 0 12,17 A2.5,2.5 0 1 0 7,17",
        ["Info"] = "M2.4,12 A9.6,9.6 0 1 0 21.6,12 A9.6,9.6 0 1 0 2.4,12 M12,11 V16 M12,7.5 V7.8",
        ["Help"] = "M2.4,12 A9.6,9.6 0 1 0 21.6,12 A9.6,9.6 0 1 0 2.4,12 M9.2,9 C9.2,5.5 15,5 15,9 C15,11.8 12,11 12,13.7 M12,17 V17.2",
        ["Left"] = "M14.8,5.5 L8.3,12 14.8,18.5",
        ["Right"] = "M9.2,5.5 L15.7,12 9.2,18.5",
        ["Down"] = "M5.5,9.2 L12,15.7 18.5,9.2",
        ["Close"] = "M5,5 L19,19 M19,5 L5,19",
        ["Minimize"] = "M3,12 H21",
        ["Maximize"] = "M4,4 H20 V20 H4 Z",
        ["Restore"] = "M4,8 H16 V20 H4 Z M8,6 V4 H20 V16 H18",
        ["Play"] = "M6,3.5 Q6,2 7.5,3 L21,11 Q22.4,12 21,13 L7.5,21 Q6,22 6,20.5 Z",
        ["Pause"] = "M5,4 H10 V20 H5 Z M14,4 H19 V20 H14 Z",
        ["Stop"] = "M5,4 H19 Q20,4 20,5 V19 Q20,20 19,20 H5 Q4,20 4,19 V5 Q4,4 5,4 Z",
        ["Full"] = "M3,9 V4 H9 M15,4 H21 V9 M21,15 V20 H15 M9,20 H3 V15",
        ["ExitFull"] = "M3,9 H9 V3 M15,3 V9 H21 M21,15 H15 V21 M9,21 V15 H3",
        ["Window"] = "M4,4 H20 Q22,4 22,6 V18 Q22,20 20,20 H4 Q2,20 2,18 V6 Q2,4 4,4 Z M2,9 H22 M6,6.5 H6.2",
        ["Terminal"] = "M4,4 H20 Q22,4 22,6 V18 Q22,20 20,20 H4 Q2,20 2,18 V6 Q2,4 4,4 Z M6,9 L9,12 6,15 M12,15 H17",
        ["Camera"] = "M4,7 H7 L9,4 H15 L17,7 H20 Q22,7 22,9 V18 Q22,20 20,20 H4 Q2,20 2,18 V9 Q2,7 4,7 Z M8.2,13 A3.8,3.8 0 1 0 15.8,13 A3.8,3.8 0 1 0 8.2,13",
        ["Frame"] = "M3,9 V6 Q3,4 5,4 H9 M15,4 H19 Q21,4 21,6 V9 M21,15 V18 Q21,20 19,20 H15 M9,20 H5 Q3,20 3,18 V15 M8.6,12 A3.4,3.4 0 1 0 15.4,12 A3.4,3.4 0 1 0 8.6,12",
        ["Dots"] = "M4,12 V12.1 M12,12 V12.1 M20,12 V12.1",
        ["Folder"] = "M2,6 Q2,4 4,4 H9 L12,7 H20 Q22,7 22,9 V18 Q22,20 20,20 H4 Q2,20 2,18 Z M2,10 H22",
        ["Check"] = "M4,12 L9,17 20,6",
        ["Trash"] = "M3,6 H21 M9,5 V3 H15 V5 M6,7 L7,21 H17 L18,7 M10,10 V17 M14,10 V17",
        ["Open"] = "M13,4 H20 V11 M20,4 L10,14 M10,5 H6 Q4,5 4,7 V18 Q4,20 6,20 H17 Q19,20 19,18 V14",
        ["Alert"] = "M11,4 Q12,2 13,4 L22,19 Q22.8,21 21,21 H3 Q1.2,21 2,19 Z M12,9 V14 M12,17 V17.1",
        ["Keyboard"] = "M4,5 H20 Q22,5 22,7 V17 Q22,19 20,19 H4 Q2,19 2,17 V7 Q2,5 4,5 Z M6,9 H6.2 M10,9 H10.2 M14,9 H14.2 M18,9 H18.2 M6,12 H6.2 M10,12 H10.2 M14,12 H14.2 M18,12 H18.2 M8,15.5 H16",
        ["Zoom"] = "M3,10.5 A7.5,7.5 0 1 0 18,10.5 A7.5,7.5 0 1 0 3,10.5 M16,16 L21,21 M7.5,10.5 H13.5 M10.5,7.5 V13.5"
    };

    private static readonly Dictionary<string, Geometry> Cache = [];
    public static readonly DependencyProperty KindProperty = DependencyProperty.Register(nameof(Kind), typeof(string),
        typeof(Glyph), new FrameworkPropertyMetadata("Library", FrameworkPropertyMetadataOptions.AffectsRender));
    public string Kind { get => (string)GetValue(KindProperty); set => SetValue(KindProperty, value); }
    public Glyph() { Width = Height = 18; IsHitTestVisible = false; }
    public Glyph(string icon, double size = 18) : this() { Kind = icon; Width = Height = size; }
    protected override void OnRender(DrawingContext dc)
    {
        if (!Cache.TryGetValue(Kind, out var geometry))
        {
            geometry = Geometry.Parse(Shapes[Kind]);
            geometry.Freeze();
            Cache.Add(Kind, geometry);
        }
        var brush = TextElement.GetForeground(this);
        bool filled = Kind is "Play" or "Pause" or "Stop";
        var pen = new Pen(brush, Kind == "Dots" ? 3.3 : 1.7)
        {
            StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round, LineJoin = PenLineJoin.Round
        };
        dc.PushTransform(new ScaleTransform(ActualWidth / 24, ActualHeight / 24));
        dc.DrawGeometry(filled ? brush : null, filled ? null : pen, geometry);
        dc.Pop();
    }
}

public sealed class Mark : FrameworkElement
{
    private static readonly Geometry Arc = Geometry.Parse(
        "M3.9,18.7 A12.6,12.6 0 0 1 24.7,6.9 C19,8.2 8.3,14 3.9,18.7 Z " +
        "M7,25 A12.6,12.6 0 0 0 28.2,13.2 C23.3,17.8 14.7,22.8 7,25 Z");
    private static readonly Geometry Orbit = Geometry.Parse(
        "M0,24.2 C-1,21 10.2,13.6 19.8,9.8 C25.4,7.5 30.7,6.3 31.8,7.7 C32.4,9 29.2,12.1 25.6,14.5 " +
        "C29.8,10.7 30.3,9.7 29,9.6 C23.8,9.3 3.5,20.4 3,22.9 Q3,23.6 7.8,22.5 C5,23.9 1.6,25.3 0,24.2 Z");
    public static void Draw(DrawingContext dc, double size, bool tile)
    {
        if (tile) dc.DrawRoundedRectangle(new SolidColorBrush(Color.FromRgb(19, 20, 22)), null,
            new Rect(0, 0, size, size), size * .19, size * .19);
        double inset = tile ? size * .08 : 0;
        dc.PushTransform(new TranslateTransform(inset, inset));
        dc.PushTransform(new ScaleTransform((size - 2 * inset) / 32, (size - 2 * inset) / 32));
        dc.DrawGeometry(Brushes.White, null, Arc);
        dc.DrawGeometry(Brushes.White, null, Orbit);
        dc.Pop(); dc.Pop();
    }
    protected override void OnRender(DrawingContext dc) => Draw(dc, Math.Min(ActualWidth, ActualHeight), false);
}
