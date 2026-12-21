using System.Windows;
using System.Windows.Controls;
namespace Astra.UI;
public sealed class FilmAspect : Decorator
{
    protected override Size MeasureOverride(Size available)
    {
        double width = double.IsInfinity(available.Width) ? 218 : available.Width;
        var size = new Size(width, width * 9 / 16);
        Child?.Measure(size);
        return size;
    }
}
