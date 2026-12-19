using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;

// Run from the repository root. Draw each size separately to keep 16px strokes legible.
internal static class MakeIcon
{
    static byte[] Draw(int size)
    {
        using (var image = new Bitmap(size, size, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(image))
        using (var cover = new GraphicsPath())
        using (var blue = new LinearGradientBrush(new Rectangle(0, 0, 16, 16),
            Color.FromArgb(46, 156, 255), Color.FromArgb(48, 64, 207), 65f))
        using (var mint = new SolidBrush(Color.FromArgb(109, 255, 204)))
        using (var pen = new Pen(Color.White, size <= 24 ? 1.65f : 1.35f))
        using (var stream = new MemoryStream())
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.ScaleTransform(size / 16f, size / 16f);
            cover.AddArc(1, 0, 6, 6, 180, 90);
            cover.AddArc(9, 0, 6, 6, 270, 90);
            cover.AddArc(9, 10, 6, 6, 0, 90);
            cover.AddArc(1, 10, 6, 6, 90, 90);
            cover.CloseFigure();
            g.FillPath(blue, cover);
            g.FillPolygon(mint, new PointF[] {
                new PointF(9,0), new PointF(12,0), new PointF(12,6),
                new PointF(10.5f,4.8f), new PointF(9,6)
            });
            pen.StartCap = pen.EndCap = LineCap.Round;
            g.DrawLine(pen, 4.5f, 5, 6.5f, 5);
            g.DrawLine(pen, 4.5f, 8, 11.5f, 8);
            g.DrawLine(pen, 4.5f, 11, 9, 11);
            image.Save(stream, ImageFormat.Png);
            return stream.ToArray();
        }
    }

    // .NET Framework Icon.ToBitmap expects DIB data for small 32-bit frames.
    static byte[] EncodeFrame(byte[] png, int size)
    {
        if (size == 256) return png;
        using (var input = new MemoryStream(png))
        using (var image = new Bitmap(input))
        using (var output = new MemoryStream())
        using (var writer = new BinaryWriter(output))
        {
            int stride = ((size + 31) / 32) * 4;
            byte[] mask = new byte[stride * size];
            writer.Write(40);
            writer.Write(size);
            writer.Write(2 * size);
            writer.Write((short)1);
            writer.Write((short)32);
            writer.Write(0);
            writer.Write(4 * size * size);
            writer.Write(new byte[16]);
            for (int y = 0; y < size; y++)
            {
                for (int x = 0; x < size; x++)
                {
                    var pixel = image.GetPixel(x, size - 1 - y);
                    writer.Write(pixel.ToArgb());
                    if (pixel.A == 0)
                        mask[y * stride + x / 8] |= (byte)(128 >> (x % 8));
                }
            }
            writer.Write(mask);
            return output.ToArray();
        }
    }

    static void Main()
    {
        int[] sizes = { 16, 20, 24, 32, 40, 48, 64, 128, 256 };
        var frames = sizes.Select(size => EncodeFrame(Draw(size), size)).ToArray();
        using (var writer = new BinaryWriter(File.Create("assets/QuickNote.ico")))
        {
            writer.Write((short)0);
            writer.Write((short)1);
            writer.Write((short)sizes.Length);
            int offset = 6 + 16 * sizes.Length;
            for (int i = 0; i < sizes.Length; i++)
            {
                writer.Write((byte)sizes[i]);
                writer.Write((byte)sizes[i]);
                writer.Write((short)0);
                writer.Write((short)1);
                writer.Write((short)32);
                writer.Write(frames[i].Length);
                writer.Write(offset);
                offset += frames[i].Length;
            }
            foreach (var frame in frames) writer.Write(frame);
        }
        File.WriteAllBytes("docs/icon.png", Draw(64));
    }
}
