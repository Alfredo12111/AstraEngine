using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using Astra.UI;

namespace Astra;

public partial class MainWindow
{
    private Button? panelApply;
    private sealed record Option<T>(string Text, T Value)
    {
        public override string ToString() => Text;
    }
    private static void Accessible(DependencyObject element, string label) => AutomationProperties.SetName(element, label);
    private TextBlock Label(string text, string? style = null)
    {
        var block = new TextBlock { Text = text };
        if (style != null) block.Style = (Style)FindResource(style);
        return block;
    }
    private Button ActionButton(string text, Action action, string? style = null, string? icon = null)
    {
        var b = new Button();
        if (style != null) b.Style = (Style)FindResource(style);
        Accessible(b, text);
        if (icon != null)
        {
            var content = new StackPanel { Orientation = Orientation.Horizontal };
            content.Children.Add(new Glyph(icon, 16));
            var caption = Label(text);
            caption.Margin = new Thickness(8, 0, 0, 0);
            content.Children.Add(caption);
            b.Content = content;
        }
        else b.Content = text;
        b.Click += (_, _) => action();
        return b;
    }
    private static void Place(Panel parent, UIElement element, double top = 0, double bottom = 0)
    {
        if (element is FrameworkElement node && (top != 0 || bottom != 0)) node.Margin = new Thickness(0, top, 0, bottom);
        parent.Children.Add(element);
    }
    private void Group(Panel panel, string title)
    {
        if (panel.Children.Count > 0)
            Place(panel, new Border { Height = 1, Background = Tone("Line") }, 8, 17);
        Place(panel, Label(title, "Group"), 0, 13);
    }
    private void Hint(Panel panel, string text) => Place(panel, Label(text, "Body"), 0, 14);
    private void FieldLabel(Panel panel, string caption)
    {
        var label = Label(caption);
        label.Foreground = Tone("Label");
        Place(panel, label, 0, 7);
    }
    private ComboBox Picker<T>(Panel panel, string title, IEnumerable<Option<T>> choices, T selectedValue, Action<T> apply)
    {
        FieldLabel(panel, title);
        var options = choices.ToArray();
        var box = new ComboBox { ItemsSource = options, DisplayMemberPath = "Text" };
        TextSearch.SetTextPath(box, "Text");
        box.SelectedIndex = Array.FindIndex(options, opt => EqualityComparer<T>.Default.Equals(opt.Value, selectedValue));
        if (box.SelectedIndex == -1) box.SelectedIndex = 0;
        Accessible(box, title);
        box.SelectionChanged += (_, _) => { if (box.SelectedItem is Option<T> item) apply(item.Value); };
        // Keep long panels scrollable without silently changing settings.
        box.PreviewMouseWheel += (_, e) =>
        {
            if (box.IsDropDownOpen || box.IsKeyboardFocused) return;
            e.Handled = true;
            panel.RaiseEvent(new MouseWheelEventArgs(e.MouseDevice, e.Timestamp, e.Delta) { RoutedEvent = MouseWheelEvent });
        };
        Place(panel, box, 0, 15);
        return box;
    }
    private ComboBox Pick(Panel panel, string title, Option<string>[] choices, string value, Action<string> apply) =>
        Picker(panel, title, choices, value, apply);

    private void Toggle(Panel panel, string title, bool enabled, Action<bool> changed)
    {
        var label = Label(title);
        label.TextWrapping = TextWrapping.Wrap;
        var control = new CheckBox { Content = label, IsChecked = enabled };
        Accessible(control, title);
        control.Click += (_, _) => changed(control.IsChecked == true);
        Place(panel, control, 0, 9);
    }
    private Slider Slide(Panel panel, string title, double value, double min, double max, double step, Action<double> apply,
        string ending = "", string? zero = null)
    {
        string Format(double n) => n == 0 && zero != null ? zero :
            n.ToString(step >= 1 ? "0" : step >= .1 ? "0.0" : "0.00", CultureInfo.CurrentCulture) + ending;
        var row = new DockPanel();
        var readout = Label(Format(value), "Fine");
        readout.Foreground = Tone("Label");
        DockPanel.SetDock(readout, Dock.Right);
        row.Children.Add(readout);
        row.Children.Add(Label(title));
        panel.Children.Add(row);
        var slider = new Slider { Minimum = min, Maximum = max, Value = Math.Clamp(value, min, max), TickFrequency = step,
            SmallChange = step, LargeChange = Math.Max(step, (max - min) / 10), IsSnapToTickEnabled = true };
        Accessible(slider, title);
        slider.ValueChanged += (_, _) =>
        {
            double number = Math.Round(slider.Value, 5);
            readout.Text = Format(number);
            apply(number);
        };
        Place(panel, slider, 3, 12);
        return slider;
    }

    private static Grid Columns(params double[] sizes)
    {
        var grid = new Grid();
        foreach (var size in sizes) grid.ColumnDefinitions.Add(new ColumnDefinition
        {
            Width = size > 0 ? new GridLength(size) : new GridLength(size == 0 ? 1 : -size, GridUnitType.Star)
        });
        return grid;
    }
    private static T At<T>(Grid grid, int column, T item) where T : UIElement
    {
        Grid.SetColumn(item, column); grid.Children.Add(item); return item;
    }

    private TextBox Number(string title, int value, Action<int> changed, int min = 64, int max = 8192)
    {
        var field = new TextBox { MaxLength = 6, Text = value.ToString(CultureInfo.InvariantCulture), ToolTip = title };
        Accessible(field, title);
        void Commit()
        {
            if (int.TryParse(field.Text, out int n) && n >= min && n <= max) value = n;
            else { field.Text = value.ToString(); Notify($"{title} must be between {min} and {max}.", true); }
            changed(value);
        }
        field.LostKeyboardFocus += (_, _) => Commit();
        field.KeyDown += (_, e) => { if (e.Key == Key.Enter) { Commit(); e.Handled = true; } };
        return field;
    }
    private void Pair(Panel panel, string title, string value)
    {
        var row = Columns(130, 0);
        var caption = At(row, 0, Label(title, "Body"));
        caption.VerticalAlignment = VerticalAlignment.Top;
        var detail = At(row, 1, Label(value));
        detail.TextWrapping = TextWrapping.Wrap;
        detail.VerticalAlignment = VerticalAlignment.Top;
        Place(panel, row, 0, 10);
    }
    private static readonly Option<string>[] Qualities =
    [
        new("Performance", "performance"), new("Quality", "quality"), new("Balanced · 2 samples", "wallpaper"),
        new("Fine detail", "fine")
    ];
    private static readonly Option<string>[] Densities =
    [
        new("Scene default", "original"), new("Large · 12 × 20 px", "large"), new("Regular · 9 × 15 px", "regular"),
        new("Small · 7 × 12 px", "fine"), new("Dense · 5 × 9 px", "dense")
    ];
    private static readonly Option<string>[] Policies =
    [
        new("Adaptive", "balanced"), new("Power saver", "strict"), new("Always animate", "always")
    ];
    private static readonly Option<(int Width, int Height)>[] Sizes =
    [
        new("1280 × 720", (1280,720)), new("1600 × 900", (1600,900)),
        new("1920 × 1080  ·  Full HD", (1920,1080)), new("2560 × 1440  ·  QHD", (2560,1440)),
        new("2560 × 1080  ·  Ultrawide", (2560,1080)), new("3440 × 1440  ·  Ultrawide", (3440,1440)),
        new("3840 × 2160  ·  4K", (3840,2160)), new("5120 × 1440  ·  Super ultrawide", (5120,1440))
    ];
}
