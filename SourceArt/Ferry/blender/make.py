"""Low Ferry | model in centimetres, +X to the bar, +Y to starboard (flipped for Blender)."""

from pathlib import Path
import sys, os, bpy, math, random, json, numpy as np, time
from math import sin, cos, pi, radians, sqrt, atan2, exp
from mathutils import Vector as V, Matrix, Euler

here = Path(__file__).resolve().parent
D = here.parent
office = os.environ.get("LF_OFFICE") == "1"
well = os.environ.get("LF_WELL") == "1"
pike = os.environ.get("LF_PIKE") == "1"
street = os.environ.get("LF_STREET") == "1"
if sum((office, well, pike, street)) > 1:
    raise ValueError("Build individual sets in separate Blender sessions")
art = D / "art"
for target in [art, D / "look"]:
    target.mkdir(exist_ok=True)
if not bpy.app.background:
    raise RuntimeError("Use a background process for the ferry build to protect the open scene.")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 0.01
scene.unit_settings.length_unit = "CENTIMETERS"
scene.render.engine = "CYCLES"
scene.cycles.samples = 4
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 3
scene.cycles.device = "CPU"
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"


def include(name):
    path = here / (name + ".py")
    exec(compile(path.read_text(), str(path), "exec"), globals())


R = random.Random(80631)
u = R.uniform
X = V((1, 0, 0))
Y = V((0, 1, 0))
Z = V((0, 0, 1))
O = V((0, 0, 0))
I = Matrix.Identity(3)


def rot(deg, axis="Z"):
    return Matrix.Rotation(radians(deg), 3, axis)


def B(a):
    return (a[0], -a[1], a[2])


def clamp(x):
    return min(1.0, max(0.0, x))


def mul(c, m):
    if isinstance(c, (int, float)):
        c = (c, c, c)
    if isinstance(m, (int, float)):
        m = (m, m, m)
    return tuple(x * y for x, y in zip(c, m))


def vcolor(c):
    if isinstance(c, (int, float)):
        c = (c, c, c)
    return tuple(clamp(k) for k in c) + (1.0,)


# Substance, linear multiplier, roughness scale, metallic, low ambient bounce, centimetres across.
surfaces = {}
mats = {}


def surface(key, tex, tint, r=1, metal=0, glow=0, d=175, n=1, two=False, unlit=False):
    surfaces[key] = dict(tex=tex, tint=tint, r=r, metal=metal, glow=glow, d=d, n=n, two=two, unlit=unlit)
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    m.diffuse_color = (*[min(1.0, k * 0.24) for k in tint], 1)
    mats[key] = m


W = "Timber"
P = "Flaked"
C = "Hessian"
M = "Oxide"
Bz = "Bronze"
Fe = "Iron"
G = "Alloy"
J = "Hemp"
K = "Ink"
F = "Flame"
L = "Shade"
Vt = "Glow"
A = "Dust"
T = "Ground"
Mt = "Mesa"
H = "Clouds"
surface(W, "Timber", (2.43, 2.27, 2.19), 1.015, d=172, n=0.65)
surface("Deck", "Timber", (2.62, 2.41, 2.25), 1.095, d=172, n=0.72)
surface(P, "Flaked", (2.2, 2.1, 1.94), 0.92, d=112, n=0.67)
surface(M, "Oxide", (5.7, 6.25, 7.3), 0.83, 0.19, d=115, n=0.65)
surface(Fe, "Oxide", (6.3, 8.1, 10), 0.70, 0.38, 0.025, d=75, n=0.45)
surface(Bz, "Oxide", (12.8, 10.4, 5.2), 0.68, 0.55, 0.085, d=66, n=0.34)
surface(G, "Oxide", (11.3, 15.6, 19.8), 0.67, 0.54, 0.056, d=112, n=0.42)
surface(J, "Hessian", (1.37, 1.38, 1.43), 1.0, d=48, n=0.7)
surface(C, "Hessian", (2.0, 2.42, 3.1), 0.98, d=48, n=0.6, two=True)
surface("Pennant", "Hessian", (2.5, 2.62, 3.17), 0.98, d=46, n=0.54, two=True)
surface(K, "Timber", (4.8, 5.2, 5.45), 0.91, d=75, n=0.22)
surface("Foolscap", None, (.71,.64,.55), .84)
surface("Black", None, (0.045, 0.039, 0.033), 0.88)
surface(F, None, (1, 1, 1), glow=3.45, unlit=True)
surface(L, None, (1, 1, 1), glow=1.05, unlit=True)
surface(Vt, None, (1, 1, 1), glow=0.42, unlit=True)
surface(A, None, (1, 1, 1), glow=1.25, two=True, unlit=True)
surface("Glass", None, (0.57, 0.68, 0.83), 0.24, 0.42, 0.47, two=True)
surface(T, "Playa", (1, 1, 1), 1.0, d=360, n=0.8)
surface(Mt, "Playa", (1, 1, 1), 0.98, d=950, n=0.75, two=True)
surface(H, "Afterglow", (1, 0.935, 0.89), glow=0.89, unlit=True, two=True)
surface("Twilight", "BlueHour", (1, 1, 1), glow=0.76, unlit=True, two=True)
# Only maps in active material sets are sent to Unreal.
scans = dict(
    Timber="rough_wood",
    Flaked="weathered_peeling_timber",
    Oxide="rusty_iron",
    Hessian="hessian_230",
    Playa="dry_ground_01",
)
if well or street:
    scans["Stone"] = "rock_05"
    surface("Fieldstone", "Stone", (1.42, 1.38, 1.34), 0.99, d=137, n=0.78)
    surface("Water", None, (0.63, 0.73, 0.78), 0.12, 0.27, 0.111)
    surface("Trickle", None, (0.74, 0.87, 0.95), 0.12, glow=0.78, d=28, two=True, unlit=True)
    surface("Damp", "Playa", (0.89, 0.95, 1.0), 0.53, d=452, n=0.71)
texfiles = {}
for k, t in scans.items():
    if (office or pike) and k == "Playa":
        continue
    for ch, what in [("D", "diff"), ("R", "rough"), ("N", "nor_dx")]:
        key = "T_" + k + "_" + ch
        texfiles[key] = str(next((D / "raw").glob(t + "_" + what + "_*.jpg")).relative_to(D))
for k in ([] if office or well or pike or street else ["T_Afterglow", "T_BlueHour", "T_Wear"]):
    texfiles[k] = "art/" + k + ".png"
Cedar = (0.85, 0.71, 0.57)
Bone = (0.95, 0.90, 0.73)
Oak = (0.55, 0.36, 0.247)
Dark = (0.31, 0.225, 0.177)
Teal = (0.18, 0.48, 0.47)
Red = (0.73, 0.215, 0.115)
Coal = (0.31, 0.35, 0.41)
Rust = (0.71, 0.382, 0.197)
# Keep the map names identical to their Unreal packages for direct reimport.
import shutil

for key, location in texfiles.items():
    source = D / location
    path = art / (key + source.suffix)
    if source != path:
        shutil.copyfile(source, path)


class Part:
    def __init__(self, key, at=(0, 0, 0), collection="04   Rigging"):
        self.key = key
        self.at = V(at)
        self.collection = collection
        self.vertices = []
        self.faces = []
        self.slots = []
        self.ids = []
        self.uv = []
        self.rgba = []
        self.smooth = []

    def add(self, vs, fs, mat, c, uv=None, smooth=False):
        start = len(self.vertices)
        self.vertices.extend(B(v) for v in vs)
        if mat not in self.slots:
            self.slots.append(mat)
        mi = self.slots.index(mat)
        if callable(c):
            cs = [vcolor(c(v)) for v in vs]
        elif isinstance(c, list):
            cs = [vcolor(k) for k in c]
        else:
            cs = [vcolor(c)] * len(vs)
        d = surfaces[mat]["d"]
        ox = u(0.0, 1.0)
        oy = u(0.0, 1.0)
        for j, f in enumerate(fs):
            rv = f[::-1]
            self.faces.append(tuple(i + start for i in rv))
            self.ids.append(mi)
            self.rgba.extend(cs[i] for i in rv)
            self.smooth.append(smooth[j] if isinstance(smooth, list) else smooth)
            if uv is None:
                n = (vs[f[1]] - vs[f[0]]).cross(vs[f[2]] - vs[f[0]])
                k = max(range(3), key=lambda i: abs(n[i]))
                self.uv.extend((ox + vs[i][(k + 1) % 3] / d, oy + vs[i][(k + 2) % 3] / d) for i in rv)
            elif callable(uv):
                self.uv.extend(uv(j, i) for i in rv)
            else:
                self.uv.extend(uv[j][::-1])

    def make(self):
        name = "SM_" + self.key
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.vertices, [], self.faces)
        for key in self.slots:
            mesh.materials.append(mats["Deck" if self.key == "Planking" and key == W else key])
        mesh.polygons.foreach_set("material_index", np.array(self.ids, np.int32))
        mesh.polygons.foreach_set("use_smooth", np.array(self.smooth, bool))
        layer = mesh.uv_layers.new(name="Grain")
        layer.uv.foreach_set("vector", np.array(self.uv, np.float32).ravel())
        if self.key == "Planking":
            layer2 = mesh.uv_layers.new(name="Scuff")
            uv2 = [
                (0.5 + self.vertices[i][0] / 2600, 0.5 - self.vertices[i][1] / 1600)
                for f in self.faces
                for i in f
            ]
            layer2.uv.foreach_set("vector", np.array(uv2, np.float32).ravel())
            mesh.uv_layers.active_index = 0
            mesh.uv_layers[0].active_render = True
        color = mesh.color_attributes.new(name="Weather", type="FLOAT_COLOR", domain="CORNER")
        color.data.foreach_set("color", np.array(self.rgba, np.float32).ravel())
        mesh.color_attributes.active_color = color
        mesh.update()
        assert not mesh.validate(verbose=True), name
        ob = bpy.data.objects.new(name, mesh)
        col = bpy.data.collections.get(self.collection)
        if not col:
            col = bpy.data.collections.new(self.collection)
            scene.collection.children.link(col)
        col.objects.link(ob)
        parts[name] = (ob, self.at)
        print(name, len(mesh.loop_triangles), self.slots, flush=True)
        return ob


parts = {}


def start(*args):
    global part
    part = Part(*args)


def finish():
    global part
    ob = part.make()
    part = None
    return ob


# Bevelled boards. A shared profile with flat broad faces and chamfered edges keeps the deck cheap.
from itertools import product

signs = list(product([-1, 1], repeat=3))


def cuboid(bevel):
    pts = []
    faces = []
    if bevel:
        for p in signs:
            for i in range(3):
                pts.append((p, i))
    else:
        pts = [(p, 0) for p in signs]

    def loop(indices, n):
        coords = [
            V([j * (1 if k == pts[i][1] or not bevel else 0.75) for k, j in enumerate(pts[i][0])])
            for i in indices
        ]
        mid = sum(coords, O.copy()) / len(coords)
        vx = (coords[0] - mid).normalized()
        vy = V(n).cross(vx)
        order = sorted(
            range(len(coords)), key=lambda j: atan2((coords[j] - mid).dot(vy), (coords[j] - mid).dot(vx))
        )
        faces.append(tuple(indices[i] for i in order))

    for dim in range(3):
        for s in [-1, 1]:
            loop(
                [i for i, (p, k) in enumerate(pts) if p[dim] == s and (k == dim or not bevel)],
                [s if j == dim else 0 for j in range(3)],
            )
    if bevel:
        for a, b in [(0, 1), (0, 2), (1, 2)]:
            for s, t in product([-1, 1], repeat=2):
                loop(
                    [i for i, (p, k) in enumerate(pts) if p[a] == s and p[b] == t and k in (a, b)],
                    [s if j == a else t if j == b else 0 for j in range(3)],
                )
        for j, p in enumerate(signs):
            loop([j * 3, j * 3 + 1, j * 3 + 2], p)
    return pts, faces


boxes = [cuboid(False), cuboid(True)]


def box(mat, pos, size, c=1, b=0.0, orient=I, grain=None, uvs=None):
    h = V(size) * 0.5
    assert min(h) > 0.0001, (part.key, size)
    b = min(b, 0.87 * min(h))
    pts, fs = boxes[int(bool(b))]
    loc = [V([p[j] * (h[j] if k == j else h[j] - b) for j in range(3)]) for p, k in pts]
    vs = [V(pos) + orient @ v for v in loc]
    g = grain if grain != None else max(range(3), key=lambda k: h[k])
    # Long grain runs along +V, with scale and cuts varied on each board.
    d = surfaces[mat]["d"] * u(0.91, 1.15)
    if uvs:
        du, dv = uvs
    elif mat == W or mat == P:
        du, dv = 1.0 / d, 1.0 / (d * 1.85)
    else:
        du = dv = 1.0 / d
    off = u(0, 1)
    step = u(0, 1)
    if R.random() < 0.5:
        dv *= -1

    def uv(j, i):
        if j < 6:
            ax = j // 2
            long = g if g != ax else (g + 1) % 3
            return off + loc[i][3 - ax - long] * du, step + loc[i][long] * dv
        return 0, 0

    uvset = []
    for j, f in enumerate(fs):
        if j < 6:
            uvset.append([uv(j, i) for i in f])
        else:
            v0 = loc[f[0]]
            tx = (loc[f[1]] - v0).normalized()
            ty = (loc[f[-1]] - v0).normalized()
            uvset.append([(off + (loc[i] - v0).dot(tx) * du, step + (loc[i] - v0).dot(ty) * dv) for i in f])
    part.add(vs, fs, mat, c, uvset)


def beam(mat, p, q, w, h, c=1, b=0, up=Z):
    p, q = V(p), V(q)
    x = (q - p).normalized()
    if abs(x.dot(up)) > 0.999:
        up = Y
    y = up.cross(x).normalized()
    box(mat, (p + q) * 0.5, ((p - q).length, w, h), c, b, Matrix((x, y, x.cross(y))).transposed(), 0)


def basis(axis):
    z = V(axis).normalized()
    x = (Y if abs(z.y) < 0.95 else Z).cross(z).normalized()
    return x, z.cross(x), z


def lathe(mat, p, profile, c=1, n=20, axis=Z, closed=False, cap=True, theta=0):
    # From foot to crown, then down the inside for hollow castings.
    x, y, z = basis(axis)
    p = V(p)
    a = [theta + 2 * pi * j / n for j in range(n)]
    vs = [p + z * h + r * (x * cos(t) + y * sin(t)) for h, r in profile for t in a]
    fs = []
    uvs = []
    shade = []
    length = 0
    d = surfaces[mat]["d"]
    off = u(0, 1)
    k = u(0, 1)
    for j in range(len(profile) - int(not closed)):
        t = (j + 1) % len(profile)
        h0, r0 = profile[j]
        h1, r1 = profile[t]
        dl = sqrt((h1 - h0) ** 2 + (r1 - r0) ** 2)
        if dl < 0.0001:
            continue
        for i in range(n):
            a0 = i
            a1 = (i + 1) % n
            fs.append((j * n + a0, j * n + a1, t * n + a1, t * n + a0))
            shade.append(n >= 9 and abs(h1 - h0) > abs(r1 - r0) * 0.41)
            s = 2 * pi * max(r0, r1) / n
            uvs.append(
                [
                    (off + s * i / d, k + length / d),
                    (off + s * (i + 1) / d, k + length / d),
                    (off + s * (i + 1) / d, k + (length + dl) / d),
                    (off + s * i / d, k + (length + dl) / d),
                ]
            )
        length += dl
    if cap and not closed:
        for f in [tuple(reversed(range(n))), tuple(range(len(vs) - n, len(vs)))]:
            fs.append(f)
            shade.append(False)
            uvs.append([(vs[i].dot(x) / d, vs[i].dot(y) / d) for i in f])
    part.add(vs, fs, mat, c, uvs, shade)


def rod(mat, a, b, r, c=1, n=12, e=0):
    a, b = V(a), V(b)
    l = (b - a).length
    e = min(e, l * 0.35, r * 0.5)
    return lathe(mat, a, [(0, r - e), (e, r), (l - e, r), (l, r - e)] if e else [(0, r), (l, r)], c, n, b - a)


def disc(mat, p, r, h, c=1, n=12, axis=Z, e=0):
    v = V(axis).normalized() * (h * 0.5)
    rod(mat, V(p) - v, V(p) + v, r, c, n, e)


def tube(mat, path, r, c=1, n=6, closed=False, ref=None):
    path = [V(p) for p in path]
    m = len(path)
    vs = []
    fs = []
    uvs = []
    d = surfaces[mat]["d"]
    length = 0
    if ref is not None:
        ref = V(ref)
    for j, p in enumerate(path):
        axis = (
            path[(j + 1) % m if closed or j + 1 < m else j] - path[j - 1 if j or closed else 0]
        ).normalized()
        if ref is None or abs(ref.dot(axis)) > 0.999:
            ref = basis(axis)[0]
        y = axis.cross(ref).normalized()
        ref = y.cross(axis).normalized()
        rad = r[j] if isinstance(r, list) else r
        for i in range(n):
            a = i * 2 * pi / n
            vs.append(p + rad * (ref * cos(a) + y * sin(a)))
        if not closed and j == m - 1:
            break
        t = (j + 1) % m
        step = (path[t] - p).length
        for i in range(n):
            a = (i + 1) % n
            fs.append((j * n + i, j * n + a, t * n + a, t * n + i))
            u0 = i * 2 * pi * rad / n / d
            u1 = (i + 1) * 2 * pi * rad / n / d
            v0 = length / d
            v1 = (length + step) / d
            uvs.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
        length += step
    part.add(vs, fs, mat, c, uvs, True)


def hoop(mat, p, r, wire, c=1, axis=Z, n=24, w=6, oval=1, roll=0):
    x, y, z = basis(axis)
    rx = x * cos(roll) + y * sin(roll)
    ry = -x * sin(roll) + y * cos(roll)
    tube(
        mat,
        [V(p) + r * (rx * cos(2 * pi * i / n) + ry * oval * sin(2 * pi * i / n)) for i in range(n)],
        wire,
        c,
        w,
        True,
        z,
    )


def sag(mat, a, b, drop, wire, c=1, segments=14, n=5):
    pts = [
        V(a).lerp(V(b), t) - Z * (4 * drop * t * (1 - t)) for t in (i / segments for i in range(segments + 1))
    ]
    tube(mat, pts, wire, c, n)


def coil(pos, r, count, mat=J, c=0.74, axis=Z, width=1.25):
    x, y, z = basis(axis)

    def point(t):
        a = 2 * pi * t
        return V(pos) + (x * cos(a) + y * sin(a) * 0.91) * (r + width * 2.04 * t) + z * sin(a * 3) * 0.15

    tube(mat, [point(i / 24) for i in range(count * 24 + 1)], width, c, 6, ref=z)


def bolt(p, axis=X, r=1.55, c=0.49, mat=Fe, depth=None):
    disc(mat, p, r, depth or r * 0.5, c, 6, axis)


font = bpy.data.fonts.load(str(D / "raw/fonts/Rye-Regular.ttf"))


def letters(label, pos, width, height, c=Bone, axis=-1, mat=K):
    # Curves become painted triangles, preserving the type without relying on an installed font.
    cr = bpy.data.curves.new("Signwriting", "FONT")
    cr.body = label
    cr.font = font
    cr.resolution_u = 2
    o = bpy.data.objects.new("Plate", cr)
    scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    g = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = g.to_mesh()
    low = V([min(v.co[i] for v in mesh.vertices) for i in range(3)])
    high = V([max(v.co[i] for v in mesh.vertices) for i in range(3)])
    pts = []
    for v in mesh.vertices:
        a = (v.co.x - (low.x + high.x) * 0.5) / (high.x - low.x)
        b = (v.co.y - (low.y + high.y) * 0.5) / (high.y - low.y)
        pts.append(V(pos) + Y * (-axis * width * a) + Z * (height * b))
    fs = [tuple(t.vertices)[::-1] for t in mesh.loop_triangles if t.area > 1.0e-11]
    part.add(pts, fs, mat, c)
    g.to_mesh_clear()
    bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.curves.remove(cr)


def star(pos, r, c=Bone, axis=-1, mat=K):
    p = V(pos)
    vs = [p] + [
        p + (Y * (-axis * sin(i * pi / 5)) + Z * cos(i * pi / 5)) * (r if i % 2 == 0 else 0.44 * r)
        for i in range(10)
    ]
    part.add(vs, [(0, j + 1, (j + 1) % 10 + 1) for j in range(10)], mat, c)


def quad(mat, points, c, reverse=False, uv=None, smooth=False):
    f = (3, 2, 1, 0) if reverse else (0, 1, 2, 3)
    part.add([V(p) for p in points], [f], mat, c, [uv] if uv else None, smooth)


def chain(a, b, count, width, mat=Fe, c=0.83, n=12, w=6, normal=X):
    a = V(a)
    b = V(b)
    axis = (b - a).normalized()
    step = (b - a).length / count
    right = axis.cross(normal).normalized()
    if right.length < 0.1:
        right = basis(axis)[0]
    out = right.cross(axis).normalized()
    for j in range(count):
        p = a.lerp(b, (j + 0.5) / count)
        t = 0.18 if j % 2 == 0 else 1.33
        y = right * cos(t) + out * sin(t)
        tube(
            mat,
            [
                p + axis * (step * 0.675 * cos(i * 2 * pi / n)) + y * (width * 0.38 * sin(i * 2 * pi / n))
                for i in range(n)
            ],
            width * 0.118,
            c,
            w,
            True,
            axis.cross(y),
        )


def print_line(body, at, w, h, tint=(.044,.043,.039), face=font, mat="Foolscap", right=-X, up=Z):
    # Painted type. Screen right is south when viewed from the street.
    curve = bpy.data.curves.new("Lettering", "FONT")
    curve.body = body
    curve.font = face
    curve.resolution_u = 2
    ob = bpy.data.objects.new("Lettering", curve)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    obj = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    geo = obj.to_mesh()
    xs = [v.co.x for v in geo.vertices]
    ys = [v.co.y for v in geo.vertices]
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    sx, sy = w / (max(xs) - min(xs)), h / (max(ys) - min(ys))
    vs = [V(at) + (x - cx) * sx * right + (y - cy) * sy * up for x, y in zip(xs, ys)]
    fs = [tuple(t.vertices)[::-1] for t in geo.loop_triangles if t.area > 1e-11]
    part.add(vs, fs, mat, tint)
    obj.to_mesh_clear()
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.curves.remove(curve)


if street:
    for module in ("joinery", "landing", "supper", "skiff", "shops", "washroom", "street_pack"):
        include(module)
elif pike:
    for module in ("pike", "mending", "work_cap", "pike_pack"):
        include(module)
elif well:
    for module in ("stone", "windlass", "water", "well_pack"):
        include(module)
elif office:
    for module in ("office", "wire", "office_pack"):
        include(module)
else:
    for module in ("deck", "machine", "house", "basin", "outfit", "saloon", "cargo", "pack"):
        include(module)
