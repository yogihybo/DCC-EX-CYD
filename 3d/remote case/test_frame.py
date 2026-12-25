#! python 3
"""Thin test frame for the remote style case, 3.5" board. Run in Rhino 8.

Checks the board, glass, screw holes, USB plug and roller before the real case
is printed. Prints face down with no supports. All sizes in mm.
y = 0 is the top edge (USB end), z = 0 is the front face.
"""
import os
import struct
import Rhino
import Rhino.Geometry as rg

# Case
WIDTH, LENGTH = 59.5, 162.0
TOP_R, BOTTOM_R = 5.5, 13.0
WALL, GAP = 1.7, 0.3          # side wall, clearance around the board
FACE = 1.5                    # thickness of the front face
# Board, from the maker's drawing
PCB_W, PCB_L, PCB_R = 55.5, 101.5, 3.5
GLASS_L, GLASS_START = 84.96, 8.27
HOLE_X, HOLE_Y = 47.9, 94.5
PCB_FRONT, PCB_BACK = 4.2, 5.8  # below the glass
PIN_D, POST_D = 2.9, 6.0
USB_W, USB_Z = 13.0, 3.6      # notch for the body of the plug
# Roller, sizes found online: measure the real one
ROLLER_W, ROLLER_H, ROLLER_GAP = 36.0, 15.0, 0.3
ROLLER_Y = WALL + GAP + PCB_L + 9.5

HERE = os.path.dirname(os.path.abspath(__file__))
doc = Rhino.RhinoDoc.ActiveDoc
TOL = 0.001


def prism(w, y_top, y_bottom, z0, z1, r_top=0.0, r_bottom=None, x=0.0):
    """Upright block with rounded corners."""
    r_bottom = r_top if r_bottom is None else r_bottom
    l, r, t, b = x - w / 2, x + w / 2, -y_top, -y_bottom
    P = lambda px, py: rg.Point3d(px, py, z0)
    c = rg.PolyCurve()
    k = 2 ** 0.5 / 2
    corners = [  # centre x, centre y, radius, start and end directions
        (r - r_top, t - r_top, r_top, (1, 0), (k, k), (0, 1)),
        (l + r_top, t - r_top, r_top, (0, 1), (-k, k), (-1, 0)),
        (l + r_bottom, b + r_bottom, r_bottom, (-1, 0), (-k, -k), (0, -1)),
        (r - r_bottom, b + r_bottom, r_bottom, (0, -1), (k, -k), (1, 0)),
    ]
    first = last = None
    for cx, cy, rad, *dirs in corners:
        a, m, e = [P(cx + d[0] * rad, cy + d[1] * rad) for d in dirs]
        if last is not None:
            c.Append(rg.LineCurve(last, a))
        if rad > 0:
            c.Append(rg.ArcCurve(rg.Arc(a, m, e)))
        first, last = first or a, e
    c.Append(rg.LineCurve(last, first))
    brep = rg.Surface.CreateExtrusion(c, rg.Vector3d(0, 0, z1 - z0)).ToBrep().CapPlanarHoles(TOL)
    if brep.SolidOrientation == rg.BrepSolidOrientation.Inward:
        brep.Flip()
    return brep


def cylinder(x, y, d, z0, z1):
    circle = rg.Circle(rg.Plane(rg.Point3d(x, -y, z0), rg.Vector3d.ZAxis), d / 2)
    return rg.Cylinder(circle, z1 - z0).ToBrep(True, True)


def one(result, what):
    if result is None or len(result) != 1 or not result[0].IsSolid:
        raise RuntimeError("%s did not give one solid" % what)
    return result[0]


def build():
    top = WALL + GAP                       # top end of the board
    pocket_end = top + PCB_L + GAP
    inner = PCB_W + 2 * GAP
    body = prism(WIDTH, 0, LENGTH, 0, PCB_BACK, TOP_R, BOTTOM_R)
    cuts = [
        prism(inner, WALL, pocket_end, FACE, 20, PCB_R + GAP),
        prism(inner, top + GLASS_START - GAP, top + GLASS_START + GLASS_L + GAP, -5, 20),
        prism(WIDTH - 2 * WALL, pocket_end + WALL, LENGTH - WALL, FACE, 20, 1.0, BOTTOM_R - WALL),
        prism(ROLLER_W + 2 * ROLLER_GAP, ROLLER_Y - ROLLER_H / 2 - ROLLER_GAP,
              ROLLER_Y + ROLLER_H / 2 + ROLLER_GAP, -5, 20),
        prism(USB_W, -5, WALL + 1, USB_Z, 20),
    ]
    for i, cut in enumerate(cuts):
        body = one(rg.Brep.CreateBooleanDifference(body, cut, TOL), "cut %d" % i)
    mid = top + PCB_L / 2
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * HOLE_X / 2, mid + sy * HOLE_Y / 2
            for d, z in ((POST_D, PCB_FRONT), (PIN_D, PCB_BACK)):
                body = one(rg.Brep.CreateBooleanUnion([body, cylinder(x, y, d, FACE / 2, z)], TOL), "post")
    body.MergeCoplanarFaces(TOL)
    return body


def export(brep, mesh, base):
    """These writers never stop to ask for options."""
    mesh.Faces.ConvertQuadsToTriangles()
    mesh.FaceNormals.ComputeFaceNormals()
    with open(base + ".stl", "wb") as f:
        f.write(b"Test frame, mm".ljust(80) + struct.pack("<I", mesh.Faces.Count))
        for i in range(mesh.Faces.Count):
            n, t = mesh.FaceNormals[i], mesh.Faces[i]
            nums = [n.X, n.Y, n.Z]
            for v in (t.A, t.B, t.C):
                q = mesh.Vertices[v]
                nums += [q.X, q.Y, q.Z]
            f.write(struct.pack("<12fH", *nums, 0))
    file = Rhino.FileIO.File3dm()
    file.Settings.ModelUnitSystem = Rhino.UnitSystem.Millimeters
    file.Objects.AddBrep(brep)
    file.Write(base + ".3dm", 8)
    Rhino.FileIO.FileStp.Write(base + ".step", doc, Rhino.FileIO.FileStpWriteOptions())


try:
    frame = build()
    mp = rg.MeshingParameters.QualityRenderMesh
    mesh = rg.Mesh()
    for m in rg.Mesh.CreateFromBrep(frame, mp):
        mesh.Append(m)
    mesh.Vertices.CombineIdentical(True, True)
    doc.AdjustModelUnitSystem(Rhino.UnitSystem.Millimeters, False)
    doc.Objects.AddBrep(frame)
    export(frame, mesh, os.path.join(HERE, "Test frame"))
    box = frame.GetBoundingBox(True)
    report = "solid %s, mesh closed %s, size %s, volume %.0f mm3" % (
        frame.IsSolid, mesh.IsClosed, box.Max - box.Min, rg.VolumeMassProperties.Compute(frame).Volume)
    view = doc.Views.ActiveView
    vp = view.ActiveViewport
    vp.DisplayMode = Rhino.Display.DisplayModeDescription.FindByName("Shaded")
    vp.SetCameraLocations(rg.Point3d(0, -81, 0), rg.Point3d(-120, -260, 260))
    vp.ZoomBoundingBox(box)
    doc.Views.Redraw()
except Exception as e:
    import traceback
    report = traceback.format_exc()
print(report)
