"""Renders duolume.ico and PNGs from the vector geometry in duolume-icon.svg. Usage: python make_icon.py"""
import os
from PIL import Image, ImageDraw
here = os.path.dirname(os.path.abspath(__file__))
def draw(n, S=8):
    k = n * S / 256.0; im = Image.new("RGBA", (n * S, n * S), (0, 0, 0, 0))
    small = n <= 32; o = 0 if small else 8; r = 52 if small else 56
    g = Image.new("RGBA", im.size); gd = ImageDraw.Draw(g)
    for y in range(g.height):
        t = y / g.height; gd.line([(0, y), (g.width, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip((20, 135, 126), (10, 86, 80))) + (255,))
    m = Image.new("L", im.size, 0); ImageDraw.Draw(m).rounded_rectangle([o * k, o * k, (256 - o) * k - 1, (256 - o) * k - 1], r * k, fill=255)
    im.paste(g, (0, 0), m); d = ImageDraw.Draw(im)
    x0, y0, x1, y1, gap = (40, 46, 216, 210, 8) if small else (54, 56, 202, 200, 3)
    def pane(a, b, left, col):
        R = 30 * k; i = 7 * k
        d.rounded_rectangle([a * k, y0 * k, b * k, y1 * k], R, fill=col)
        e = (b - 40) if left else a
        d.rounded_rectangle([e * k, y0 * k, (e + 40) * k, y1 * k], i, fill=col)
    pane(x0, 128 - gap, True, (244, 250, 248, 255)); pane(128 + gap, x1, False, (169, 221, 213, 255))
    q = 46 if small else 39; d.ellipse([(128 - q) * k, (128 - q) * k, (128 + q) * k, (128 + q) * k], fill=(255, 198, 92, 255))
    return im.resize((n, n), Image.LANCZOS)
sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
ims = [draw(n) for n in sizes]
ims[-1].save(os.path.join(here, "duolume.ico"), sizes=[(n, n) for n in sizes], append_images=ims[:-1])
ims[-1].save(os.path.join(here, "duolume-256.png")); draw(512, 4).save(os.path.join(here, "duolume-512.png"))
