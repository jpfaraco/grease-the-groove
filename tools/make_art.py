# Draws the watch menu icon (and the first-pass store art, now replaced by the AI-generated
# versions in store/art, see store/art/source for the originals and prompts).
# Draws the store icons, the banner and the watch menu icon from the same stick figure the app
# uses (src/c/figure.c, push-ups). Run: python3 tools/make_art.py  (needs Pillow)
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'store', 'art')
ORANGE = (255, 170, 0)
GRAY = (85, 85, 85)
BOLD = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
REG = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'

# hx, hy, nx, ny, ex, ey, wx, wy, px, py, kx, ky, fx, fy (same as figure.c)
MOVES = {
    'push-ups': ((86, 52, 76, 58, 76, 75, 76, 92, 46, 74, 30, 83, 12, 92),
                 (86, 74, 76, 81, 65, 86, 76, 92, 46, 84, 30, 88, 12, 92)),
    'squats': ((50, 15, 50, 26, 62, 30, 75, 30, 50, 55, 50, 75, 50, 95),
               (58, 33, 54, 43, 65, 46, 78, 46, 36, 67, 58, 70, 52, 95)),
}


def pose(move, t):
    a, b = MOVES[move]
    return [x + (y - x) * t for x, y in zip(a, b)]


def bounds(move, t):
    p = pose(move, t)
    xs, ys = p[0::2], p[1::2]
    r = 100 / 14
    return min(xs + [p[0] - r]) - 3, min(ys + [p[1] - r]) - 3, max(xs + [p[0] + r]) + 3, 98


def fit(rect, bb):
    """Returns a 100x100 pose box that puts the figure's bounds bb centered inside rect."""
    BX0, BY0, BX1, BY1 = bb
    rx, ry, rw, rh = rect
    k = min(rw / (BX1 - BX0), rh / (BY1 - BY0))
    w = 100 * k
    x0 = rx + (rw - (BX1 - BX0) * k) / 2 - BX0 * k
    y0 = ry + (rh - (BY1 - BY0) * k) / 2 - BY0 * k
    return (x0, y0, w, w)


def figure(d, rect, t, color=(255, 255, 255), head=ORANGE, floor=GRAY, scale=1.0, move='push-ups'):
    x0, y0, w, h = fit(rect, bounds(move, t))
    p = pose(move, t)
    pt = lambda x, y: (x0 + x * w / 100, y0 + y * h / 100)
    lw = max(2, round(w * 0.05 * scale))
    if floor:
        bb = bounds(move, t)
        d.line([pt(bb[0] - 4, 97), pt(bb[2] + 4, 97)], fill=floor, width=max(1, lw // 2))
    hx, hy, nx, ny, ex, ey, wx, wy, px, py, kx, ky, fx, fy = p
    for a, b in [((nx, ny), (px, py)), ((nx, ny), (ex, ey)), ((ex, ey), (wx, wy)),
                 ((px, py), (kx, ky)), ((kx, ky), (fx, fy))]:
        d.line([pt(*a), pt(*b)], fill=color, width=lw, joint='curve')
        for c in (a, b):
            cx, cy = pt(*c)
            d.ellipse([cx - lw / 2, cy - lw / 2, cx + lw / 2, cy + lw / 2], fill=color)
    r = w / 14 * scale
    cx, cy = pt(hx, hy)
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=head)


def icon(size):
    im = Image.new('RGB', (size, size), (0, 0, 0))
    d = ImageDraw.Draw(im)
    m = size * 0.1
    figure(d, (m, m, size - 2 * m, size - 2 * m), 0.6, scale=1.25, move='squats')
    return im


def menu_icon():
    # 25x25 pixel art of the store icon (push-up, white shirt, orange watch) drawn by hand:
    # a straight downscale of the illustration loses its outlines and turns into a white blob,
    # and the launcher drops soft edges. Pebble palette colors only, no antialiasing.
    bg, dark, white, light, orange = ((0, 0, 0, 255), (85, 85, 85, 255), (255, 255, 255, 255),
                                      (170, 170, 170, 255), (255, 85, 0, 255))
    im = Image.new('RGBA', (25, 25), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, 24, 24], radius=5, fill=bg)
    d.rectangle([1, 21, 23, 22], fill=dark)  # rug
    d.line([(2, 19), (9, 16)], fill=dark, width=2)  # legs
    d.point([(1, 20), (2, 20)], fill=light)  # shoes
    d.polygon([(8, 14), (16, 10), (18, 13), (10, 17)], fill=white)  # shirt
    d.rectangle([16, 11, 17, 14], fill=white)  # sleeve
    d.rectangle([16, 15, 17, 20], fill=light)  # forearm
    d.rectangle([16, 17, 17, 17], fill=orange)  # watch
    d.rectangle([18, 20, 19, 20], fill=light)  # hand
    d.rounded_rectangle([18, 6, 22, 10], radius=1, fill=light)  # face
    d.rectangle([18, 5, 22, 6], fill=dark)  # hair
    d.rectangle([17, 6, 17, 8], fill=dark)
    d.point([(17, 9), (17, 10)], fill=light)  # neck
    return im


def banner():
    W, H = 720, 320
    im = Image.new('RGB', (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    figure(d, (40, 70, 270, 180), 0.35)
    title = ImageFont.truetype(BOLD, 46)
    sub = ImageFont.truetype(REG, 22)
    d.text((340, 96), 'Grease the', font=title, fill=(255, 255, 255))
    d.text((340, 148), 'Groove', font=title, fill=ORANGE)
    d.text((342, 214), 'Small sets through the day.', font=sub, fill=(170, 170, 170))
    d.text((342, 244), 'Your Pebble picks the moment.', font=sub, fill=(170, 170, 170))
    return im


os.makedirs(OUT, exist_ok=True)
if '--store' in os.sys.argv:
    icon(144).save(os.path.join(OUT, 'icon-144.png'))
    icon(80).save(os.path.join(OUT, 'icon-80.png'))
    banner().save(os.path.join(OUT, 'banner-720x320.png'))
os.makedirs(os.path.join(ROOT, 'resources', 'images'), exist_ok=True)
menu_icon().save(os.path.join(ROOT, 'resources', 'images', 'menu_icon.png'))
print('ok')
