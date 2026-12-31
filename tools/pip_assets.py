#!/usr/bin/env python3
"""CPA_own v5.2 — bake the PiP artwork.

Everything the HUD picture is made of is drawn here, once, with real tools: the glyphs by FreeType from Inter (hinted, tabular
digits), the car and every shape by cairo with curves and gradients, the glows by a Gaussian blur. The plugin only composites
what this writes, so the car unit does no curve or font work at all, and the simulator blits the very same atlas.

    pip_assets.py <scale> <out-dir>      scale 1 = the car (277 x 160), 3 = the preview

Writes atlas_<s>x.png (alpha masks and glyphs), car_<s>x.png (RGBA), index_<s>x.json, and with scale 1 also src/pipart.h.
Fonts: Inter, (c) The Inter Project Authors; Pretendard, (c) Kil Hyung-jin; both SIL Open Font License 1.1.
"""
import json, math, os, sys
import cairocffi as cairo
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

S = int(sys.argv[1]) if len(sys.argv) > 1 else 1
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
W, H = 277, 160
INTER = '/usr/share/fonts/opentype/inter/'
PRET = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'art', 'fonts', 'Pretendard-SemiBold.otf')
KO = ''.join(sorted(set('도착다음구간단속남은거리분후진전방주차정차시간km일월화수목금토')))

# ---- layout shared with pipdraw.h (1x units) -----------------------------------------------------------------------------------
CAR_CX, CAR_CY, CAR_W, CAR_H = 170, 80, 36, 72
SEG_RX0, SEG_RY0, SEG_STEP, SEG_THICK = 25.0, 17.5, 8.0, 6.0
SEG_A0, SEG_A1, SEG_GAP = 25.0, 155.0, 2.6          # degrees; four sectors between A0 and A1
REAR_CY = CAR_CY + 0.30 * CAR_H
FRONT_CY = CAR_CY - 0.30 * CAR_H

masks = {}     # name -> (L image, ox, oy)  ox/oy: top-left relative to the anchor, in pixels at this scale
fonts = {}

def surface(w, h):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, int(math.ceil(w)), int(math.ceil(h)))
    c = cairo.Context(s)
    c.set_antialias(cairo.ANTIALIAS_BEST)
    return s, c

def to_alpha(s):
    a = np.frombuffer(s.get_data(), np.uint8).reshape(s.get_height(), s.get_stride() // 4, 4)[:, :s.get_width(), 3]
    return Image.fromarray(a.copy(), 'L')

def to_rgba(s):
    b = np.frombuffer(s.get_data(), np.uint8).reshape(s.get_height(), s.get_stride() // 4, 4)[:, :s.get_width(), :].copy()
    a = b[:, :, 3:4].astype(np.float32)
    rgb = np.where(a > 0, b[:, :, [2, 1, 0]].astype(np.float32) * 255.0 / np.maximum(a, 1), 0)   # un-premultiply
    return Image.fromarray(np.concatenate([np.clip(rgb, 0, 255), a], 2).astype(np.uint8), 'RGBA')

def trim(img, ox, oy):
    bb = img.getbbox()
    if not bb:
        return Image.new('L', (1, 1)), ox, oy
    return img.crop(bb), ox + bb[0], oy + bb[1]

def glow_of(img, radius):
    pad = int(radius * 3) + 2
    big = Image.new('L', (img.width + 2 * pad, img.height + 2 * pad))
    big.paste(img, (pad, pad))
    g = big.filter(ImageFilter.GaussianBlur(radius))
    return g, pad

def add_mask(name, img, ox, oy, glow=0.0):
    img, ox, oy = trim(img, ox, oy)
    masks[name] = (img, ox, oy)
    if glow:
        g, pad = glow_of(img, glow * S)
        g, gx, gy = trim(g, ox - pad, oy - pad)
        masks[name + '_g'] = (g, gx, gy)

# ---- glyphs ---------------------------------------------------------------------------------------------------------------------
BIG = '0123456789:.-PRNDMS'
ALL = '0123456789:.-/ ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
# v5.3: the song line (the iPhone's title and artist): every printable ASCII, Latin-1 letters, a few marks, and the 2,350 Hangul
# syllables of KS X 1001 (what nearly every Korean title is written in; a syllable outside it is drawn as a gap) - Pretendard only
def _ksx1001():
    out = []
    for hi in range(0xB0, 0xC9):
        for lo in range(0xA1, 0xFF):
            try:
                out.append(bytes([hi, lo]).decode('euc-kr'))
            except UnicodeDecodeError:
                pass
    return ''.join(out)
SONG = ''.join(chr(c) for c in range(0x20, 0x7f)) + ''.join(chr(c) for c in range(0xc0, 0x100)) + '·…‘’“”–—♪' + _ksx1001()
FONT_SPEC = [   # name, file, px at 1x, charset
    ('xl',  'InterDisplay-SemiBold.otf', 58, BIG),
    ('m',   'InterDisplay-SemiBold.otf', 30, ALL),
    ('mt',  'InterDisplay-SemiBold.otf', 23, '0123456789.'),   # 2026-12-31 (상허니 15:09): AR, the distance to the turn: 80 % of 'm'
    ('s',   'Inter-SemiBold.otf',        20, ALL),
    ('sd',  'Inter-SemiBold.otf',        18, ALL),   # v2.4: the date and the clock, 90 % of 's' (the owner)
    ('sn',  'Inter-SemiBold.otf',        16, ALL),   # v2.5: the distance to the turn, 80 % of 's' (the owner)
    ('xs',  'Inter-SemiBold.otf',        14, ALL),
    ('xxs', 'Inter-Bold.otf',            12, ALL),
    ('song', None,                       16, SONG),   # v4.3: the road and the neighbourhood too, 16 px (the owner, 2026-12-23); 15 before
    # v5.5: the parked screen's title, twice the size (the owner, 2026-12-21). Every syllable at the car's 1x; the 3x previews get
    # ASCII only (the simulator runs the 1x engine), so the 3x header stays small
    # v2.3: songl (30 px, the old parked title) dropped: nothing draws it any more; 'songs' 12 px, the driving screen's artist
    ('songs', None,                      12, SONG),
    # v6.0: the guidance screen's song, 130 % of 'song' (the owner, 2026-12-21)
    ('songm', None,                      18, SONG),   # v4.3: the song's title 18 px (the owner, 2026-12-23); 20 before
    # v4.3: the gear, as large as its place allows: three sizes (the badges below)
    ('ga', 'Inter-SemiBold.otf',         25, 'PRND0123456789-'),
    ('bye', 'Inter-SemiBold.otf',        62, 'Bye'),          # v5.0: the good-bye when the engine is switched off
]
def bake_fonts():
    for name, file, px, chars in FONT_SPEC:
        if name in ('songs', 'songm') and S != 1:
            chars = ''.join(chr(c) for c in range(0x20, 0x7f)) + '…♪·'
        f = ImageFont.truetype(INTER + file if file else PRET, round(px * S))
        asc, desc = f.getmetrics()
        cap = f.getbbox('H')[3] - f.getbbox('H')[1]
        table = {}
        fko = ImageFont.truetype(PRET, round(px * S)) if name in ('s', 'sd', 'sn', 'xs', 'xxs', 'm') else None
        if fko:
            chars = chars + ''.join(c for c in KO if ord(c) > 0x3000)
        for ch in chars:
            f_ = fko if (fko and ord(ch) > 0x3000) else f
            feat = ['tnum'] if (ch.isdigit() or ch in ':.-') and file else None
            adv = f_.getlength(ch, features=feat)
            if ch == ' ':
                table[ch] = {'adv': adv, 'm': None}
                continue
            x0, y0, x1, y1 = f_.getbbox(ch, features=feat)
            img = Image.new('L', (x1 - x0 + 4, y1 - y0 + 4))
            ImageDraw.Draw(img).text((-x0 + 2, -y0 + 2 + (asc - f_.getmetrics()[0])), ch, font=f_, fill=255, features=feat)
            y0 -= asc - f_.getmetrics()[0]
            mname = 'g_%s_%x' % (name, ord(ch))
            add_mask(mname, img, x0 - 2, y0 - 2 - asc)          # offset from the pen on the baseline
            table[ch] = {'adv': adv, 'm': mname}
        fonts[name] = {'cap': cap, 'asc': asc, 'desc': desc, 'glyphs': table}

# ---- the car, from above, nose up ------------------------------------------------------------------------------------------------
def catmull(pts, n=10):
    out = []
    for i in range(len(pts)):
        p0, p1, p2, p3 = pts[i - 1], pts[i], pts[(i + 1) % len(pts)], pts[(i + 2) % len(pts)]
        for k in range(n):
            t = k / n
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2 +
                                    (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3) for j in range(2)))
    return out

def bake_car():
    k = CAR_W * S / 100.0                           # the drawing is 100 x 200 units
    pad = 14 * S
    cw, ch = CAR_W * S + 2 * pad, CAR_H * S + 2 * pad
    s, c = surface(cw, ch)
    c.translate(pad, pad)
    c.scale(k, k)
    right = [(50, 2), (74, 5), (89, 15), (94, 34), (95, 56), (93, 78), (93, 112), (95, 146), (93, 176), (84, 193), (66, 198), (50, 199)]
    body = right + [(100 - x, y) for (x, y) in reversed(right[1:-1])]
    outline = catmull(body, 8)

    def path(pts):
        c.move_to(*pts[0])
        for p in pts[1:]:
            c.line_to(*p)
        c.close_path()

    # wheels, under the body
    c.set_source_rgba(0.50, 0.53, 0.57, 1)
    for (x, y) in [(-3, 26), (89, 26), (-3, 140), (89, 140)]:
        rr(c, x, y, 14, 34, 5); c.fill()
    # mirrors
    c.set_source_rgba(0.78, 0.81, 0.85, 1)
    for x in (-7, 93):
        c.save(); c.translate(x + 7, 76); c.scale(1.0, 0.62); c.arc(0, 0, 8, 0, 2 * math.pi); c.restore(); c.fill()
    # body: a cool metallic white, darker at the shoulders
    path(outline)
    g = cairo.LinearGradient(0, 0, 100, 0)
    g.add_color_stop_rgb(0.00, 0.62, 0.66, 0.71)
    g.add_color_stop_rgb(0.18, 0.86, 0.89, 0.92)
    g.add_color_stop_rgb(0.50, 0.98, 0.99, 1.00)
    g.add_color_stop_rgb(0.82, 0.86, 0.89, 0.92)
    g.add_color_stop_rgb(1.00, 0.62, 0.66, 0.71)
    c.set_source(g); c.fill_preserve()
    c.set_source_rgba(1, 1, 1, 0.95); c.set_line_width(1.6); c.stroke()
    # bonnet creases
    c.set_source_rgba(0.55, 0.60, 0.66, 0.55); c.set_line_width(1.2)
    for x0, x1 in ((34, 30), (66, 70)):
        c.move_to(x0, 12); c.curve_to(x0 - 1, 24, x1, 38, x1, 52); c.stroke()
    # glass: windscreen, roof edge, rear window, side windows — a cool cyan, the way the reference tints them
    glass = cairo.LinearGradient(0, 54, 0, 168)
    glass.add_color_stop_rgba(0.0, 0.42, 0.80, 0.96, 0.95)
    glass.add_color_stop_rgba(1.0, 0.22, 0.56, 0.78, 0.95)
    c.set_source(glass)
    c.move_to(22, 58); c.curve_to(36, 52, 64, 52, 78, 58); c.line_to(86, 84); c.curve_to(64, 80, 36, 80, 14, 84); c.close_path(); c.fill()
    c.move_to(18, 148); c.curve_to(38, 152, 62, 152, 82, 148); c.line_to(76, 166); c.curve_to(60, 170, 40, 170, 24, 166); c.close_path(); c.fill()
    for x0, x1 in ((11, 15), (89, 85)):
        c.move_to(x0, 88); c.line_to(x1, 90); c.line_to(x1, 142); c.line_to(x0, 144); c.close_path(); c.fill()
    # roof panel
    roof = cairo.LinearGradient(0, 0, 100, 0)
    roof.add_color_stop_rgb(0.0, 0.80, 0.84, 0.88); roof.add_color_stop_rgb(0.5, 0.97, 0.98, 1.0); roof.add_color_stop_rgb(1.0, 0.80, 0.84, 0.88)
    c.set_source(roof); rr(c, 20, 88, 60, 56, 10); c.fill()
    c.set_source_rgba(0.60, 0.65, 0.70, 0.6); c.set_line_width(1.0); rr(c, 20, 88, 60, 56, 10); c.stroke()
    # lights: headlights a white-cyan sweep, tail lights red
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_source_rgba(0.85, 0.97, 1.0, 1); c.set_line_width(3.2)
    for sx in (1, -1):
        c.save(); c.translate(50, 0); c.scale(sx, 1)
        c.move_to(16, 9); c.curve_to(26, 7, 34, 9, 40, 12); c.stroke(); c.restore()
    c.set_source_rgba(1.0, 0.24, 0.20, 1); c.set_line_width(3.4)
    for sx in (1, -1):
        c.save(); c.translate(50, 0); c.scale(sx, 1)
        c.move_to(18, 192); c.curve_to(28, 195, 36, 195, 42, 194); c.stroke(); c.restore()
    s.flush()
    car = to_rgba(s)
    # a soft cool halo behind it, so it reads off the windscreen
    a = car.split()[3]
    halo, hp = glow_of(a, 3.2 * S)
    halo = halo.point(lambda v: int(v * 0.42))
    base = Image.new('RGBA', halo.size, (150, 215, 245, 0))
    base.putalpha(halo)
    base.alpha_composite(car, (hp, hp))
    ox = CAR_CX * S - cw / 2 - hp
    oy = CAR_CY * S - ch / 2 - hp
    bb = base.getbbox()
    base = base.crop(bb)
    return base, int(round(ox + bb[0])), int(round(oy + bb[1]))

def rr(c, x, y, w, h, r):
    c.new_sub_path()
    c.arc(x + w - r, y + r, r, -math.pi / 2, 0)
    c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi)
    c.arc(x + r, y + r, r, math.pi, 1.5 * math.pi)
    c.close_path()

# ---- the parking sensors: four sectors x four distance bands, behind and ahead -----------------------------------------------------
def bake_segments():
    span = (SEG_A1 - SEG_A0) / 4.0
    for side, cy, sign in (('r', REAR_CY, 1), ('f', FRONT_CY, -1)):
        for k in range(4):                                  # k 0..3 left to right, as the car sees it
            a0 = SEG_A1 - (k + 1) * span + SEG_GAP / 2
            a1 = SEG_A1 - k * span - SEG_GAP / 2
            for lvl in range(4):                            # 0 nearest the car .. 3 furthest
                rin_x = SEG_RX0 + lvl * SEG_STEP; rin_y = SEG_RY0 + lvl * SEG_STEP
                rout_x = rin_x + SEG_THICK; rout_y = rin_y + SEG_THICK
                s, c = surface(W * S, H * S)
                c.scale(S, S)
                pts = []
                for i in range(25):
                    t = math.radians(a0 + (a1 - a0) * i / 24)
                    pts.append((CAR_CX + rout_x * math.cos(t), cy + sign * rout_y * math.sin(t)))
                for i in range(25):
                    t = math.radians(a1 - (a1 - a0) * i / 24)
                    pts.append((CAR_CX + rin_x * math.cos(t), cy + sign * rin_y * math.sin(t)))
                c.move_to(*pts[0])
                for p in pts[1:]:
                    c.line_to(*p)
                c.close_path()
                c.set_source_rgba(1, 1, 1, 1); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_line_width(1.2)
                c.fill_preserve(); c.stroke()
                s.flush()
                add_mask('seg_%s%d%d' % (side, k, lvl), to_alpha(s), 0, 0, glow=2.4)

# ---- arrows ---------------------------------------------------------------------------------------------------------------------------
# drawn in a 100 x 100 box: a round-cornered shaft and a crisp head, the shape BMW's own guidance uses
def arrow_paths(kind):
    """returns (shaft polyline, head tip, head direction in degrees, optional dim branch)"""
    if kind == 'straight':  return [(50, 96), (50, 30)], (50, 6), -90, None
    if kind == 'right':     return [(34, 96), (34, 54), ('q', 34, 34, 54, 34), (66, 34)], (94, 34), 0, None
    if kind == 'left':      return [(66, 96), (66, 54), ('q', 66, 34, 46, 34), (34, 34)], (6, 34), 180, None
    if kind == 'slight_r':  return [(40, 96), (40, 60), ('q', 40, 46, 52, 36), (64, 26)], (82, 10), -45, None
    if kind == 'slight_l':  return [(60, 96), (60, 60), ('q', 60, 46, 48, 36), (36, 26)], (18, 10), -135, None
    if kind == 'sharp_r':   return [(30, 96), (30, 30), ('q', 30, 14, 46, 26), (62, 46)], (80, 66), 45, None
    if kind == 'sharp_l':   return [(70, 96), (70, 30), ('q', 70, 14, 54, 26), (38, 46)], (20, 66), 135, None
    if kind == 'uturn':     return [(66, 96), (66, 40), ('q', 66, 14, 46, 14), ('q', 28, 14, 28, 40), (28, 58)], (28, 86), 90, None
    if kind == 'fork_r':    return [(50, 96), (50, 66), ('q', 50, 52, 62, 42), (70, 34)], (86, 18), -45, [(50, 66), ('q', 50, 52, 38, 42), (28, 32)]
    if kind == 'exit_r':    return [(42, 96), (42, 64), ('q', 42, 50, 54, 42), (66, 34)], (84, 20), -38, [(42, 64), (42, 12)]
    # v5.8 (the owner: "화살표 모양이 티맵과 다른 거"): the Korean navigation's own kinds, drawn in this file's style
    if kind == 'fork_l':    return [(50, 96), (50, 66), ('q', 50, 52, 38, 42), (30, 34)], (14, 18), -135, [(50, 66), ('q', 50, 52, 62, 42), (72, 32)]
    if kind == 'exit_l':    return [(58, 96), (58, 64), ('q', 58, 50, 46, 42), (34, 34)], (16, 20), -142, [(58, 64), (58, 12)]
    # v5.8b (the owner's photo, 11:39: TMAP's 분기점 = "move over a little, then straight on"): up, a short jog aside, up again
    if kind == 'keep_l':    return [(64, 96), (64, 80), (38, 58), (38, 36)], (38, 2), -90, None
    if kind == 'keep_r':    return [(36, 96), (36, 80), (62, 58), (62, 36)], (62, 2), -90, None
    if kind == 'round_r':   return 'round', 0, 0, 'r'
    if kind == 'round_l':   return 'round', 0, 0, 'l'
    if kind == 'round_s':   return 'round', 0, 0, 's'
    if kind == 'arrive':    return 'arrive', 0, 0, None
    raise KeyError(kind)

def draw_poly(c, pts):
    c.move_to(*pts[0])
    cur = pts[0]
    for p in pts[1:]:
        if p[0] == 'q':                                    # quadratic through a control point
            _, qx, qy, x, y = p
            c.curve_to(cur[0] + 2 / 3 * (qx - cur[0]), cur[1] + 2 / 3 * (qy - cur[1]),
                       x + 2 / 3 * (qx - x), y + 2 / 3 * (qy - y), x, y)
            cur = (x, y)
        else:
            c.line_to(*p); cur = p

def bake_arrow(name, kind, size, weight=15.0, glow=2.0, dim_branch=True):
    s, c = surface(size * S + 8 * S, size * S + 8 * S)
    c.translate(4 * S, 4 * S)
    c.scale(size * S / 100.0, size * S / 100.0)
    shaft, tip, ang, branch = arrow_paths(kind)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.set_line_width(weight)
    c.set_source_rgba(1, 1, 1, 1)
    if shaft == 'arrive':                                  # the destination: a pin with a hole, on a short base line
        c.arc(50, 38, 24, math.radians(150), math.radians(30)); c.line_to(50, 84); c.close_path(); c.fill()
        c.set_operator(cairo.OPERATOR_CLEAR); c.arc(50, 37, 9.5, 0, 2 * math.pi); c.fill(); c.set_operator(cairo.OPERATOR_OVER)
        c.set_line_width(weight * 0.55); c.move_to(26, 94); c.line_to(74, 94); c.stroke()
        s.flush(); ox = -(size * S) / 2 - 4 * S; add_mask(name, to_alpha(s), ox, ox, glow=glow); return
    if shaft == 'round':                                   # a roundabout: the ring, the way in from below, the way out
        c.set_line_width(weight * 0.55); c.arc(50, 56, 15, 0, 2 * math.pi); c.stroke()
        c.set_line_width(weight * 0.8); c.move_to(50, 97); c.line_to(50, 73); c.stroke()
        out = {'r': ((65, 56), (98, 56), 0), 'l': ((35, 56), (2, 56), 180), 's': ((50, 41), (50, 2), -90)}[branch]
        c.move_to(*out[0]); c.line_to(*[(o + 0.45 * (t - o)) for o, t in zip(out[0], out[1])]); c.stroke()
        tip, ang, branch = out[1], out[2], None
        weight *= 0.72
    else:
        draw_poly(c, shaft); c.stroke()
    # the head: a broad triangle with the corners eased
    a = math.radians(ang)
    dx, dy = math.cos(a), math.sin(a)
    nx, ny = -dy, dx
    hl, hw = weight * 1.9, weight * 1.55
    bx, by = tip[0] - dx * hl, tip[1] - dy * hl
    c.move_to(*tip); c.line_to(bx + nx * hw, by + ny * hw); c.line_to(bx - nx * hw, by - ny * hw); c.close_path()
    c.set_line_width(weight * 0.22); c.fill_preserve(); c.stroke()
    s.flush()
    ox = -(size * S) / 2 - 4 * S
    add_mask(name, to_alpha(s), ox, ox, glow=glow)
    if branch and dim_branch:                             # the road not taken, faint
        s2, c2 = surface(size * S + 8 * S, size * S + 8 * S)
        c2.translate(4 * S, 4 * S); c2.scale(size * S / 100.0, size * S / 100.0)
        c2.set_line_cap(cairo.LINE_CAP_ROUND); c2.set_line_join(cairo.LINE_JOIN_ROUND)
        c2.set_line_width(weight); c2.set_source_rgba(1, 1, 1, 1); draw_poly(c2, branch); c2.stroke(); s2.flush()
        add_mask(name + '_b', to_alpha(s2), ox, ox)

KINDS = ['straight', 'right', 'left', 'slight_r', 'slight_l', 'sharp_r', 'sharp_l', 'uturn', 'fork_r', 'exit_r',
         'fork_l', 'exit_l', 'arrive', 'round_r', 'round_l', 'round_s', 'keep_l', 'keep_r']
def bake_arrows():
    for k in KINDS:
        # v2.1 (the owner, 2026-12-21: "OUT이 화살표와 겹치지 않게…화살표를 좀더 얇게"): the exits drawn thinner
        bake_arrow('turn_%s' % k, k, 58 if k in ('exit_r', 'exit_l') else 48,   # v2.3: 80 %; v2.5: the exits the same size (the owner's drawing)
                   14.0 if k in ('exit_r', 'exit_l') else 15.5, 2.2)          # the big one
        bake_arrow('then_%s' % k, k, 26, 17.0, 1.2)          # THEN
        bake_arrow('now_%s' % k, k, 36, 16.0, 1.2)           # 2026-12-31 (상허니 15:09): AR, this turn, larger; the next one 80 % of 26, rounded down
        bake_arrow('next_%s' % k, k, 20, 17.5, 1.0)
    for k in ('straight', 'left', 'right', 'slight_r', 'slight_l', 'uturn'):
        bake_arrow('lane_%s' % k, k, 18, 12.0, 0.9, dim_branch=False)   # v2.3: 80 % (was 18)   # v2.1: thinner (was 19)

# ---- rings, badges, icons -------------------------------------------------------------------------------------------------------------
def bake_misc():
    # the speed-limit roundel, red ring
    R = 25
    s, c = surface((2 * R + 10) * S, (2 * R + 10) * S); c.scale(S, S)
    c.arc(R + 5, R + 5, R - 3.2, 0, 2 * math.pi); c.set_line_width(6.0); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('ring', to_alpha(s), -(R + 5) * S, -(R + 5) * S, glow=2.0)
    # v2.3: the small roundel for the speed-limit test (beside the arrow / the revs)
    R = 12
    s, c = surface((2 * R + 6) * S, (2 * R + 6) * S); c.scale(S, S)
    c.arc(R + 3, R + 3, R - 1.6, 0, 2 * math.pi); c.set_line_width(3.0); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('ring_s', to_alpha(s), -(R + 3) * S, -(R + 3) * S)
    # v2.6: the driving screen's bigger one (the owner's drawing)
    R = 16
    s, c = surface((2 * R + 6) * S, (2 * R + 6) * S); c.scale(S, S)
    c.arc(R + 3, R + 3, R - 2.0, 0, 2 * math.pi); c.set_line_width(3.6); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('ring_m', to_alpha(s), -(R + 3) * S, -(R + 3) * S)
    # the gear badge: a rounded square
    B = 36
    s, c = surface((B + 6) * S, (B + 6) * S); c.scale(S, S)
    rr(c, 3, 3, B, B, 9); c.set_line_width(1.6); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('badge', to_alpha(s), -(B / 2 + 3) * S, -(B / 2 + 3) * S)
    s, c = surface((B + 6) * S, (B + 6) * S); c.scale(S, S)
    rr(c, 3, 3, B, B, 9); c.set_source_rgba(1, 1, 1, 1); c.fill(); s.flush()
    add_mask('badge_fill', to_alpha(s), -(B / 2 + 3) * S, -(B / 2 + 3) * S)
    # v2.1: the small gear badge, about 70 % (the owner, 2026-12-21)
    BW, BH = 26, 22
    s, c = surface((BW + 6) * S, (BH + 6) * S); c.scale(S, S)
    rr(c, 3, 3, BW, BH, 6); c.set_line_width(1.4); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('badge_s', to_alpha(s), -(BW / 2 + 3) * S, -(BH / 2 + 3) * S)
    # v4.3: the gear's badges (the outline and the fill) and the roundel of the one enforcement block (90 % of the driving screen's)
    for nm, bw, bh, r in (('ga', 46, 28, 7),):
        for part in ('box', 'fill'):
            s, c = surface((bw + 6) * S, (bh + 6) * S); c.scale(S, S)
            rr(c, 3 + .7, 3 + .7, bw - 1.4, bh - 1.4, r); c.set_source_rgba(1, 1, 1, 1)
            if part == 'box': c.set_line_width(1.4); c.stroke()
            else: c.fill()
            s.flush(); add_mask('%s_%s' % (nm, part), to_alpha(s), -(bw / 2 + 3) * S, -(bh / 2 + 3) * S)
    R = 14.4
    s, c = surface(36 * S, 36 * S); c.scale(S, S)
    c.arc(18, 18, R - 1.8, 0, 2 * math.pi); c.set_line_width(3.2); c.set_source_rgba(1, 1, 1, 1); c.stroke(); s.flush()
    add_mask('ring_l', to_alpha(s), -18 * S, -18 * S)
    # a speed camera
    s, c = surface(34 * S, 26 * S); c.scale(S, S)
    c.set_source_rgba(1, 1, 1, 1)
    rr(c, 2, 6, 24, 16, 3.5); c.fill()
    c.move_to(26, 10); c.line_to(32, 7); c.line_to(32, 21); c.line_to(26, 18); c.close_path(); c.fill()
    c.set_operator(cairo.OPERATOR_CLEAR); c.arc(14, 14, 4.6, 0, 2 * math.pi); c.fill()
    c.set_operator(cairo.OPERATOR_OVER); c.arc(14, 14, 2.4, 0, 2 * math.pi); c.fill()
    rr(c, 5, 2, 8, 5, 1.5); c.fill(); s.flush()
    add_mask('cam', to_alpha(s), -17 * S, -13 * S, glow=1.6)
    # turn-signal arrows: the cluster's solid green arrow, pointing out
    for nm, sx in (('sig_l', -1), ('sig_r', 1)):
        s, c = surface(36 * S, 32 * S); c.scale(S, S); c.translate(18, 16); c.scale(sx, 1)
        c.move_to(-14, -5.5); c.line_to(1, -5.5); c.line_to(1, -13); c.line_to(15, 0); c.line_to(1, 13); c.line_to(1, 5.5)
        c.line_to(-14, 5.5); c.close_path(); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_line_width(2.2)
        c.set_source_rgba(1, 1, 1, 1); c.fill_preserve(); c.stroke(); s.flush()
        add_mask(nm, to_alpha(s), -18 * S, -16 * S, glow=2.0)
    # v6.0 (the owner, 2026-12-21: "턴시그널은 50% 수준으로"): the same arrows at half the size
    for nm, sx in (('sigs_l', -1), ('sigs_r', 1)):
        s, c = surface(19 * S, 17 * S); c.scale(S * 0.5, S * 0.5); c.translate(19, 17); c.scale(sx, 1)
        c.move_to(-14, -5.5); c.line_to(1, -5.5); c.line_to(1, -13); c.line_to(15, 0); c.line_to(1, 13); c.line_to(1, 5.5)
        c.line_to(-14, 5.5); c.close_path(); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_line_width(2.6)
        c.set_source_rgba(1, 1, 1, 1); c.fill_preserve(); c.stroke(); s.flush()
        add_mask(nm, to_alpha(s), round(-9.5 * S), round(-8.5 * S), glow=1.4)

# ---- pack -----------------------------------------------------------------------------------------------------------------------------
def pack():
    items = sorted(masks.items(), key=lambda kv: -kv[1][0].height)
    width = 1024 * S if S > 1 else 1024
    x = y = rowh = 0
    place = {}
    for name, (img, ox, oy) in items:
        w, h = img.size
        if x + w + 1 > width:
            x, y, rowh = 0, y + rowh + 1, 0
        place[name] = (x, y, w, h, ox, oy)
        x += w + 1
        rowh = max(rowh, h)
    atlas = Image.new('L', (width, y + rowh + 1))
    for name, (img, ox, oy) in items:
        px, py = place[name][:2]
        atlas.paste(img, (px, py))
    return atlas, place

def main():
    bake_fonts(); bake_segments(); bake_arrows(); bake_misc()
    car, cox, coy = bake_car()
    atlas, place = pack()
    os.makedirs(OUT, exist_ok=True)
    atlas.save(os.path.join(OUT, 'atlas_%dx.png' % S))
    car.save(os.path.join(OUT, 'car_%dx.png' % S))
    # the same integers the header carries, so the simulator lands on the same pixels
    idx = {'scale': S, 'w': W * S, 'h': H * S, 'car': [cox, coy, car.width, car.height],
           'masks': {n: [x, y, w, h, int(round(ox)), int(round(oy))] for n, (x, y, w, h, ox, oy) in place.items()},
           'fonts': {k: {'cap': v['cap'], 'asc': v['asc'],
                         'glyphs': {ch: [int(round(g['adv'] * 64)), g['m']] for ch, g in v['glyphs'].items()}}
                     for k, v in fonts.items()}}
    json.dump(idx, open(os.path.join(OUT, 'index_%dx.json' % S), 'w'), separators=(',', ':'))
    print('scale %d: %d masks, atlas %dx%d, car %dx%d' % (S, len(place), atlas.width, atlas.height, car.width, car.height))
    write_header(atlas, place, car, cox, coy)

def write_header(atlas, place, car, cox, coy):
    names = sorted(place)
    ids = {n: i for i, n in enumerate(names)}
    L = []
    L.append('// Generated by tools/pip_assets.py %d: do not edit. Fonts: Inter (c) The Inter Project Authors; Pretendard (c) Kil Hyung-jin; both SIL OFL 1.1.' % S)
    L.append('#pragma once')
    L.append('namespace pipart {')
    L.append('struct Mask { unsigned short x, y, w, h; short ox, oy; };')
    L.append('struct Glyph { unsigned short cp, adv64; short mask; };   // adv in 1/64 px; mask -1 = a space')
    L.append('struct Font { unsigned char cap, asc; unsigned short n; const Glyph *g; };  // g sorted by code point')
    L.append('enum { SCALE = %d, ATLAS_W = %d, ATLAS_H = %d, MASKS = %d };' % (S, atlas.width, atlas.height, len(names)))
    L.append('enum MaskId {')
    for n in names:
        L.append('  M_%s = %d,' % (n.upper(), ids[n]))
    L.append('};')
    L.append('alignas(8) const Mask kMask[MASKS] = {')
    for n in names:
        x, y, w, h, ox, oy = place[n]
        L.append('  { %d, %d, %d, %d, %d, %d },' % (x, y, w, h, int(round(ox)), int(round(oy))))
    L.append('};')
    # each mask's glow, and the parking-sensor segments by side, sector and band: looked up, never assumed from the order
    L.append('alignas(8) const short kGlow[MASKS] = {')
    gl = [str(ids.get(n + '_g', -1)) for n in names]
    for i in range(0, len(gl), 24):
        L.append('  ' + ','.join(gl[i:i + 24]) + ',')
    L.append('};')
    L.append('alignas(8) const short kSeg[2][4][4] = {   // [0 rear, 1 front][sector, left to right][band, nearest first]')
    for side in 'rf':
        L.append('  {' + ', '.join('{' + ','.join(str(ids['seg_%s%d%d' % (side, k, l)]) for l in range(4)) + '}' for k in range(4)) + '},')
    L.append('};')
    for fn, f in fonts.items():
        gl = sorted(f['glyphs'].items(), key=lambda kv: ord(kv[0]))
        L.append('alignas(8) const Glyph kGlyph_%s[%d] = {' % (fn, len(gl)))
        row = ['{%d,%d,%d}' % (ord(ch), int(round(g['adv'] * 64)), ids[g['m']] if g['m'] else -1) for ch, g in gl]
        for i in range(0, len(row), 10):
            L.append('  ' + ', '.join(row[i:i + 10]) + ',')
        L.append('};')
        L.append('const Font kFont_%s = { %d, %d, %d, kGlyph_%s };' % (fn, f['cap'], f['asc'], len(gl), fn))
    a = np.array(atlas, np.uint8).ravel()
    L.append('alignas(8) const unsigned char kAtlas[%d] = {' % a.size)
    for i in range(0, a.size, 40):
        L.append('  ' + ','.join(str(v) for v in a[i:i + 40]) + ',')
    L.append('};')
    cb = np.array(car, np.uint8).ravel()
    L.append('enum { CAR_X = %d, CAR_Y = %d, CAR_W = %d, CAR_H = %d };' % (cox, coy, car.width, car.height))
    L.append('alignas(8) const unsigned char kCar[%d] = {   // RGBA' % cb.size)
    for i in range(0, cb.size, 40):
        L.append('  ' + ','.join(str(v) for v in cb[i:i + 40]) + ',')
    L.append('};')
    L.append('}  // namespace pipart')
    path = os.path.join(os.path.dirname(__file__), '..', 'src', 'pipart.h') if S == 1 else os.path.join(OUT, 'pipart_%dx.h' % S)
    open(path, 'w').write('\n'.join(L) + '\n')
    print('wrote', os.path.normpath(path), os.path.getsize(path), 'bytes')

if __name__ == '__main__':
    main()
