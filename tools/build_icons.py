"""The throttle's own icon set. Every icon is drawn here, on an 18 x 18 grid (one unit = one pixel on the device).

    pip install fonttools brotli skia-pathops pillow
    python tools/build_icons.py [preview.png]

writes  src/fonts/icons_18.c     function icons and the battery (LVGL, 18 px, 4 bpp: thin lines need the smoother edges)
        src/fonts/icons_ui_14.c  menu symbols, then Overpass 15 for the text
        src/fonts/icons_ui_16.c  the same with Overpass 17
        data/www/icons.woff2     the same icons for the web editor
        data/www/icons.js        names and codepoints for the icon picker
        (and the font's version number in data/www/app.css)

Codepoints are stored in loco and function files, so never change or reuse one. New icons: next free from 0xe90e.
"""
import math, os, re, sys, zlib
import pathops
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import RecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
from PIL import Image, ImageChops, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


# ---------------------------------------------------------------- drawing tools
class Shape:
    """a + b joins, a - b cuts b out of a."""
    def __init__(self, path): self.path = path
    def __add__(self, o): return Shape(pathops.op(self.path, o.path, pathops.PathOp.UNION, fix_winding=True))
    def __sub__(self, o): return Shape(pathops.op(self.path, o.path, pathops.PathOp.DIFFERENCE, fix_winding=True))

    def move(self, a=1, b=0, c=0, d=1, e=0, f=0):
        out = pathops.Path()
        self.path.draw(TransformPen(out.getPen(glyphSet=None), (a, b, c, d, e, f)))
        return Shape(out)

    def at(self, dx, dy): return self.move(e=dx, f=dy)
    def flip(self): return self.move(a=-1, e=18) + EMPTY       # left/right mirror
    def rot(self, deg, cx=9, cy=9):
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        return self.move(c, s, -s, c, cx - c * cx + s * cy, cy - s * cx - c * cy)
    def scale(self, k, cx=9, cy=9): return self.move(a=k, d=k, e=cx - k * cx, f=cy - k * cy)
    def spin(self, n, cx=9, cy=9):
        out = self
        for i in range(1, n): out = out + self.rot(360 * i / n, cx, cy)
        return out


def _parse(d):
    p = pathops.Path()
    parse_path(d, p.getPen(glyphSet=None))
    return p


def P(d):                                                       # filled path
    p = _parse(d); p.simplify(fix_winding=True); return Shape(p)


W = 1.5                                                         # line thickness for the whole set


def S(d, w=W):                                                  # rounded line
    p = _parse(d); p.stroke(w, pathops.LineCap.ROUND_CAP, pathops.LineJoin.ROUND_JOIN, 4)
    p.convertConicsToQuads(0.02); p.simplify(fix_winding=True); return Shape(p)


def C(x, y, r): return P(f"M{x-r} {y}a{r} {r} 0 1 0 {2*r} 0a{r} {r} 0 1 0 {-2*r} 0z")
def O(x, y, r, w=W): return C(x, y, r + w / 2) - C(x, y, r - w / 2)
def R(x, y, w, h, r=0):
    if not r: return P(f"M{x} {y}h{w}v{h}h{-w}z")
    a = f"a{r} {r} 0 0 1"
    return P(f"M{x+r} {y}h{w-2*r}{a} {r} {r}v{h-2*r}{a} {-r} {r}h{-(w-2*r)}{a} {-r} {-r}v{-(h-2*r)}{a} {r} {-r}z")


def box(x, y, w, h, r=1.5, t=W): return R(x, y, w, h, r) - R(x + t, y + t, w - 2 * t, h - 2 * t, max(r - t * .6, .3))
def dots(d, w): return S("".join(f"M{x} {y}h.01" for x, y in d), w)


def line(s, w=W):                                               # just the edge of a solid shape
    p = pathops.Path(s.path); p.stroke(2 * w, pathops.LineCap.ROUND_CAP, pathops.LineJoin.ROUND_JOIN, 4)
    p.convertConicsToQuads(0.02); p.simplify(fix_winding=True); return s - (s - Shape(p))


EMPTY = Shape(pathops.Path())


# ---------------------------------------------------------------- shared parts
def slashed(s): return s - S("M2 2L16 16", 4) + S("M2.250 2.250L15.750 15.750")
def excl(x=9, y=9, k=1): return S(f"M{x} {y - 3.900*k}v{4.400*k}") + C(x, y + 3.700 * k, .95)
def drop_solid(x, y, k=1): return P("M9 1.500C11.500 5 14 7.800 14 11a5 5 0 0 1-10 0C4 7.800 6.500 5 9 1.500z").at(x - 9, y - 9).scale(k, x, y)
def drop(x, y, k=1): return line(drop_solid(x, y, k))
def cog(x, y, r, n, w): return O(x, y, r) + S(f"M{x} {y - r - .6}v-1", w).spin(n, x, y)


bulb = S("M7 12.250c0-1.700-2.300-2.500-2.300-5.300a4.300 4.300 0 0 1 8.600 0c0 2.800-2.300 3.600-2.300 5.300z") + S("M7.250 14.250h3.500M8.250 16.250h1.500", 1.3)
bulb_small = S("M7.500 12.250c0-1.200-1.700-1.800-1.700-3.800a3.200 3.200 0 0 1 6.400 0c0 2-1.700 2.600-1.700 3.800z", 1.4) + S("M7.700 14.250h2.600M8.500 16.250h1", 1.3)
rays = S("M9 1.500v1.300M3.700 3.300l.9.900M14.300 3.300l-.9.900M1.500 8.500h1.300M15.200 8.500h1.300", 1.4)
plate = box(4, 1.250, 10, 15.500, 2)
dome = S("M4.750 11.250V8a4.250 4.250 0 0 1 8.500 0v3.250zM2.750 14.250h12.500")
dome_small = S("M6 11.750V9.500a3 3 0 0 1 6 0v2.250zM3.750 14.250h10.500")
lamp = S("M4.900 11.250l1-6a1.300 1.300 0 0 1 1.300-1h3.600a1.300 1.300 0 0 1 1.300 1l1 6zM2.750 14.250h12.500M7.800 7.200l-.3 1.600")
eye = line(P("M.8 9C3.200 5.100 6 3.700 9 3.700s5.800 1.400 8.200 5.300C14.800 12.900 12 14.300 9 14.300S3.200 12.900.8 9z")) + O(9, 9, 1.900, 1.4)
speaker = S("M2 7h2.700L8.500 4v10L4.700 11H2z")
waves1, waves2 = S("M11 7a2.900 2.900 0 0 1 0 4"), S("M13.200 4.800a6 6 0 0 1 0 8.400")
bell = S("M9 2.750a4.200 4.200 0 0 1 4.200 4.200c0 3 .7 4.400 1.800 5.300v.5H3v-.5c1.100-.9 1.800-2.300 1.800-5.300A4.200 4.200 0 0 1 9 2.750zM7.500 15.250a1.700 1.700 0 0 0 3 0M9 1.500v1")
wrench = line(S("M4.200 13.800l7-7", 4.4) + C(12.2, 5.800, 4.600) - S("M12.600 5.400L18 0", 2.900), 1.4)
engine = S("M4.750 6.750h7.500v2h2v-1.500h2v6h-2v-1.500h-2v2.500h-5l-2.500-2zM2.250 8v5M2.250 10.500h2.500M8.500 6.500v-3M6.250 3.250h4.500")
oilcan = S("M4.250 7.750h8l4.250-2-3.750 8H5.250a1 1 0 0 1-1-1zM4.250 9H2.250v2.500h2M8.250 7.500V5M6.500 4.750h3.500", 1.4)
flame = P("M10 .8c.4 4.200 5 5.400 5 10.200a6 6 0 0 1-12 0C3 8.200 4.500 6.800 5.300 5.200 6 6 6.500 6.700 7 7 8.200 5.200 9.200 3.200 10 .8z")
legs = S("M5.750 13.250L4 16.250M12.250 13.250l1.750 3")
half_link = S("M7 6H5.250a3 3 0 0 0 0 6H7")
link = half_link + half_link.flip() + S("M6.500 9h5")
wind = S("M1.750 6.750h8.250a2.300 2.300 0 1 0-2.200-3M1.750 10h11.700a2.300 2.300 0 1 1-2.200 3M1.750 13.250h5.500")
cloud = C(4.700, 11, 3.700) + C(10, 7.800, 4.600) + C(13.700, 11.300, 3.400) + R(4.700, 9, 9, 5.700)


def needle(a, r, y): return S(f"M9 {y}V{y-r}").rot(a, 9, y)
def gauge(a): return O(9, 9, 6.750) + needle(a, 4, 10) + C(9, 10, 1.500)
def dial(a): return S("M4.200 14.300a6.750 6.750 0 1 1 9.600 0") + needle(a, 3.800, 9.600) + C(9, 9.600, 1.500)
def knob(a=None):
    k = O(9, 9.500, 4) + (S("M9 8.300V6.200").rot(a, 9, 9.500) if a is not None else EMPTY)
    return k + sum((C(9, 2, .75).rot(t, 9, 9.500) for t in (-135, -90, -45, 0, 45, 90, 135)), EMPTY)
def meter(sym): return box(1.500, 1.500, 15, 15, 2.500) + S("M2.250 8.750h13.500M9 7.900l2-3", 1.3) + sym
def slider(): return sum((S(f"M2 {y}h14") - C(x, y, 2.600) + O(x, y, 1.700, 1.4) for x, y in ((5.500, 4), (12.500, 9), (7, 14))), EMPTY)
def thermo(top=None):
    t = line(R(5.900, 1, 6.200, 12, 3.100) + C(9, 13, 4.100))
    return t if top is None else t + C(9, 13, 1.700) + S(f"M9 {top}V13", 1.3)
def star(): return "M" + "L".join(f"{9 + r*math.sin(i*math.pi/5):.3f} {9.6 - r*math.cos(i*math.pi/5):.3f}" for i, r in enumerate([7.2, 3.2] * 5)) + "z"


arrow_up = S("M9 15.500V3M4 7.750l5-5 5 5", 1.6)
turn_right = S("M13.700 5.300A6 6 0 1 0 15 10.200M14.250 2.250V5.750h-3.500")
fast = S("M2 4.250L7.500 9 2 13.750zM8.250 4.250L13.750 9l-5.500 4.750zM15.750 4.250v9.500")
padlock = S("M9 11.500v1.750")

# ---------------------------------------------------------------- the icons: (section, [(name, label, codepoint, drawing)])
ICONS = [
    ("Railway", [
        ("headlight", "Headlight", 0xe900, S("M8.250 3.750v10.500H7a4.500 5.250 0 0 1 0-10.500zM11.500 4.750h4M11.500 9h4M11.500 13.250h4")),
        ("ditch-lights", "Ditch Lights", 0xe901, box(4.500, 1, 9, 7.250, 2) + S("M5.500 4.750h7", 1.3) + C(4, 11.500, 2) + C(14, 11.500, 2) + S("M2.500 14.900l-.6 1.500M5.500 14.900l.6 1.500M12.500 14.900l-.6 1.500M15.500 14.900l.6 1.500", 1.3)),
        ("air-horn", "Air Horn", 0xe902, S("M15.750 3.250v10.500C13.500 11.500 11.500 10.750 9 10.750H4.500v-4.500H9c2.500 0 4.500-.75 6.750-3zM2.250 6v5")),
        ("steam-whistle", "Steam Whistle", 0xe903, S("M9 1.500V2.500M6 7.750V5.500a3 3 0 0 1 6 0v2.250zM6 10.250h6M9 10.500v6M3.600 7L2.200 6M3.600 10.500l-1.400 1M14.400 7l1.400-1M14.400 10.500l1.400 1")),
        ("bell-ring", "Bell Ringing", 0xe904, bell.scale(.84, 9, 10) + S("M3.800 2.400A6.500 6.500 0 0 0 1.750 6.250M14.200 2.400a6.500 6.500 0 0 1 2.050 3.850", 1.4)),
        ("dynamic-brake", "Dynamic Brake", 0xe905, P("M10.400 4.200L6 9.700h2.700L7.700 13.800 12.200 8.300H9.500z") + S("M4 3.500a8 8 0 0 0 0 11M14 3.500a8 8 0 0 1 0 11")),
        ("brake-squeal", "Brake Squeal", 0xe906, O(6.250, 9, 4) + C(6.250, 9, 1.300) + S("M12.800 6a4.700 4.700 0 0 1 0 6M15 4a8 8 0 0 1 0 10")),
        ("diesel-engine", "Diesel Engine", 0xe907, engine),
        ("compressor", "Compressor", 0xe908, box(1, 8.250, 16, 6, 3) + S("M4.500 14.500v1.750M13.500 14.500v1.750M5.750 6.500V8.500M13.500 6v2.500") + box(2.750, 2.250, 6, 4.250, .8, 1.4) + O(13.500, 4, 1.900, 1.3)),
        ("chimney", "Chimney", 0xe909, S("M2.250 8.750h7.500M3.500 9v7.250h5V9") + O(7.700, 5.200, 1.200, 1.3) + O(12.800, 4, 2.500, 1.4)),
        ("injector", "Injector", 0xe90a, drop(5.500, 9.300, .92) + S("M11.500 9.250h2.500M12.600 7.500l1.750 1.750L12.600 11", 1.4) + S("M16.500 2.500v13")),
        ("pantograph", "Pantograph", 0xe90b, S("M1.750 1.750h14.500M5 4.250h8M9 4.250L4 9.500l8 5.500M4 15.750h10")),
        ("sanding", "Sanding", 0xe90c, S("M3 1.750h12l-3.250 4.500h-5.500zM1.750 15.750h14.500") + dots([(9, 9), (7, 12), (11, 12)], 1.7)),
        ("doors", "Doors", 0xe90d, box(3, 1.500, 5, 15, .8, 1.5) + box(10, 1.500, 5, 15, .8, 1.5) + S("M1.500 7.500L.750 9l.75 1.500M16.500 7.500l.75 1.500-.75 1.500", 1.2)),
    ]),
    ("Lighting", [
        ("sun", "Sun", 0xf185, O(9, 9, 3.250) + S("M9 1.750v1.500").spin(8)),
        ("bulb", "Light", 0xf0eb, bulb),
        ("bulb-on", "Light On", 0xf672, bulb_small + rays),
        ("bulb-off", "Light Off", 0xf673, slashed(bulb)),
        ("switch-on", "Switch On", 0xe019, plate + R(7, 4.250, 4, 4.500, .7)),
        ("switch-off", "Switch Off", 0xe018, plate + box(7, 9.250, 4, 4.500, .7, 1.2)),
        ("beacon", "Beacon", 0xe41f, dome),
        ("beacon-on", "Beacon On", 0xe420, dome_small + rays),
        ("bolt", "Bolt", 0xf0e7, S("M10.500 1.750L3.750 10.250H8.250L7.250 16.250 14.250 7.750H9.750z")),
        ("fire", "Fire", 0xf06d, line(flame) + drop_solid(9, 12.400, .36)),
        ("flame", "Flame", 0xe4f1, line(P("M10.500.800c.3 4 4.500 5.700 4.500 10.200a6 6 0 0 1-12 0C3 6.500 9 5.500 10.500.800z"))),
        ("eye", "Eye", 0xf06e, eye),
        ("eye-off", "Eye Off", 0xf070, slashed(eye)),
    ]),
    ("Sound", [
        ("volume-high", "Volume Hi", 0xf028, speaker + waves1 + waves2),
        ("volume-low", "Volume Lo", 0xf027, speaker.at(1.5, 0) + waves1.at(1.5, 0)),
        ("volume-off", "Speaker", 0xf026, speaker.at(3.750, 0)),
        ("volume-mute", "Mute", 0xf6a9, speaker + S("M12 7l4 4M16 7l-4 4")),
        ("bell", "Bell", 0xf0f3, bell),
        ("bell-off", "Bell Off", 0xf1f6, slashed(bell)),
        ("music", "Music", 0xf001, O(4.750, 13.750, 1.900) + O(13, 12.250, 1.900) + S("M6.650 13.750V4.250L14.900 2.600v9.650M6.650 7.100L14.900 5.450")),
        ("megaphone", "Megaphone", 0xf0a1, S("M2 6.750h3L12.750 3v11.500L5 10.750H2zM4.700 11l.9 4.250H7.500L6.900 11.700M15 7a2.700 2.700 0 0 1 0 3.500")),
        ("whistle", "Guard Whistle", 0xf460, O(6.500, 11, 4.200) + S("M6.500 6.800h9.750v2.950l-5.700 1.500") + C(6.500, 11, 1.200) + S("M6.500 2v1.700M3 3l.8 1.300M10 3l-.8 1.300", 1.3)),
        ("siren", "Siren", 0xe02d, lamp),
        ("siren-on", "Siren On", 0xe02e, S("M5.900 11.750l.6-3.400a1.200 1.200 0 0 1 1.200-1h2.600a1.200 1.200 0 0 1 1.200 1l.6 3.400zM3.750 14.250h10.500") + rays),
    ]),
    ("Movement", [
        ("turn-left", "Rev", 0xf2ea, turn_right.flip()),
        ("turn-right", "Fwd", 0xf2f9, turn_right),
        ("rotate", "Rotate", 0xf021, S("M3 8A6.100 6.100 0 0 1 14 5.600M14.250 2.250v3.500h-3.500").spin(2)),
        ("shuffle", "Shuffle", 0xf074, S("M1.750 4.250h2.500l6.500 9.500h5M1.750 13.750h2.500l2-2.900M8.750 7.150l2-2.900h5M13.500 1.750L16 4.250l-2.500 2.500M13.500 11.250L16 13.750l-2.500 2.500", 1.4)),
        ("up", "Up", 0xf062, arrow_up),
        ("down", "Down", 0xf063, arrow_up.rot(180)),
        ("left", "Left", 0xf060, arrow_up.rot(-90)),
        ("right", "Right", 0xf061, arrow_up.rot(90)),
        ("forward", "Forward", 0xf04e, S("M2.750 4.250L8.500 9l-5.750 4.750zM9.500 4.250L15.250 9 9.500 13.750z")),
        ("fast-forward", "Fast Fwd", 0xf050, fast),
        ("fast-reverse", "Fast Rev", 0xf049, fast.flip()),
        ("stop", "Stop", 0xf04d, box(3, 3, 12, 12, 2)),
        ("target", "Target", 0xf140, O(9, 9, 6.750) + O(9, 9, 3)),
        ("cloud", "Cloud", 0xf0c2, line(cloud)),
        ("hand", "Hand Stop", 0xf256, S("M5.500 10V4.750a1.100 1.100 0 0 1 2.200 0V8.500M7.700 8.250V3a1.100 1.100 0 0 1 2.200 0v5.250M9.900 8.250V3.900a1.100 1.100 0 0 1 2.200 0V9M12.100 9V6a1.100 1.100 0 0 1 2.200 0v5.500a4.750 4.750 0 0 1-4.750 4.750c-2.500 0-3.600-1-4.700-2.900L3 10.300a1.100 1.100 0 0 1 1.900-1.100l.6.900", 1.25)),
    ]),
    ("Warnings", [
        ("brake-warning", "Brake Warn", 0xe0c7, O(9, 9, 4.200) + S("M9 6.900v2.200M3 4a8.500 8.500 0 0 0 0 10M15 4a8.500 8.500 0 0 1 0 10", 1.4) + C(9, 11.200, .8)),
        ("pressure", "Pressure", 0xf633, S("M5.500 13.500C2.500 11 2.500 5.500 5.500 2.750M12.500 13.500c3-2.500 3-8 0-10.750M4 15.750h10") + excl(9, 8.500, .9)),
        ("warning", "Warning", 0xf071, S("M9 2.750l6.750 12H2.250z") + excl(9, 10.500, .66)),
        ("alert", "Alert", 0xf06a, O(9, 9, 6.750) + excl(9, 9, .82)),
        ("no", "No", 0xf057, O(9, 9, 6.750) + S("M6.700 6.700l4.600 4.600M11.300 6.700l-4.600 4.600")),
        ("ok", "OK", 0xf058, O(9, 9, 6.750) + S("M6 9.300l2.200 2.200 4-4.500")),
        ("info", "Info", 0xf05a, O(9, 9, 6.750) + excl(9, 9, .82).rot(180)),
        ("safety", "Safety", 0xf807, S("M3.250 11.500V10.750a5.750 5.750 0 0 1 11.500 0v.75M1.750 13.750h14.500M7.250 8.500V4.500a.8.8 0 0 1 .8-.8h1.900a.8.8 0 0 1 .8.8v4")),
    ]),
    ("Mechanical", [
        ("gear", "Gear", 0xf013, cog(9, 9, 4.700, 8, 2.500) + O(9, 9, 1.700, 1.3)),
        ("gears", "Gears", 0xf085, cog(6.300, 6.300, 3, 8, 1.700) + cog(13, 13, 2, 6, 1.600) + C(6.300, 6.300, 1)),
        ("fan", "Fan", 0xf863, S("M8.700 7.300C6.600 5.200 7 1.750 9.900 1.750c3 0 3.300 3.600.7 6", 1.4).spin(3) + O(9, 9, 1.300, 1.3)),
        ("wrench", "Wrench", 0xf0ad, wrench),
        ("hammer", "Hammer", 0xf6e3, (box(3.500, 1.500, 10, 4.750, 1) + S("M8.500 6.250v10.500", 1.7)).rot(38)),
        ("tools", "Tools", 0xf7d9, wrench - S("M3 3l12 12", 4) + S("M2.750 2.750l8 8") + S("M12 12l3 3", 3.2)),
        ("engine-warning", "Engine Warn", 0xf5f2, engine + S("M8.500 8.900v1.700", 1.3) + C(8.500, 12.300, .75)),
        ("compress", "Compress", 0xf066, S("M2.250 2.250L7 7M7 3v4H3").spin(2)),
        ("damper", "Damper", 0xe465, box(1.500, 1.500, 15, 15, 2) + S("M5 5.750h8M5 9h8M5 12.250h8")),
        ("filter", "Filter", 0xf0b0, S("M2.250 2.750h13.500L10.750 9v6l-3.500-2V9z")),
        ("steering", "Steering", 0xf622, O(9, 9, 6.750) + O(9, 9, 1.600) + S("M2.500 8.500h4.700M10.800 8.500h4.700M9 10.800v4.700")),
        ("turbine", "Turbine", 0xf89b, S("M9 6.700V1.750", 1.6).spin(3, 9, 6.700) + C(9, 6.700, 1.300) + S("M9 9v7.250M7 16.250h4")),
        ("capacitor", "Capacitor", 0xf8ba, S("M4.700 4.900L9 9.250l4.300-4.350M9 9.250V13") + O(3.600, 3.700, 1.500) + O(14.400, 3.700, 1.500) + O(9, 14.500, 1.500)),
        ("factory", "Industry", 0xf275, S("M1.750 15.750V7.250L6 10V7.250L10.250 10V2.750h3.500l1.750 13z") + dots([(5.300, 13), (8.700, 13), (12.100, 13)], 1.5)),
    ]),
    ("Fluids and gauges", [
        ("oil-can", "Oil Can", 0xf613, oilcan),
        ("oil-drip", "Oil Drip", 0xe205, oilcan.scale(.88, 0, 5) + drop_solid(15.500, 14.500, .3)),
        ("oil-temp", "Oil Temp", 0xf614, S("M9 2v7M11.500 3h2.250M11.500 6h2.250M1.750 14.800q1.800 1.600 3.600.6M12.650 15.400q1.900.900 3.600-.7") + O(9, 11, 2)),
        ("fuel", "Fuel", 0xf52f, S("M3.250 15.500V3.250a1 1 0 0 1 1-1h4.500a1 1 0 0 1 1 1V15.500M1.750 15.750h9.500M3.500 7.500h6M9.750 9.250h1a1 1 0 0 1 1 1v2.750a1.500 1.500 0 0 0 3 0V6.500L12.750 4.500", 1.4)),
        ("droplet", "Droplet", 0xf043, drop(9, 8.800, 1.050)),
        ("water", "Water", 0xf773, S("M1.750 4.800q1.800-1.800 3.600 0t3.600 0 3.600 0 3.600 0M1.750 9.300q1.800-1.800 3.600 0t3.600 0 3.600 0 3.600 0M1.750 13.800q1.800-1.800 3.600 0t3.600 0 3.600 0 3.600 0")),
        *[(f"gauge-{n}", f"Gauge {l}", cp, gauge(a)) for n, l, cp, a in (("min", "Min", 0xf628, -100), ("low", "Low", 0xf627, -50), ("mid", "Med", 0xf624, 0), ("high", "Hi", 0xf625, 50), ("max", "Max", 0xf626, 100))],
        *[(f"dial-{n}", f"Dial {l}", cp, dial(a)) for n, l, cp, a in (("min", "Min", 0xf62d, -110), ("low", "Low", 0xf62c, -55), ("mid", "Med", 0xf629, 0), ("high", "Hi", 0xf62a, 55), ("max", "Max", 0xf62b, 110))],
        *[(f"knob-{n}", f"Knob {n}", cp, knob(a)) for n, cp, a in ((1, 0xe161, -135), (2, 0xe15d, -90), (3, 0xe160, -45), (4, 0xe15f, 0), (5, 0xe15b, 45), (6, 0xe15c, 90), (7, 0xe15e, 135))],
        ("knob-off", "Knob Off", 0xe162, knob()),
        ("meter", "Meter", 0xe1e8, meter(S("M6 12.250h6"))),
        ("meter-volt", "Meter Bolt", 0xe1e9, meter(P("M10 9.700l-3 3.200h1.900L8.100 15.700l3-3.500H9.200z"))),
        ("meter-water", "Meter Drop", 0xe1ea, meter(drop_solid(9, 12.700, .37))),
        ("meter-fire", "Meter Fire", 0xe1eb, meter(flame.scale(.36, 9, 15.700))),
        ("sliders", "Sliders", 0xf1de, slider()),
        ("sliders-up", "Sliders Up", 0xf3f1, slider().rot(-90)),
    ]),
    ("Temperature", [
        ("temp-empty", "Temp Empty", 0xf2cb, thermo()),
        ("temp-low", "Temp Low", 0xf2ca, thermo(9)),
        ("temp-high", "Temp Hi", 0xf2c8, thermo(6)),
        ("temp-full", "Temp Full", 0xf2c7, thermo(3)),
        ("temp-alert", "Temp Alert", 0xf769, thermo(3.500).at(-4, 0) + excl(14, 8)),
        ("temp-cold", "Temp Cold", 0xf76b, thermo(9).at(-4, 0) + S("M14 1.750v5.500", 1.1).spin(3, 14, 4.500)),
        ("thermometer", "Thermometer", 0xf491, (line(R(6.800, 0, 4.400, 13, 2.200) + C(9, 13.800, 3.500), 1.4) + C(9, 13.800, 1.200)).rot(45)),
        ("heat", "Heat", 0xe00c, S("M4.250 15.250q-2.200-3.100 0-6.250t0-6.250M9 15.250q-2.200-3.100 0-6.250t0-6.250M13.750 15.250q-2.200-3.100 0-6.250t0-6.250")),
    ]),
    ("Couplers and track", [
        ("link", "Link", 0xf0c1, link.rot(-45)),
        ("link-off", "Link Off", 0xf127, (half_link.at(-1, 0) + half_link.flip().at(1, 0)).rot(-45) + S("M5.700 2v1.500M2 5.700h1.500M12.300 16v-1.500M16 12.300h-1.500", 1.3)),
        ("link-flat", "Link Horiz", 0xe1cb, link),
        ("link-flat-off", "Link Hz Off", 0xe1cc, half_link.at(-.7, 0) + half_link.flip().at(.7, 0) + S("M9 2v2.250M9 13.750V16", 1.4)),
        ("train", "Train", 0xf238, box(3.250, 1.500, 11.500, 11.750, 2.500) + S("M4 7.750h10") + dots([(6.250, 10.400), (11.750, 10.400)], 1.7) + legs),
        ("subway", "Subway", 0xf239, box(2.750, 1.250, 12.500, 12.250, 5) + box(5.250, 4.250, 7.500, 3.750, 1, 1.3) + dots([(6.500, 10.600), (11.500, 10.600)], 1.5) + legs),
        ("track", "Track", 0xe453, S("M6.500 1.750L3.500 16.250M11.500 1.750l3 14.500M6.250 4.750h5.500M5.250 9h7.500M4.250 13.250h9.500")),
        ("tunnel", "Tunnel", 0xe454, S("M1.750 16.250V9a7.250 7.250 0 0 1 14.500 0v7.250") + box(5.750, 6, 6.500, 7.500, 2, 1.4) + S("M6.500 9.750h5M7 14.600l-.8 1.600M11 14.600l.8 1.600", 1.3)),
        ("signal-box", "Control", 0xe2a2, S("M3 3h12l-1.750 6h-8.500zM9 3v6M7 9.250l-1 7h6l-1-7M9 1.250V3")),
    ]),
    ("General", [
        ("plug", "Plug", 0xf1e6, S("M6.250 1.750v4.500M11.750 1.750v4.500M3.500 6.500h11V9a5.500 5.500 0 0 1-11 0zM9 14.500v2")),
        ("power", "Power", 0xf011, S("M5.500 4.500a6.250 6.250 0 1 0 7 0M9 1.750v6.500", 1.6)),
        ("check", "Check", 0xf00c, S("M3 9.800l3.900 3.900L15 5", 1.8)),
        ("cross", "Cross", 0xf00d, S("M4.250 4.250l9.500 9.500M13.750 4.250l-9.500 9.500", 1.8)),
        ("flag", "Flag", 0xf024, S("M3.750 16.250V2.750c3-1.200 5.500 1.300 10.750 0V10c-5.250 1.300-7.750-1.200-10.750 0")),
        ("star", "Star", 0xf005, S(star(), 1.4)),
        ("lock", "Lock", 0xf023, box(3, 8, 12, 8.500, 1.800) + S("M5.750 8.500V5.250a3.250 3.250 0 0 1 6.500 0v3.250") + padlock),
        ("unlock", "Unlock", 0xf09c, box(1.250, 8, 11, 8.500, 1.800) + S("M9.750 8.500V5.250a3 3 0 0 1 6 0V7") + padlock.at(-2.250, 0)),
        ("snow", "Snow", 0xf2dc, S("M9 9V1.750M6.900 2.500L9 4.600l2.100-2.100", 1.3).spin(6)),
        ("wind", "Wind", 0xf72e, wind),
        ("smoke", "Smoke", 0xf760, O(12, 6, 3.750) + O(5.700, 11.500, 1.900, 1.4) + C(2.200, 15.500, 1.200)),
        ("wind-warning", "Wind Warn", 0xf776, wind - C(13.200, 13, 5) + O(13.200, 13, 3.500, 1.3) + S("M13.200 11.500v1.400", 1.2) + C(13.200, 14.700, .7)),
        ("clock", "Clock", 0xf017, O(9, 9, 6.750) + S("M9 5v4.250l2.750 1.600")),
        ("stopwatch", "Stopwatch", 0xf2f2, O(9, 10.600, 5.500) + S("M9 7.700v3M7 1.750h4M9 1.750V5M13.800 5l1-1")),
        ("timer", "Timer", 0xe29e, S("M9 2.750a6.250 6.250 0 1 1-5.300 2.900M9 2.750v2.500M9 9.250L6.250 6.500")),
        ("key", "Key", 0xf084, O(4.900, 9, 2.750) + S("M7.650 9h8.600v3M12.750 9v2.500")),
        ("camera", "Camera", 0xf030, S("M2.750 5h2.500L6.500 2.750h5L12.750 5h2.500a1 1 0 0 1 1 1v8.250a1 1 0 0 1-1 1H2.750a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1z") + O(9, 9.750, 2.500)),
        ("house", "House", 0xf015, S("M2 8.750L9 2.250l7 6.500M3.750 7.500v8.250h10.500V7.500M7.250 15.500v-4.250h3.500v4.250")),
    ]),
]
ALL = sorted(((cp, n, l, s) for _, g in ICONS for n, l, cp, s in g), key=lambda i: i[0])
assert len({i[0] for i in ALL}) == len({i[1] for i in ALL}) == len({i[2] for i in ALL}) == len(ALL), "duplicate codepoint, name or label"

# Menu symbols that aren't function icons. The codepoints are LVGL's LV_SYMBOL_ ones, so its keyboard and pop-ups use these too.
MENU = [
    (0xf00b, "list", dots([(2.500, 4), (2.500, 9), (2.500, 14)], 2) + S("M6.250 4h9.500M6.250 9h9.500M6.250 14h9.500", 1.6)),
    (0xf04b, "play", S("M5 3.250L14.250 9 5 14.750z", 1.6)),
    (0xf053, "chevron-left", S("M11.500 3.500L6 9l5.500 5.500", 1.8)),
    (0xf054, "chevron-right", S("M6.500 3.500L12 9l-5.500 5.500", 1.8)),
    (0xf078, "chevron-down", S("M3.500 6.500L9 12l5.500-5.500", 1.8)),
    (0xf0c7, "save", S("M3 2h9l4 4v9a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V3a1 1 0 0 1 1-1zM5.250 2.250v3.500h5.500V2.250M5 15.750v-5h8v5")),
    (0xf11c, "keyboard", box(.750, 3.750, 16.500, 10.500, 1.800) + dots([(4.500, 7.300), (7.500, 7.300), (10.500, 7.300), (13.500, 7.300)], 1.5) + S("M6 10.900h6")),
    (0xf1eb, "wifi", S("M1.750 7.250a10.500 10.500 0 0 1 14.500 0M4.700 10.700a6.300 6.300 0 0 1 8.600 0", 1.7) + C(9, 14.200, 1.500)),
    (0xf2ed, "bin", S("M2.750 4.500h12.500M6.500 4.250V2.250h5v2M4 4.750l.8 11h8.400l.8-11M7.500 8v4.500M10.500 8v4.500")),
    (0xf55a, "backspace", S("M6 3.750h9.250a1 1 0 0 1 1 1v8.500a1 1 0 0 1-1 1H6L1.500 9zM9 7l4 4M13 7l-4 4")),
    (0xf8a2, "enter", S("M15 4.500v5H3.250M6.500 6.250L3.250 9.500l3.250 3.250", 1.7)),
]
# ...and the function icons the menus also use
MENU_SHARED = [0xf00c, 0xf00d, 0xf013, 0xf071, 0xf074, 0xf0e7, 0xf625]
UI = sorted([(cp, n, n, s) for cp, n, s in MENU] + [i for i in ALL if i[0] in MENU_SHARED], key=lambda i: i[0])
assert len({i[0] for i in UI}) == len(MENU) + len(MENU_SHARED)

# The status bar's battery is in the 18 px font, to be as tall as the WiFi symbol beside it
battery = box(0, 4, 16, 11, 2.500) + S("M17.250 8.250v2.500")
STATUS = [(0xf240 + i, f"battery-{4 - i}", f"battery-{4 - i}", battery + R(2.750, 6.750, w, 5.500, .5) if w else battery)
          for i, w in enumerate((10.500, 7.900, 5.250, 2.600, 0))]
DEVICE = sorted(ALL + STATUS, key=lambda i: i[0])
assert len({i[0] for i in DEVICE}) == len(DEVICE)


# ---------------------------------------------------------------- output
def bitmap(shape, size=18, top=15):
    """size x size cells, 0 to top, by averaging a drawing nine times larger."""
    k = size // 2
    pen, polys = RecordingPen(), []
    shape.path.draw(pen)
    for op, a in pen.value:
        if op == "moveTo": polys.append([a[0]])
        elif op == "lineTo": polys[-1].append(a[0])
        elif op in ("qCurveTo", "curveTo"):
            pts = [polys[-1][-1], *a]
            if op == "qCurveTo" and len(a) > 2:             # split implied points
                q = [pts[0]]
                for i in range(1, len(pts) - 2): q += [pts[i], tuple((u + v) / 2 for u, v in zip(pts[i], pts[i + 1]))]
                q += pts[-2:]
                segs = [q[i:i + 3] for i in range(0, len(q) - 1, 2)]
            else: segs = [pts]
            for sg in segs:
                n = len(sg) - 1
                for j in range(1, 13):
                    t = j / 12
                    polys[-1].append(tuple(sum(math.comb(n, i) * t**i * (1 - t)**(n - i) * p[d] for i, p in enumerate(sg)) for d in (0, 1)))
    im = Image.new("1", (18 * k, 18 * k))
    for p in polys:
        layer = Image.new("1", im.size)
        if len(p) > 2: ImageDraw.Draw(layer).polygon([(x * k - .5, y * k - .5) for x, y in p], fill=1)
        im = ImageChops.logical_xor(im, layer)
    im = im.convert("L").resize((size, size), Image.BOX)
    return [[round(im.getpixel((x, y)) * top / 255) for x in range(size)] for y in range(size)]


def write_device(name, icons, maps, size, bpp, line_height, fallback=None):
    data, dsc = [], ["    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0}"]
    for (cp, *_), m in zip(icons, maps):
        ys = [y for y in range(size) if any(m[y])]; xs = [x for x in range(size) if any(r[x] for r in m)]
        x0, x1, y0, y1 = xs[0], xs[-1], ys[0], ys[-1]
        dsc.append(f"    {{.bitmap_index = {len(data)}, .adv_w = {size * 16}, .box_w = {x1-x0+1}, .box_h = {y1-y0+1}, .ofs_x = {x0}, .ofs_y = {size-3-y1}}}")
        px = [v for y in range(y0, y1 + 1) for v in m[y][x0:x1 + 1]]
        per = 8 // bpp
        px += [0] * (-len(px) % per)
        data += [sum(v << bpp * (per - 1 - j) for j, v in enumerate(px[i:i + per])) for i in range(0, len(px), per)]
    base = icons[0][0]
    rows = lambda v, n, f: ",\n".join("    " + ", ".join(f(x) for x in v[i:i + n]) for i in range(0, len(v), n))
    src = f'''/* Generated by tools/build_icons.py - do not edit. {len(icons)} icons, {size} px, {bpp} bpp. */
#include <lvgl.h>
{f'LV_FONT_DECLARE({fallback});' if fallback else ''}

static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {{
{rows(data, 16, lambda x: f"0x{x:02x}")}
}};

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {{
{(","+chr(10)).join(dsc)}
}};

static const uint16_t unicode_list[] = {{
{rows([i[0] - base for i in icons], 10, lambda x: f"0x{x:04x}")}
}};

static const lv_font_fmt_txt_cmap_t cmaps[] = {{
    {{.range_start = 0x{base:x}, .range_length = {icons[-1][0]-base+1}, .glyph_id_start = 1, .unicode_list = unicode_list,
     .glyph_id_ofs_list = NULL, .list_length = {len(icons)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}
}};

static const lv_font_fmt_txt_dsc_t font_dsc = {{
    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps, .kern_dsc = NULL, .kern_scale = 0,
    .cmap_num = 1, .bpp = {bpp}, .kern_classes = 0, .bitmap_format = LV_FONT_FMT_TXT_PLAIN
}};

const lv_font_t {name} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {line_height}, .base_line = 3, .subpx = LV_FONT_SUBPX_NONE, .underline_position = 0, .underline_thickness = 0,
    .dsc = &font_dsc, .fallback = {"&" + fallback if fallback else "NULL"}, .user_data = NULL
}};
'''
    open(f"{ROOT}/src/fonts/{name}.c", "w", encoding="utf8", newline="\n").write(src)
    return len(data) + 8 * len(dsc) + 2 * len(icons)


def write_web():
    glyphs = {".notdef": TTGlyphPen(None).glyph()}
    for cp, n, _, s in ALL:
        pen = TTGlyphPen(None)
        s.path.draw(TransformPen(Cu2QuPen(pen, 1), (50, 0, 0, -50, 0, 800)))
        glyphs[n] = pen.glyph()
    fb = FontBuilder(900, isTTF=True)
    fb.setupGlyphOrder(list(glyphs)); fb.setupCharacterMap({cp: n for cp, n, *_ in ALL}); fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (900, getattr(g, "xMin", 0) or 0) for n, g in glyphs.items()})
    fb.setupHorizontalHeader(ascent=800, descent=-100); fb.setupNameTable({"familyName": "DCC-EX-CYD Icons", "styleName": "Regular"})
    fb.setupOS2(sTypoAscender=800, sTypoDescender=-100, usWinAscent=800, usWinDescent=100); fb.setupPost(keepGlyphNames=False)
    fb.font.flavor = "woff2"; fb.font["head"].created = fb.font["head"].modified = 3800000000; fb.font.recalcTimestamp = False
    fb.save(f"{ROOT}/data/www/icons.woff2")
    # Browsers keep the font for a year, so its address changes whenever it does
    css = f"{ROOT}/data/www/app.css"
    old = open(css, encoding="utf8", newline="").read()
    new, n = re.subn(r"/icons\.woff2\?v=\w*", f"/icons.woff2?v={zlib.crc32(open(f'{ROOT}/data/www/icons.woff2', 'rb').read()):08x}", old)
    assert n == 1, "app.css no longer loads /icons.woff2?v="
    if new != old: open(css, "w", encoding="utf8", newline="").write(new)
    out = ["// Generated by tools/build_icons.py - do not edit. The same icons are in the device font (src/fonts/icons_18.c).", "export const ICONS = ["]
    for title, g in ICONS:
        out += [f"  // {title}"] + [f"  {{ icon: '{n}', label: '{l}', cp: 0x{cp:x} }}," for n, l, cp, _ in g]
    out += ["];", "", "export const ICON_BY_CP = new Map(ICONS.map(i => [i.cp, i]));", ""]
    open(f"{ROOT}/data/www/icons.js", "w", encoding="utf8", newline="\n").write("\n".join(out))


def preview(file, k=3, cols=12):
    items = [(l, bitmap(s)) for _, g in ICONS for _, l, _, s in g] + [(n, bitmap(s)) for _, n, s in MENU] + [(n, bitmap(s)) for _, n, _, s in STATUS]
    cw, ch = 118, 100
    im = Image.new("RGB", (cols * cw, -(-len(items) // cols) * ch), "#0f1216"); d = ImageDraw.Draw(im)
    for i, (l, m) in enumerate(items):
        x, y = i % cols * cw, i // cols * ch
        d.rounded_rectangle((x + 22, y + 6, x + 96, y + 76), 9, fill="#262d37")
        for r in range(18):
            for c in range(18):
                v = m[r][c] / 15
                if v: d.rectangle((x + 32 + c * k, y + 14 + r * k, x + 31 + c * k + k, y + 13 + r * k + k), fill=tuple(round(b + (255 - b) * v) for b in (38, 45, 55)))
        d.text((x + cw / 2, y + 87), l, fill="#a3adb8", anchor="mm", font_size=13)
    im.save(file)


if __name__ == "__main__":
    size = write_device("icons_18", DEVICE, [bitmap(i[3], 18, 15) for i in DEVICE], 18, 4, 20)
    for px, line in ((14, 16), (16, 18)):       # line heights match the text font's (tools/build_fonts.py)
        size += write_device(f"icons_ui_{px}", UI, [bitmap(i[3], px, 15) for i in UI], px, 4, line, f"overpass_{px + 1}")
    write_web()
    if len(sys.argv) > 1: preview(sys.argv[1])
    print(f"{len(ALL)} icons and {len(MENU)} menu symbols, about {size} bytes on the device, {os.path.getsize(ROOT + '/data/www/icons.woff2')} bytes for the web font")
