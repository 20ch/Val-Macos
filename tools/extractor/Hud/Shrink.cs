// Some pictures of the game only come in the size of a screen of 4K. Here they are made smaller, in the same kind of blocks (BC3).
static class Shrink {
    // Half the size, as many times as it takes. format: 1 BC1, 3 BC3
    public static (byte[] Data, int W, int H) To(byte[] data, int w, int h, int format, int largest) {
        var p = Open(data, w, h, format == 3);
        while (Math.Max(w, h) > largest) {
            int nw = Math.Max(1, w / 2), nh = Math.Max(1, h / 2);
            var q = new byte[nw * nh * 4];
            Parallel.For(0, nh, y => {
                for (var x = 0; x < nw; x++) {
                    int r = 0, g = 0, b = 0, a = 0;
                    for (var k = 0; k < 4; k++) {
                        var at = (Math.Min(h - 1, y * 2 + k / 2) * w + Math.Min(w - 1, x * 2 + k % 2)) * 4;
                        r += p[at] * p[at + 3];
                        g += p[at + 1] * p[at + 3];
                        b += p[at + 2] * p[at + 3];
                        a += p[at + 3];
                    }
                    var to = (y * nw + x) * 4;
                    if (a > 0) (q[to], q[to + 1], q[to + 2]) = ((byte)((r + a / 2) / a), (byte)((g + a / 2) / a), (byte)((b + a / 2) / a));
                    q[to + 3] = (byte)((a + 2) / 4);
                }
            });
            (p, w, h) = (q, nw, nh);
        }
        return (Close(p, w, h), w, h);
    }

    static (int R, int G, int B) Color(int c) => ((c >> 11 & 31) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31);

    static byte[] Open(byte[] d, int w, int h, bool hasAlpha) {
        var p = new byte[w * h * 4];
        int across = (w + 3) / 4, size = hasAlpha ? 16 : 8;
        Parallel.For(0, (h + 3) / 4, by => {
            Span<int> alphas = stackalloc int[8];
            Span<(int R, int G, int B)> colors = stackalloc (int, int, int)[4];
            for (var bx = 0; bx < across; bx++) {
                var at = (by * across + bx) * size;
                var bits = 0ul;
                if (hasAlpha) {
                    int a0 = d[at], a1 = d[at + 1];
                    (alphas[0], alphas[1]) = (a0, a1);
                    for (var k = 1; k < 7; k++) alphas[k + 1] = a0 > a1 ? ((7 - k) * a0 + k * a1) / 7 : k < 5 ? ((5 - k) * a0 + k * a1) / 5 : k == 5 ? 0 : 255;
                    for (var k = 0; k < 6; k++) bits |= (ulong)d[at + 2 + k] << 8 * k;
                    at += 8;
                }
                int c0 = d[at] | d[at + 1] << 8, c1 = d[at + 2] | d[at + 3] << 8;
                var (x, y) = (Color(c0), Color(c1));
                var thirds = hasAlpha || c0 > c1;
                (colors[0], colors[1]) = (x, y);
                colors[2] = thirds ? ((2 * x.R + y.R) / 3, (2 * x.G + y.G) / 3, (2 * x.B + y.B) / 3) : ((x.R + y.R) / 2, (x.G + y.G) / 2, (x.B + y.B) / 2);
                colors[3] = thirds ? ((x.R + 2 * y.R) / 3, (x.G + 2 * y.G) / 3, (x.B + 2 * y.B) / 3) : (0, 0, 0);
                var which = BitConverter.ToUInt32(d, at + 4);
                for (var k = 0; k < 16; k++) {
                    int px = bx * 4 + k % 4, py = by * 4 + k / 4, c = (int)(which >> 2 * k & 3);
                    if (px >= w || py >= h) continue;
                    var to = (py * w + px) * 4;
                    (p[to], p[to + 1], p[to + 2]) = ((byte)colors[c].R, (byte)colors[c].G, (byte)colors[c].B);
                    p[to + 3] = hasAlpha ? (byte)alphas[(int)(bits >> 3 * k & 7)] : !thirds && c == 3 ? (byte)0 : (byte)255;
                }
            }
        });
        return p;
    }

    // Each block between its two most different colors, along the side of it that changes the most.
    static byte[] Close(byte[] p, int w, int h) {
        int across = (w + 3) / 4, down = (h + 3) / 4;
        var d = new byte[across * down * 16];
        Parallel.For(0, down, by => {
            Span<int> v = stackalloc int[64];
            for (var bx = 0; bx < across; bx++) {
                for (var k = 0; k < 16; k++) {
                    var from = (Math.Min(h - 1, by * 4 + k / 4) * w + Math.Min(w - 1, bx * 4 + k % 4)) * 4;
                    for (var c = 0; c < 4; c++) v[k * 4 + c] = p[from + c];
                }
                var at = (by * across + bx) * 16;
                int a0 = 0, a1 = 255;
                for (var k = 0; k < 16; k++) (a0, a1) = (Math.Max(a0, v[k * 4 + 3]), Math.Min(a1, v[k * 4 + 3]));
                (d[at], d[at + 1]) = ((byte)a0, (byte)a1);
                var bits = 0ul;
                if (a0 > a1)
                    for (var k = 0; k < 16; k++) {
                        var step = ((a0 - v[k * 4 + 3]) * 7 + (a0 - a1) / 2) / (a0 - a1);  // 0: the first; 7: the last
                        bits |= (ulong)(step == 0 ? 0 : step == 7 ? 1 : step + 1) << 3 * k;
                    }
                for (var k = 0; k < 6; k++) d[at + 2 + k] = (byte)(bits >> 8 * k);
                // the direction the colors spread in
                float mr = 0, mg = 0, mb = 0, n = 0;
                for (var k = 0; k < 16; k++)
                    if (v[k * 4 + 3] > 0) (mr, mg, mb, n) = (mr + v[k * 4], mg + v[k * 4 + 1], mb + v[k * 4 + 2], n + 1);
                int c0 = 0, c1 = 0;
                var which = 0u;
                if (n > 0) {
                    (mr, mg, mb) = (mr / n, mg / n, mb / n);
                    float rr = 0, rg = 0, rb = 0, gg = 0, gb = 0, bb = 0;
                    for (var k = 0; k < 16; k++) {
                        if (v[k * 4 + 3] == 0) continue;
                        float r = v[k * 4] - mr, g = v[k * 4 + 1] - mg, b = v[k * 4 + 2] - mb;
                        (rr, rg, rb, gg, gb, bb) = (rr + r * r, rg + r * g, rb + r * b, gg + g * g, gb + g * b, bb + b * b);
                    }
                    float x = 1, y = 1, z = 1;
                    for (var turn = 0; turn < 6; turn++) {
                        float nx = rr * x + rg * y + rb * z, ny = rg * x + gg * y + gb * z, nz = rb * x + gb * y + bb * z, big = Math.Max(Math.Abs(nx), Math.Max(Math.Abs(ny), Math.Abs(nz)));
                        if (big < 1e-3f) break;
                        (x, y, z) = (nx / big, ny / big, nz / big);
                    }
                    float size = x * x + y * y + z * z, low = float.MaxValue, high = float.MinValue;
                    for (var k = 0; k < 16; k++) {
                        if (v[k * 4 + 3] == 0) continue;
                        var t = ((v[k * 4] - mr) * x + (v[k * 4 + 1] - mg) * y + (v[k * 4 + 2] - mb) * z) / size;
                        (low, high) = (Math.Min(low, t), Math.Max(high, t));
                    }
                    int Pack(float t) => (int)Math.Clamp((mr + t * x) * 31 / 255 + .5f, 0, 31) << 11 | (int)Math.Clamp((mg + t * y) * 63 / 255 + .5f, 0, 63) << 5 | (int)Math.Clamp((mb + t * z) * 31 / 255 + .5f, 0, 31);
                    (c0, c1) = (Pack(high), Pack(low));
                    if (c0 < c1) (c0, c1) = (c1, c0);
                    var (e, f) = (Color(c0), Color(c1));
                    for (var k = 0; k < 16; k++) {
                        int best = 0, least = int.MaxValue;
                        for (var c = 0; c < 4; c++) {
                            var (r, g, b) = c switch { 0 => e, 1 => f, 2 => ((2 * e.R + f.R) / 3, (2 * e.G + f.G) / 3, (2 * e.B + f.B) / 3), _ => ((e.R + 2 * f.R) / 3, (e.G + 2 * f.G) / 3, (e.B + 2 * f.B) / 3) };
                            int far = (r - v[k * 4]) * (r - v[k * 4]) + (g - v[k * 4 + 1]) * (g - v[k * 4 + 1]) + (b - v[k * 4 + 2]) * (b - v[k * 4 + 2]);
                            if (far < least) (least, best) = (far, c);
                        }
                        which |= (uint)best << 2 * k;
                    }
                }
                (d[at + 8], d[at + 9], d[at + 10], d[at + 11]) = ((byte)c0, (byte)(c0 >> 8), (byte)c1, (byte)(c1 >> 8));
                BitConverter.TryWriteBytes(d.AsSpan(at + 12), which);
            }
        });
        return d;
    }
}
