#! python 3
"""Shortest case for the 3.5" board, Adafruit 6310 ANO wheel and 103450 LiPo.

The wheel's board sits right against the screen's board, with its plug sockets facing
the sides, and the battery lies sideways behind it. A window in the battery's tray
reaches the plug, once the battery cover and battery are out.

Run in Rhino 8 with an empty document: it adds the case and mock-ups of the
parts inside it, checks them against each other, and exports the files to print.
All sizes in mm. y = 0 is the top edge (USB end) and y grows towards the handle;
z = 0 is the front face and z grows towards the back.
"""
import math
import os
import struct
import zlib
import System
import Rhino
import Rhino.Geometry as rg

# ---- Case ----
WIDTH = 59.5                      # the length follows from the battery, below
TOP_R, BOTTOM_R = 5.5, 7.0
THIN, THICK = 15.0, 25.4          # behind the screen, and in the handle
SWELL = (75.0, 109.0)             # where the back goes from thin to thick
WALL, GAP, FACE = 1.7, 0.3, 1.5
END_WALL = 2.4                    # bottom edge: thicker, as it holds the clips
# The back is one surface. Behind the screen it is flat with rounded edges; in the
# handle it is a full curve from side to side, starting GRIP_SIDE up from the face
BACK_R, GRIP_SIDE, GRIP_CURVE = 5.5, 14.0, 6.0    # curve: 2 = ellipse, more = squarer
HEEL_Z, HEEL_Y = 6.0, 6.0         # rounding of the bottom edge: height, length
FRONT_R = (0.9, 3.0)              # front edge rounding: at the screen, in the handle
SPLIT = 5.8                       # the halves meet level with the board's back
LIP, LIP_H, LIP_GAP = 0.8, 1.4, 0.12
# ---- Board, from the maker's drawing ----
PCB_W, PCB_L, PCB_R = 55.5, 101.5, 3.5
GLASS_L, GLASS_START = 84.96, 8.27
PICTURE_W, PICTURE_L, PICTURE_START = 48.96, 73.44, 16.38
HOLE_X, HOLE_Y, HOLE_D = 47.9, 94.5, 3.2
PCB_FRONT, PCB_BACK = 4.2, 5.8
USB_W, USB_H, USB_MID = 13.0, 7.6, 7.45   # opening for the body of the plug
# ---- Wheel: sizes from Adafruit's board drawing and C&K's TSWB datasheet ----
WHEEL_D, WHEEL_TOP_D, DIAL_D, SELECT_D = 34.4, 32.0, 22.9, 8.1
WHEEL_H, WHEEL_PINS = 6.0, 3.5    # above and below the seat on its board
WHEEL_W, WHEEL_L, WHEEL_T = 35.56, 40.64, 1.6
WHEEL_HOLE_X, WHEEL_HOLE_Y = 30.48, 35.56
PLUG_Y, PLUG_W, PLUG_OUT = -2.5, 6.0, 3.0   # socket middle from the wheel's, and room for the plug
WHEEL_PLUG_H = 2.95               # tallest part under the board
SUNK = 0.0                        # wheel's top level with the case's face
OPEN_D = 35.2
DISH_D, DISH_R = 0.7, 20.3        # shallow round hollow, so the thumb meets no edge
# ---- Battery 103450 sideways behind the wheel, in a tray of its own ----
# The cell is 50 wide; its protection board takes the last 2.5
BATT_W, BATT_H, BATT_T, BATT_SWELL = 52.5, 34.0, 10.0, 1.0
BATT_X, BATT_START = 0.6, 5.3     # middle, and distance past the screen's board
WHEEL_FRONT = SUNK + WHEEL_H      # front of the wheel's board
WHEEL_BACK = WHEEL_FRONT + WHEEL_T
TRAY_Z, TRAY_T = WHEEL_BACK + WHEEL_PLUG_H + 0.15, 0.8
BATT_Z = TRAY_Z + TRAY_T + 0.1
# ---- Power switch: placeholder, change to suit the real one ----
# In the right side (seen from the front), level with the surface. Down is on, so a
# thumb dropping back to the roller cannot switch off a throttle that is driving a train
SW_W, SW_T, SW_D, SW_MID, SW_Y = 12.0, 5.6, 6.5, 9.3, 89.0
SW_SLOT_W, SW_SLOT_H = 7.0, 3.5
SW_IN = 1.2                       # set in from the inside wall, clear of its curve
# ---- Screws: M2.5 x 8 self-tapping, from the back ----
POST_D, PILOT_D, CLEAR_D, HEAD_D = 7.0, 2.1, 2.9, 5.2
TIP = 1.0                         # bottom of the pilot holes
# ---- Pin holes for the board's buttons; x is seen from the back, letters beside them ----
BUTTONS = ((13.72, "R"), (-13.72, "B"))
BUTTON_Y, BUTTON_TOP = 3.26, 2.0  # from the board's edge; height is estimated
PIN_D, PIN_WALL = 2.0, 1.2        # a straightened paper clip is about 1
# ---- Battery cover: the whole back of the handle, down to just above the battery ----
# It hooks over a tongue at the bottom edge; two M2.5 x 8 screws above the battery hold it
COVER_Z, COVER_Y = 15.5, 95.0
COVER_GAP = 0.15
COVER_SCREW_X, COVER_SCREW_Y, COVER_SEAT = 13.5, 103.5, 19.0
BOSS_TOP = 17.0

HERE = os.path.dirname(os.path.abspath(__file__))
TOL = 0.001
TOP = WALL + GAP
BOARD_END = TOP + PCB_L
WHEEL_Y = BOARD_END + 0.4 + WHEEL_L / 2
BATT_Y = BOARD_END + BATT_START + BATT_H / 2
IN_END = WHEEL_Y + WHEEL_L / 2 + 0.54   # the wheel's board sets the length
IN_W, LENGTH = WIDTH - 2 * WALL, IN_END + END_WALL
HOLES = [(sx * HOLE_X / 2, TOP + PCB_L / 2 + sy * HOLE_Y / 2) for sy in (-1, 1) for sx in (-1, 1)]

WHEEL_HOLES = [(sx * WHEEL_HOLE_X / 2, WHEEL_Y + sy * WHEEL_HOLE_Y / 2) for sy in (-1, 1) for sx in (-1, 1)]


# ---- Solids ----
def outward(b):
    if b.SolidOrientation == rg.BrepSolidOrientation.Inward:
        b.Flip()
    if not b.IsSolid:
        raise RuntimeError("not solid")
    return b


def extrude(curve, vector):
    return outward(rg.Surface.CreateExtrusion(curve, vector).ToBrep().CapPlanarHoles(TOL))


def prism(w, y0, y1, z0, z1, r_top=0.0, r_bottom=None, x=0.0):
    """Upright block with rounded corners, centred on x."""
    r_bottom = r_top if r_bottom is None else r_bottom
    l, r, t, b, k = x - w / 2, x + w / 2, -y0, -y1, math.sqrt(0.5)
    c, first, last = rg.PolyCurve(), None, None
    for cx, cy, rad, dirs in (
            (r - r_top, t - r_top, r_top, ((1, 0), (k, k), (0, 1))),
            (l + r_top, t - r_top, r_top, ((0, 1), (-k, k), (-1, 0))),
            (l + r_bottom, b + r_bottom, r_bottom, ((-1, 0), (-k, -k), (0, -1))),
            (r - r_bottom, b + r_bottom, r_bottom, ((0, -1), (k, -k), (1, 0)))):
        a, m, e = [rg.Point3d(cx + d[0] * rad, cy + d[1] * rad, z0) for d in dirs]
        if last is not None:
            c.Append(rg.LineCurve(last, a))
        if rad > 0:
            c.Append(rg.ArcCurve(rg.Arc(a, m, e)))
        first, last = first or a, e
    c.Append(rg.LineCurve(last, first))
    return extrude(c, rg.Vector3d(0, 0, z1 - z0))


def block(x0, x1, y0, y1, z0, z1):
    return prism(x1 - x0, y0, y1, z0, z1, x=(x0 + x1) / 2)


def rod(x, y, d, z0, z1):
    return outward(rg.Cylinder(rg.Circle(rg.Plane(rg.Point3d(x, -y, z0), rg.Vector3d(0.8, 0.6, 0), rg.Vector3d(-0.6, 0.8, 0)), d / 2), z1 - z0).ToBrep(True, True))


def cross_rod(x0, x1, y, z, d):
    return outward(rg.Cylinder(rg.Circle(rg.Plane(rg.Point3d(x0, -y, z), rg.Vector3d.XAxis), d / 2), x1 - x0).ToBrep(True, True))


def side_shape(points, x0, x1):
    """A shape drawn from the side as (y, z) points, given width along x."""
    pts = [rg.Point3d(x0, -y, z) for y, z in points]
    return extrude(rg.PolylineCurve(pts + pts[:1]), rg.Vector3d(x1 - x0, 0, 0))


def solid(result, what):
    if result is None or len(result) != 1 or not result[0].IsSolid:
        raise RuntimeError("%s gave %s pieces" % (what, None if result is None else len(result)))
    return outward(result[0])


def cut(a, b, what):
    return solid(rg.Brep.CreateBooleanDifference(a, b, TOL), what)


def join(a, b, what):
    return solid(rg.Brep.CreateBooleanUnion([a, b], TOL), what)


def common(a, b, what):
    if all(b.IsPointInside(e.PointAtNormalizedLength(t), TOL, True) for e in a.Edges for t in (0, .5)):
        return a
    return solid(rg.Brep.CreateBooleanIntersection(a, b, TOL), what)


# ---- Outside shape ----
def back_curve(offset):
    y0, y1 = SWELL
    z0, z1, s = THIN - offset, THICK - offset, (y1 - y0) / 5
    P = lambda y, z: rg.Point3d(-100, -y, z)
    bend = rg.NurbsCurve.Create(False, 5, [P(y0, z0), P(y0 + s, z0), P(y0 + 2 * s, z0), P(y1 - 2 * s, z1), P(y1 - s, z1), P(y1, z1)])
    c = rg.PolyCurve()
    for part in (rg.LineCurve(P(-20, z0), P(y0, z0)), bend, rg.LineCurve(P(y1, z1), P(LENGTH + 20, z1))):
        c.Append(part)
    return c


def back_z(y, offset=0.0):
    hits = rg.Intersect.Intersection.CurvePlane(back_curve(offset), rg.Plane(rg.Point3d(0, -y, 0), rg.Vector3d.YAxis), TOL)
    return hits[0].PointA.Z


def ease(a, b, v):
    v = max(0.0, min(1.0, (v - a) / (b - a)))
    return v * v * v * (v * (6 * v - 15) + 10)


def arc_drop(e, reach, size):
    """How far a rounded end has fallen back, e from the end."""
    q = max(0.0, 1 - e / reach)
    return size * (1 - math.sqrt(1 - q * q))


def grip(inset):
    """Back and sides as one smooth solid, open-ended towards the front."""
    y0, y1 = inset, IN_END if inset else LENGTH
    heel_y = HEEL_Y - (LENGTH - y1)
    half, corner = WIDTH / 2 - inset, BACK_R - inset
    low, nv, nc = -5.0, 5, 22
    turn = [8 * (1 - math.cos(math.pi / 2 * i / 14)) for i in range(15)]
    n = int((y1 - y0 - 16) / 3.5)
    ys = [y0 + e for e in turn] + [y0 + 8 + (y1 - y0 - 16) * i / n for i in range(1, n)] + [y1 - e for e in reversed(turn)]
    pts = []
    for y in ys:
        top, bottom = y - y0, y1 - y
        w = half - arc_drop(top, TOP_R - inset, TOP_R - inset) - arc_drop(bottom, BOTTOM_R - inset, BOTTOM_R - inset)
        z = back_z(y, inset) - arc_drop(top, BACK_R - inset, BACK_R - 0.5 - inset) - arc_drop(bottom, heel_y, HEEL_Z - inset)
        k = ease(SWELL[0], SWELL[1], y)
        side = (THIN - BACK_R) * (1 - k) + GRIP_SIDE * k
        right = [(w, low + (side - low) * i / nv) for i in range(nv)]
        for i in range(nc + 1):
            t = i / nc
            g = min(1.0, t / 0.6) * math.pi / 2          # screen: rounded edge, then flat
            sx = w - corner + corner * math.cos(g) ** (2 / 2.2) if t <= 0.6 else (w - corner) * (1 - t) / 0.4
            sz = side + (z - side) * math.sin(g) ** (2 / 2.2)
            g = t * math.pi / 2                          # handle: one curve
            hx, hz = w * max(0.0, math.cos(g)) ** (2 / GRIP_CURVE), side + (z - side) * math.sin(g) ** (2 / GRIP_CURVE)
            right.append((sx * (1 - k) + hx * k, sz * (1 - k) + hz * k))
        row = right + [(-x, v) for x, v in reversed(right[:-1])]
        pts += [rg.Point3d(x, -y, v) for x, v in row]
    return loft(pts, len(ys))


def loft(pts, rows):
    """Smooth surface over rows of points, closed off flat at the ends and base."""
    skin = rg.NurbsSurface.CreateFromPoints(pts, rows, len(pts) // rows, 3, 3)
    ends = [skin.IsoCurve(1, skin.Domain(0)[i]) for i in (0, 1)]
    rails = [skin.IsoCurve(0, skin.Domain(1)[i]) for i in (0, 1)]
    lines = [rg.LineCurve(c.PointAtStart, c.PointAtEnd) for c in ends]
    faces = [skin.ToBrep()]
    for loop in ([ends[0], lines[0]], [ends[1], lines[1]], rails + lines):
        flat = rg.Brep.CreatePlanarBreps(rg.Curve.JoinCurves(loop, TOL), TOL)
        faces.append(solid_face(flat))
    return solid(rg.Brep.JoinBreps(faces, 0.005), "smooth shape")


def solid_face(found):
    if not found or len(found) != 1:
        raise RuntimeError("end of the grip is not flat")
    return found[0]


def face_block():
    """Outside of the front half, its edge rounding growing towards the handle."""
    base, nv, nc, nf = SPLIT + 3, 5, 10, 8
    turn = [8 * (1 - math.cos(math.pi / 2 * i / 18)) for i in range(19)]
    n = int((LENGTH - 16) / 3.5)
    ys = turn + [8 + (LENGTH - 16) * i / n for i in range(1, n)] + [LENGTH - e for e in reversed(turn)]
    pts = []
    for y in ys:
        e = min(y, LENGTH - y)
        size = FRONT_R[0] + (FRONT_R[1] - FRONT_R[0]) * ease(94, 118, y)
        w = WIDTH / 2 - arc_drop(y, TOP_R, TOP_R) - arc_drop(LENGTH - y, BOTTOM_R, BOTTOM_R)
        z = arc_drop(e, size, size)
        left = max(size - z, 0.0)                       # shrinks to nothing at the ends
        right = [(w, base + (size - base) * i / nv) for i in range(nv)]
        right += [(w - size + size * math.cos(math.pi / 2 * i / nc), size - left * math.sin(math.pi / 2 * i / nc)) for i in range(nc + 1)]
        right += [((w - size) * (1 - i / nf), z) for i in range(1, nf + 1)]
        pts += [rg.Point3d(x, -y, v) for x, v in right + [(-x, v) for x, v in reversed(right[:-1])]]
    return loft(pts, len(ys))


def dish():
    """Shallow round hollow with the wheel in its middle."""
    inner = OPEN_D / 2 - 1
    edge = [rg.Point3d(DISH_R - (DISH_R - inner) * i / 16, 0, -0.02 + (DISH_D + 0.02) * (3 * (i / 16) ** 2 - 2 * (i / 16) ** 3)) for i in range(17)]
    outline = rg.PolyCurve()
    outline.Append(rg.PolylineCurve([rg.Point3d(0, 0, -5), rg.Point3d(DISH_R, 0, -5), edge[0]]))
    outline.Append(rg.Curve.CreateInterpolatedCurve(edge, 3))
    outline.Append(rg.LineCurve(edge[-1], rg.Point3d(0, 0, DISH_D)))
    b = rg.RevSurface.Create(outline, rg.Line(rg.Point3d(0, 0, 0), rg.Point3d(0, 0, 1))).ToBrep()
    b.Translate(0, -WHEEL_Y, 0)
    return outward(b)


# ---- Printed parts ----
def lip(gap, height):
    """Ring that lines the halves up, open at the USB plug."""
    i = WALL - LIP - gap
    ring = prism(WIDTH - 2 * i, i, LENGTH - i, SPLIT - 0.5, SPLIT + height, TOP_R - i, BOTTOM_R - i)
    return ring


def make_front():
    outer = face_block()
    inner = prism(IN_W, WALL, IN_END, FACE, 40, TOP_R - WALL, BOTTOM_R - WALL)
    f = cut(outer, block(-50, 50, -20, LENGTH + 20, SPLIT, 60), "front half")
    f = cut(f, inner, "front inside")
    ring = lip(0, LIP_H)
    ring = cut(ring, prism(IN_W, WALL, IN_END, 0, 30, TOP_R - WALL, BOTTOM_R - WALL), "lip inside")
    f = join(f, ring, "lip")
    f = cut(f, prism(PCB_W + 2 * GAP, TOP + GLASS_START - GAP, TOP + GLASS_START + GLASS_L + GAP, -5, 5), "glass")
    f = cut(f, prism(USB_W, -5, WALL + 0.5, USB_MID - USB_H / 2, 20), "usb")
    f = join(f, rod(0, WHEEL_Y, 38, 0.75, 2.4), "skin")
    # Posts for the wheel's board, M2.5 x 5 screws from behind
    for x, y in WHEEL_HOLES:
        f = join(f, rod(x, y, 5.4, 1.0, WHEEL_FRONT), "wheel post")
        f = cut(f, rod(x, y, PILOT_D, 2.3, 20), "wheel pilot")
    # Screw posts, through the board's own holes
    for i, (x, y) in enumerate(HOLES):
        f = join(f, common(rod(x, y, POST_D, FACE / 2, PCB_FRONT), outer, "post trim"), "post %d" % i)
        f = cut(f, rod(x, y, PILOT_D, TIP, 20), "pilot %d" % i)
    # Clips in the bottom edge
    for x in (-17, 17):
        f = cut(f, block(x - 6, x + 6, IN_END - 1, LENGTH + 1, SPLIT, 20), "clip slits")
        y = IN_END + 0.9
        f = join(f, side_shape([(IN_END, 5), (y, 5), (y, 10.5), (y + 0.4, 10.8), (y + 0.4, 11.2), (y, 12), (y, 12.5), (IN_END, 12.5)], x - 5, x + 5), "clip")
    f = cut(f, dish(), "hollow")
    f = cut(f, rod(0, WHEEL_Y, OPEN_D, -5, 5), "wheel opening")
    return f


def make_back():
    outer, inner = grip(0), grip(WALL)
    b = cut(outer, block(-50, 50, -20, LENGTH + 20, -10, SPLIT), "back half")
    b = cut(b, inner, "back inside")
    b = cut(b, block(-50, 50, COVER_Y, LENGTH + 20, COVER_Z, 40), "cover opening")
    b = cut(b, lip(LIP_GAP, LIP_H + 0.2), "lip groove")
    # Tray that keeps the battery off the wheel's solder pins
    tray = block(-40, 40, BOARD_END + 1.5, IN_END + 0.5, TRAY_Z, TRAY_Z + TRAY_T)
    # Shelves for the cover's screws, open between them over the antenna and for the leads
    for x0, x1, y0 in ((-40, -10, SW_Y + SW_W / 2 + 0.3), (10, 40, COVER_Y + 0.4)):
        tray = join(tray, block(x0, x1, y0, BOARD_END + 2, TRAY_Z, TRAY_Z + TRAY_T), "shelf")
    # Window over the wheel's plug
    y = WHEEL_Y + PLUG_Y
    tray = cut(tray, prism(12.5, y - 5.5, y + 5.5, TRAY_Z - 1, TRAY_Z + 2, 1.5, x=19.25), "plug window")
    b = join(b, common(tray, grip(WALL - 0.5), "tray trim"), "tray")
    for s in (-1, 1):
        x0, x1 = sorted((s * 11, s * 20))
        b = join(b, block(x0, x1, BATT_Y - BATT_H / 2 - 1.2, BATT_Y - BATT_H / 2 - 0.2, TRAY_Z + 0.2, TRAY_Z + 5), "battery stop")
        b = join(b, block(x0, x1, IN_END - 2.0, IN_END - 0.8, TRAY_Z + 0.2, TRAY_Z + 5), "battery stop")
    for x in (-17, 17):
        y = IN_END + 1.02
        b = cut(b, side_shape([(IN_END - 1, 5), (y, 5), (y, 10.35), (y + 0.4, 10.65), (y + 0.4, 11.35), (y, 12.15), (y, 12.8), (IN_END - 1, 12.8)], x - 5.3, x + 5.3), "clip slot")
    b = cut(b, prism(USB_W, -5, WALL + 0.5, 0, USB_MID + USB_H / 2, 0), "usb")
    for i, (x, y) in enumerate(HOLES):
        head = TIP + 0.3 + 8             # 8 mm screws, tip just short of the bottom
        # The lower two stop at the shelf: they are under the battery cover
        post = join(rod(x, y, 6.2, SPLIT, 10), rod(x, y, HEAD_D + 3.2, head - 0.9, TRAY_Z + 0.4 if y > COVER_Y else 40), "screw tube")
        b = join(b, common(post, outer, "tube trim"), "tube %d" % i)
        b = cut(b, rod(x, y, CLEAR_D, 0, 40), "screw hole")
        b = cut(b, rod(x, y, HEAD_D, head, 40), "screw head")
    # Ledge under the cover's straight edge
    for y0, y1, w, over, under in ((COVER_Y - 2, COVER_Y - 0.1, 16, WALL - 0.4, WALL + 1.3), (COVER_Y - 0.6, COVER_Y + 1.4, 15.8, WALL + 0.12, WALL + 1.2)):
        ledge = cut(common(grip(over), block(-w, w, y0, y1, COVER_Z, 40), "ledge"), grip(under), "ledge inside")
        b = join(b, ledge, "ledge")
    # Ridges that keep the sides in line with the cover
    for x0, x1 in ((-40, -20), (20, 40)):
        ridge = cut(common(grip(WALL - LIP), block(x0, x1, 113, 136, COVER_Z - 0.5, COVER_Z + 0.8), "ridge"), inner, "ridge inside")
        b = join(b, ridge, "ridge")
    # Tongue the cover hooks over
    y, z = IN_END, COVER_Z
    b = join(b, side_shape([(y + 0.45, z - 4), (y + 0.45, z + 1.2), (y + 1.1, z + 1.75), (y + 1.1, z + 2.1), (y + 0.5, z + 2.8), (y - 1, z + 2.8), (y - 1, z - 2), (y + 0.2, z - 4)], -9, 9), "tongue")
    for x in (-COVER_SCREW_X, COVER_SCREW_X):
        b = join(b, rod(x, COVER_SCREW_Y, 5.4, TRAY_Z + 0.1, BOSS_TOP), "cover boss")
        b = cut(b, rod(x, COVER_SCREW_Y, PILOT_D, COVER_SEAT - 8.6, 40), "cover pilot")
    # Power switch, held between two walls
    y0, y1 = SW_Y - SW_W / 2 - 0.2, SW_Y + SW_W / 2 + 0.2
    deep = -WIDTH / 2 + WALL + SW_IN + SW_D
    for a, c in ((y0 - 1.2, y0), (y1, y1 + 1.2)):
        b = join(b, common(block(-WIDTH / 2 + 1, deep, a, c, SPLIT + LIP_H + 0.3, COVER_Z - 1), outer, "trim"), "switch wall")
    b = cut(b, block(-40, -WIDTH / 2 + WALL + SW_IN + 0.5, SW_Y - SW_SLOT_W / 2, SW_Y + SW_SLOT_W / 2, SW_MID - SW_SLOT_H / 2, SW_MID + SW_SLOT_H / 2), "switch slot")
    b = join(b, cross_rod(-WIDTH / 2 - 0.4, -WIDTH / 2 + 0.5, SW_Y + SW_SLOT_W / 2 + 1.8, SW_MID, 1.6), "dot")
    for x, letter in BUTTONS:
        y, z = TOP + BUTTON_Y, PCB_BACK + BUTTON_TOP + 0.8
        b = join(b, common(rod(x, y, PIN_D + 2 * PIN_WALL, z, 40), outer, "trim"), "pin tube")
        b = cut(b, rod(x, y, PIN_D, 0, 40), "pin hole")
        for shape in letter_shapes(letter, x, y + 7.2, THIN - 0.4):
            b = cut(b, shape, "letter")
    for i in range(7):
        y = 24 + 8 * i
        b = cut(b, prism(30, y, y + 2, THIN - WALL - 1, 40, 0.99), "vent")
    return b


def make_cover():
    outer, inner = grip(0), grip(WALL)
    c = cut(outer, inner, "cover inside")
    c = common(c, block(-50, 50, COVER_Y + COVER_GAP, LENGTH + 20, COVER_Z, 40), "cover")
    for x0, x1 in ((-40, -20), (20, 40)):
        c = cut(c, common(grip(WALL - LIP - LIP_GAP), block(x0, x1, 112.7, 136.3, 0, COVER_Z + 1), "groove"), "groove")
    y, z = IN_END, COVER_Z
    c = cut(c, side_shape([(y - 3, z - 1), (y + 0.6, z - 1), (y + 0.6, z + 1.05), (y + 1.25, z + 1.6), (y + 1.25, z + 2.25), (y + 0.65, z + 3), (y - 3, z + 3)], -9.3, 9.3), "hook")
    for x in (-COVER_SCREW_X, COVER_SCREW_X):
        tube = common(rod(x, COVER_SCREW_Y, HEAD_D + 3, BOSS_TOP + 0.05, 40), outer, "tube trim")
        c = join(c, tube, "cover tube")
        c = cut(c, rod(x, COVER_SCREW_Y, CLEAR_D, 0, 40), "cover screw hole")
        c = cut(c, rod(x, COVER_SCREW_Y, HEAD_D, COVER_SEAT, 40), "cover screw head")
    return c


# ---- Mock-ups ----
def make_parts():
    R, B = System.Drawing.Color.FromArgb, block
    pcb = prism(PCB_W, TOP, BOARD_END, PCB_FRONT, PCB_BACK, PCB_R)
    for x, y in HOLES:
        pcb = cut(pcb, rod(x, y, HOLE_D, 0, 10), "board hole")
    e, pb = PCB_W / 2, PCB_BACK
    side = lambda right, y, length: (B(e - 5, e, y - length / 2, y + length / 2, pb, pb + 4.2) if right else B(-e, -e + 5, y - length / 2, y + length / 2, pb, pb + 4.2))
    a = BOARD_END                          # antenna end of the board
    plugs = [side(True, a - 17.4 - d, 6.5) for d in (0, 20, 38.93, 54.66)] + [side(False, TOP + 25.48 + d, 6.5) for d in (14.54, 32.41)]
    # The battery's socket faces the middle of the board; + is the pin nearer the antenna
    bat = TOP + 25.48
    plugs.append(B(-e + 2.5, -e + 7.2, bat - 4, bat + 4, pb, pb + 4.2))
    wy, f0, f1 = WHEEL_Y, WHEEL_FRONT, WHEEL_BACK
    top = SUNK
    ring = join(rod(0, wy, WHEEL_D, top + 2.6, f0), rod(0, wy, WHEEL_TOP_D, top + 0.4, f0), "ring")
    ring = cut(ring, rod(0, wy, DIAL_D + 0.5, -5, top + 3), "ring middle")
    dial = cut(rod(0, wy, DIAL_D, top, top + 3), rod(0, wy, SELECT_D + 0.4, -5, top + 1.5), "dial")
    dots = [rod(9.7 * math.cos(math.pi * i / 8), wy + 9.7 * math.sin(math.pi * i / 8), 0.7, top - 0.1, top + 0.1) for i in range(16)]
    arrows = []
    for q in range(4):
        tri = rg.PolylineCurve([rg.Point3d(-1.3, 12.9, top + 0.3), rg.Point3d(1.3, 12.9, top + 0.3), rg.Point3d(0, 14.9, top + 0.3), rg.Point3d(-1.3, 12.9, top + 0.3)])
        a4 = extrude(tri, rg.Vector3d(0, 0, 0.3))
        a4.Rotate(q * math.pi / 2, rg.Vector3d.ZAxis, rg.Point3d(0, 0, 0))
        a4.Translate(0, -wy, 0)
        arrows.append(a4)
    wheel_board = prism(WHEEL_W, wy - WHEEL_L / 2, wy + WHEEL_L / 2, f0, f1, 2.5)
    for x, y in WHEEL_HOLES:
        wheel_board = cut(wheel_board, rod(x, y, 2.7, 0, 20), "wheel board hole")
    h, py = WHEEL_W / 2, wy + PLUG_Y
    sockets = [B(h - 4.3, h, py - 3, py + 3, f1, f1 + WHEEL_PLUG_H), B(-h, -h + 4.3, wy - 0.5, wy + 5.5, f1, f1 + WHEEL_PLUG_H)]
    wheel_plug = B(h, h + PLUG_OUT, py - 2.5, py + 2.5, f1 + 0.4, f1 + 2.6)
    wheel_pins = [rod(9.3 * math.cos(t), wy + 9.3 * math.sin(t), 0.9, f1, f0 + WHEEL_PINS) for t in (0.6, 2.2, 3.8, 5.4)]
    wheel_screws = [rod(x, y, 4.5, f1, f1 + 1.7) for x, y in WHEEL_HOLES]
    bz, by0, by1 = BATT_Z, BATT_Y - BATT_H / 2, BATT_Y + BATT_H / 2
    sx = -WIDTH / 2 + WALL + SW_IN
    return [
        ("Board", R(30, 110, 70), [pcb]),
        ("Board glass", R(18, 20, 24), [prism(PCB_W, TOP + GLASS_START, TOP + GLASS_START + GLASS_L, 0, PCB_FRONT, 1)]),
        ("Board metal", R(185, 190, 196), [prism(18, a - 25.5, a, pb, pb + 3.2, 0.5), B(-4.5, 4.5, TOP - 0.3, TOP + 7, pb, pb + 3.2)]),
        ("Board connectors", R(235, 232, 220), plugs + [B(s * (e - 14.03) - 2, s * (e - 14.03) + 2, TOP + 0.5, TOP + 4, pb, pb + 2) for s in (-1, 1)]),
        ("Wheel ring", R(30, 32, 36), [ring]),
        ("Wheel", R(60, 64, 72), [dial, rod(0, wy, SELECT_D, top + 0.1, top + 1.5)]),
        ("Wheel marks", R(215, 218, 224), dots + arrows),
        ("Wheel board", R(28, 34, 46), [wheel_board]),
        ("Wheel connectors", R(235, 232, 220), sockets + [wheel_plug]),
        ("Wheel pins", R(214, 178, 90), wheel_pins + wheel_screws),
        ("Battery", R(110, 160, 215), [prism(BATT_W - 2.5, by0, by1, bz, bz + BATT_T, 2, x=BATT_X - 1.25)]),
        ("Battery protection", R(225, 180, 60), [B(BATT_X + BATT_W / 2 - 2.5, BATT_X + BATT_W / 2, BATT_Y - 14, BATT_Y + 14, bz + 2, bz + 8)]),
        ("Battery plugs", R(225, 222, 210), [B(-e + 7.2, -e + 12, bat - 2.5, bat + 2.5, pb + 0.3, pb + 3.7),
                                            B(17.3, 23.8, 96.5, 106.5, bz, bz + 4.5)]),
        ("Power switch", R(40, 42, 46), [B(sx, sx + SW_D, SW_Y - SW_W / 2, SW_Y + SW_W / 2, SW_MID - SW_T / 2, SW_MID + SW_T / 2),
                                         B(-WIDTH / 2, sx, SW_Y, SW_Y + 3, SW_MID - 1.4, SW_MID + 1.4)]),
    ]


# ---- Output ----
def to_mesh(brep):
    mp = rg.MeshingParameters(0.6)
    mp.Tolerance, mp.MaximumEdgeLength, mp.RefineGrid = 0.02, 8, True
    m = rg.Mesh()
    for part in rg.Mesh.CreateFromBrep(brep, mp):
        m.Append(part)
    m.Faces.ConvertQuadsToTriangles()
    m.FaceNormals.ComputeFaceNormals()
    return m


def write_stl(brep, path, drop):
    m = to_mesh(brep)
    with open(path, "wb") as f:
        f.write(b"DCC-EX throttle case, mm".ljust(80) + struct.pack("<I", m.Faces.Count))
        for i in range(m.Faces.Count):
            n, t = m.FaceNormals[i], m.Faces[i]
            v = [n.X, n.Y, n.Z]
            for k in (t.A, t.B, t.C):
                q = m.Vertices[k]
                v += [q.X, q.Y, q.Z - drop]
            f.write(struct.pack("<12fH", *v, 0))


def save_model(items, path):
    """Rhino's own save adds the user's name and folders, so write only the model."""
    f = Rhino.FileIO.File3dm()
    f.Settings.ModelUnitSystem = Rhino.UnitSystem.Millimeters
    f.Settings.ModelAbsoluteTolerance = TOL

    def attributes(name, colour):
        a = Rhino.DocObjects.ObjectAttributes()
        a.LayerIndex, a.Name, a.WireDensity = f.AllLayers.AddLayer(name, colour), name, -1
        return a

    for name, colour, breps in items:
        a = attributes(name, colour)
        for b in breps:
            f.Objects.AddBrep(b, a)
    picture = Rhino.DocObjects.Material()
    picture.Name = "Screen"
    picture.SetBitmapTexture("screen.png")          # found beside the model
    f.AllMaterials.Add(picture)
    a = attributes("Screen picture", System.Drawing.Color.FromArgb(90, 120, 160))
    a.MaterialSource, a.MaterialIndex = Rhino.DocObjects.ObjectMaterialSource.MaterialFromObject, 0
    size = rg.Interval(0, PICTURE_W), rg.Interval(0, PICTURE_L)
    f.Objects.AddSurface(rg.PlaneSurface(picture_plane(), *size), a)
    done = f.Write(path, 8)
    remove_name(path, System.Environment.UserName)
    return done


def remove_name(path, name):
    """Rhino stamps the user's name into every file; swap it for a neutral one."""
    data = bytearray(open(path, "rb").read())
    old, new = name.encode("utf-16-le"), "DCC-EX user".ljust(len(name))[:len(name)].encode("utf-16-le")

    def walk(at, end):
        while at + 12 <= end:
            code, size = struct.unpack_from("<Iq", data, at)
            if code & 0x80000000:                    # a short value, no contents
                at += 12
                continue
            first, last = at + 12, at + 12 + size
            if code == 0x10000014:                   # table of properties
                walk(first, last)
                return
            if code in (0x20008021, 0x20008027):     # revision history, file name
                data[first:last - 4] = data[first:last - 4].replace(old, new)
                struct.pack_into("<I", data, last - 4, zlib.crc32(bytes(data[first:last - 4])))
            at = last

    start = 32                                       # after the version line
    walk(start, len(data))
    if old in data:
        raise RuntimeError("the user's name is still in " + path)
    with open(path, "wb") as f:
        f.write(data)


def letter_shapes(text, x, y, z):
    """Letters 3.4 high, centred on x, y, read from the back."""
    loops = rg.Curve.CreateTextOutlines(text, "Arial", 3.4, 1, True, rg.Plane(rg.Point3d(0, 0, z), rg.Vector3d.ZAxis), 1, TOL)
    box = rg.BoundingBox.Empty
    for c in loops:
        box.Union(c.GetBoundingBox(True))
    for c in loops:
        c.Translate(x - box.Center.X, -y - box.Center.Y, 0)
    up = rg.LineCurve(rg.Point3d(0, 0, 0), rg.Point3d(0, 0, 3))
    return [outward(f.Faces[0].CreateExtrusion(up, True)) for f in rg.Brep.CreatePlanarBreps(loops, TOL)]


def picture_plane():
    """Seen from the front, so x runs the other way."""
    corner = rg.Point3d(PICTURE_W / 2, -(TOP + PICTURE_START + PICTURE_L), -0.05)
    return rg.Plane(corner, -rg.Vector3d.XAxis, rg.Vector3d.YAxis)


def overlap(a, b):
    r = rg.Brep.CreateBooleanIntersection(a, b, TOL)
    return sum(abs(rg.VolumeMassProperties.Compute(x).Volume) for x in r) if r else 0.0


def main():
    doc = Rhino.RhinoDoc.ActiveDoc
    log = []
    doc.AdjustModelUnitSystem(Rhino.UnitSystem.Millimeters, False)
    front, back, cover = make_front(), make_back(), make_cover()
    parts = make_parts()

    def add(name, colour, breps):
        layer = Rhino.DocObjects.Layer()
        layer.Name, layer.Color = name, colour
        layer.RenderMaterialIndex = -1
        a = Rhino.DocObjects.ObjectAttributes()
        a.WireDensity = -1
        known = doc.Layers.FindName(name)
        a.LayerIndex, a.Name = known.Index if known else doc.Layers.Add(layer), name
        if a.LayerIndex < 0:
            raise RuntimeError("could not make layer " + name)
        for b in breps:
            doc.Objects.AddBrep(b, a)
        return a

    grey = System.Drawing.Color.FromArgb(88, 98, 110)
    add("Case front", grey, [front])
    add("Case back", System.Drawing.Color.FromArgb(66, 74, 84), [back])
    add("Case cover", System.Drawing.Color.FromArgb(84, 92, 104), [cover])
    # Written before the mock-ups are added, so it holds just the case
    Rhino.FileIO.FileStp.Write(os.path.join(HERE, "Compact wheel case.step"), doc, Rhino.FileIO.FileStpWriteOptions())
    for name, colour, breps in parts:
        attr = add(name, colour, breps)
        if name == "Board glass":
            doc.Objects.AddPictureFrame(picture_plane(), os.path.join(HERE, "..", "remote case", "screen.png"), False, PICTURE_W, PICTURE_L, True, True)

    write_stl(front, os.path.join(HERE, "Compact wheel case front.stl"), 0)
    write_stl(back, os.path.join(HERE, "Compact wheel case back.stl"), SPLIT)
    write_stl(cover, os.path.join(HERE, "Compact wheel case cover.stl"), COVER_Z)

    for label, b in (("front", front), ("back", back), ("cover", cover)):
        box = b.GetBoundingBox(True)
        log.append("%s: valid %s, solid %s, size %.1f x %.1f x %.1f, volume %.1f cm3" % (
            label, b.IsValid, b.IsSolid, *(box.Max - box.Min), rg.VolumeMassProperties.Compute(b).Volume / 1000))
    below = cut(front, block(-50, 50, -20, LENGTH + 20, SPLIT - 0.6, 60), "face only")
    poke = rg.Brep.CreateBooleanDifference(below, face_block(), TOL) or []
    log.append("front poking out of its own shape: %.3f mm3" % sum(abs(rg.VolumeMassProperties.Compute(x).Volume) for x in poke))
    for what, p, q in (("front with back", front, back), ("front with cover", front, cover), ("back with cover", back, cover)):
      for r in rg.Brep.CreateBooleanIntersection(p, q, TOL) or []:
        box = r.GetBoundingBox(True)
        log.append("CLASH " + what + ": x %.2f..%.2f, y %.2f..%.2f, z %.2f..%.2f" % (
            box.Min.X, box.Max.X, -box.Max.Y, -box.Min.Y, box.Min.Z, box.Max.Z))
    for name, _, breps in parts:
        for label, case in (("front", front), ("back", back), ("cover", cover)):
            v = sum(overlap(case, b) for b in breps)
            if v > 0.001:
                log.append("CLASH %s with %s: %.3f mm3" % (name, label, v))
                for b in breps:
                    for hit in rg.Brep.CreateBooleanIntersection(case, b, TOL) or []:
                        box = hit.GetBoundingBox(True)
                        log.append("   x %.1f..%.1f, y %.1f..%.1f, z %.1f..%.1f" % (box.Min.X, box.Max.X, -box.Max.Y, -box.Min.Y, box.Min.Z, box.Max.Z))
    for i, (n1, _, p1) in enumerate(parts):
        for n2, _, p2 in parts[i + 1:]:
            if n1.split()[0] == n2.split()[0]:
                continue
            v = sum(overlap(p, q) for p in p1 for q in p2)
            if v > 0.001:
                log.append("CLASH %s with %s: %.3f mm3" % (n1, n2, v))
    grown = prism(40, BATT_Y - BATT_H / 2 + 5, BATT_Y + BATT_H / 2 - 5, BATT_Z, BATT_Z + BATT_T + BATT_SWELL, 2)   # swells in the middle
    log.append("length %.1f, below the wheel %.1f" % (LENGTH, LENGTH - WHEEL_Y - WHEEL_D / 2))
    path = prism(BATT_W, BATT_Y - BATT_H / 2, BATT_Y + BATT_H / 2, BATT_Z, 40, 2, x=BATT_X)
    log.append("lifting the battery out: touches back %.3f, front %.3f mm3" % (overlap(back, path), overlap(front, path)))
    for hit in rg.Brep.CreateBooleanIntersection(back, grown, TOL) or []:
        box = hit.GetBoundingBox(True)
        log.append("   swollen: x %.1f..%.1f, y %.1f..%.1f, z %.1f..%.1f" % (box.Min.X, box.Max.X, -box.Max.Y, -box.Min.Y, box.Min.Z, box.Max.Z))
    log.append("swollen battery: front %.3f, back %.3f, cover %.3f mm3" % (overlap(front, grown), overlap(back, grown), overlap(cover, grown)))
    # Balance: weights in grams. All but the printed parts are guesses until weighed
    weights = [(35.0, TOP + 0.5 * PCB_L), (20.0, TOP + 0.5 * PCB_L), (38.0, BATT_Y), (12.0, WHEEL_Y), (2.0, SW_Y)]
    for b in (front, back, cover):
        v = rg.VolumeMassProperties.Compute(b)
        weights.append((v.Volume / 1000 * 1.27, -v.Centroid.Y))
    total = sum(a for a, _ in weights)
    at = sum(a * y for a, y in weights) / total
    log.append("%.0f g, balances %.0f mm from the bottom, %.0f mm above the wheel's middle" % (total, LENGTH - at, WHEEL_Y - at))
    halves = [("Case front", grey, [front]), ("Case back", System.Drawing.Color.FromArgb(66, 74, 84), [back]),
              ("Case cover", System.Drawing.Color.FromArgb(84, 92, 104), [cover])]
    log.append("saved %s" % save_model(halves + parts, os.path.join(HERE, "Compact wheel case.3dm")))
    return "\n".join(log)


try:
    report = main()
except Exception:
    import traceback
    report = traceback.format_exc()
print(report)
with open(os.path.join(HERE, "compact wheel case report.txt"), "w") as f:
    f.write(report + "\n")
