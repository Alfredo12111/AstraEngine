using System.IO.Compression;
using System.Buffers;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Astra.Data;

// The preview stores the grid, measured native masks and foreground bytes.
// No ray tracer, image classifier, font lookup or external media player runs
// in the gallery. Integer ink compositing matches engine/ascii/grid.cpp.
internal sealed class CellStream
{
    public int Width { get; }
    public int Height { get; }
    public int Frames { get; }
    public int Fps { get; }
    public int Columns { get; }
    public int Rows { get; }
    public int Pitch { get; }
    public int Line { get; }
    private readonly byte[] masks, cells;

    private CellStream(Stream input)
    {
        using var reader = new BinaryReader(input, Encoding.ASCII, true);
        Check.That(reader.ReadBytes(8).AsSpan().SequenceEqual("ASTRAPV1"u8), "Unknown preview format.");
        Width = reader.ReadInt32(); Height = reader.ReadInt32();
        Pitch = reader.ReadInt32(); Line = reader.ReadInt32();
        Columns = reader.ReadInt32(); Rows = reader.ReadInt32();
        Frames = reader.ReadInt32(); Fps = reader.ReadInt32();
        Check.Range(Width, 64, 4096); Check.Range(Height, 64, 2304);
        Check.Range(Pitch, 5, 64); Check.Range(Line, 9, 112);
        Check.Range(Frames, 1, 360); Check.Range(Fps, 1, 144);
        Check.That(Columns == Width / Pitch && Rows == Height / Line && Rows > 0 &&
            (long)Columns * Rows * Frames * 4 <= 64L * 1024 * 1024, "Invalid preview dimensions.");
        masks = new byte[95 * Pitch * Line];
        cells = new byte[Columns * Rows * Frames * 4];
        input.ReadExactly(masks);
        input.ReadExactly(cells);
        Check.That(input.ReadByte() == -1, "Unexpected preview data.");
        for (int i = 0; i < cells.Length; i += 4)
            if (cells[i] is < 32 or > 126)
                throw new InvalidDataException("Preview contains a non-printable character.");
    }
    public static CellStream Load(string path)
    {
        using var file = File.OpenRead(path);
        Check.That(file.Length <= 68L * 1024 * 1024, "The preview cache exceeds the size limit.");
        if (path.EndsWith(".acells", StringComparison.OrdinalIgnoreCase)) return new CellStream(file);
        using var inflate = new GZipStream(file, CompressionMode.Decompress);
        return new CellStream(inflate);
    }

    public void Copy(int frame, int[] dest)
    {
        if (frame < 0 || frame >= Frames || dest.Length < Width * Height) throw new ArgumentOutOfRangeException();
        int dx = (Width - Columns * Pitch) / 2;
        int dy = (Height - Rows * Line) / 2;
        int read = frame * Columns * Rows * 4;
        Array.Clear(dest, 0, Width * Height);
        for (int y = 0; y < Rows; y++)
        {
            int pos = (y * Line + dy) * Width + dx;
            for (int x = 0; x < Columns; ++x, read += 4, pos += Pitch)
            {
                int glyph = cells[read] - 32;
                if (glyph == 0) continue;
                int r = cells[read + 1], g = cells[read + 2], b = cells[read + 3];
                int mask = glyph * Pitch * Line;
                for (int j = 0, pixel = pos; j < Line; ++j, pixel += Width)
                {
                    if (r == g && g == b)
                    {
                        for (int i = 0; i < Pitch; ++i)
                            dest[pixel + i] = ((masks[mask++] * r + 127) / 255) * 0x10101;
                    }
                    else
                    {
                        for (int i = 0; i < Pitch; ++i)
                        {
                            int ink = masks[mask++];
                            dest[pixel + i] = ((ink * r + 127) / 255 << 16) |
                                ((ink * g + 127) / 255 << 8) | ((ink * b + 127) / 255);
                        }
                    }
                }
            }
        }
    }
    public BitmapSource Poster(bool thumbnail = false)
    {
        int w = Width, h = Height;
        bool reduce = thumbnail && w % 4 == 0 && h % 4 == 0 && w >= 1280;
        int[] pixels = reduce ? ArrayPool<int>.Shared.Rent(w * h) : new int[w * h];
        Copy(0, pixels);
        // Box filter the small shelf image once at load time. Keep a full
        // fidelity bitmap only for the inspected camera.
        if (reduce)
        {
            w /= 4; h /= 4;
            var small = new int[w * h];
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            {
                int rb = 0, g = 0;
                for (int dy = 0; dy < 4; ++dy) for (int dx = 0; dx < 4; ++dx)
                {
                    int color = pixels[(4 * y + dy) * Width + 4 * x + dx];
                    rb += color & 0xff00ff;
                    g += color & 0xff00;
                }
                small[y * w + x] = ((rb + 0x80008) >> 4 & 0xff00ff) | ((g + 0x800) >> 4 & 0xff00);
            }
            ArrayPool<int>.Shared.Return(pixels);
            pixels = small;
        }
        var bitmap = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, pixels, w * 4);
        bitmap.Freeze();
        return bitmap;
    }
    public static void Save(Visual visual, string path)
    {
        var element = (FrameworkElement)visual;
        element.UpdateLayout();
        int w = (int)Math.Ceiling(element.ActualWidth), h = (int)Math.Ceiling(element.ActualHeight);
        var target = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32);
        target.Render(visual);
        var encoder = new PngBitmapEncoder();
        encoder.Frames.Add(BitmapFrame.Create(target));
        using var f = File.Create(path);
        encoder.Save(f);
    }
}
