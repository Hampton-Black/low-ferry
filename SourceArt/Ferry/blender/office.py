# Calder's office. All architectural coordinates are relative to the middle of the shop.
# Keep the casing outside the playable gaps. SM_Shore already owns the west facade and roof.
R.seed(12689)
shop = V((-650, 750, 0))
fir = (0.21, 0.413, 0.342)
malachite = (0.087, 0.235, 0.204)
ivory = (0.96, 0.825, 0.565)
saddle = (0.514, 0.274, 0.158)
walnut = (0.312, 0.17, 0.114)
oxblood = (0.471, 0.113, 0.068)
brass = (1.0, 0.78, 0.44)
buff = (0.88, 0.705, 0.472)
type_ink = (0.044, 0.043, 0.039)
silk = "Foolscap"
script = bpy.data.fonts.load(str(D / "raw/fonts/Kalam-Regular.ttf"))


def print_line(body, at, w, h, tint=type_ink, face=font, mat=silk, right=-X, up=Z):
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


def frame(at, w, h, strip, deep, colour, mat=W, chamfer=0.36):
    x, y, z = at
    for s in [-1, 1]:
        box(mat, (x, y, z + (h - strip) * 0.5 * s), (w, deep, strip), colour, chamfer)
        box(mat, (x + (w - strip) * 0.5 * s, y, z), (strip, deep, h - 2 * strip), colour, chamfer)


def line(x, y, z, w, h, c, mat=silk):
    quad(
        mat,
        [
            (x - w / 2, y, z - h / 2),
            (x + w / 2, y, z - h / 2),
            (x + w / 2, y, z + h / 2),
            (x - w / 2, y, z + h / 2),
        ],
        c,
    )


def flash(p, size, tint=brass, mat=K):
    # The little lightning stroke painted on the fascia and printed on the forms.
    def xy(x, z):
        return V(p) - X * x * size + Z * z * size

    vs = [
        xy(-0.04, 0.51),
        xy(0.34, 0.51),
        xy(0.035, 0.08),
        xy(0.27, 0.08),
        xy(-0.26, -0.56),
        xy(-0.08, -0.055),
        xy(-0.32, -0.055),
    ]
    part.add(vs, [(0, 1, 2, 6), (6, 2, 5), (5, 2, 3, 4)], mat, tint)


start("OfficeShell", shop, "01   Low Ferry telegraph")
# Narrow yellow heart-pine boards, darker along the edges of the walking paths.
box(W, (0, 0, -1), (762, 563, 2.6), Dark)
for i in range(35):
    x = -374 + i * 22
    split = (i % 5) * 78 - 161 + u(-22, 22)
    for lo, hi in [(-279, split), (split, 279)]:
        color = mul((0.768, 0.549, 0.339), u(0.69, 1.085) * (0.76 if abs(x) > 307 else 1.0))
        box(W, (x, (lo + hi) * 0.5, -0.645), (21.83, hi - lo - 0.19, 2.7), color, 0.13)
        for k in [-1, 1]:
            for end in [lo + 2.72, hi - 2.72]:
                disc(Fe, (x + k * 6.22, end, 0.71), 0.42, 0.095, 0.24, 6)


# Walls are a brown backing, fluted green boards, pale upper siding and two rails.
def lining(p, along, front, width, z0=0, z1=316):
    def strip(x, y, z, w, d, h, c, mat=W, b=0.16, grain=None):
        dims = (w, d, h) if along == X else (d, w, h)
        box(mat, V(p) + x * along + y * front + z * Z, dims, c, b, grain=grain)

    strip(0, -10, (z0 + z1) / 2, width, 16, z1 - z0, walnut, b=0)
    if z0 < 106:
        ht = min(106, z1) - z0
        n = max(1, round(width / 13.5))
        for j in range(n):
            strip(
                ((j + 0.5) / n - 0.5) * width,
                -1.1,
                z0 + ht / 2,
                width / n - 0.15,
                3.4,
                ht,
                mul(fir, u(0.72, 1.06)),
                P,
                0.22,
            )
        if z0 < 1:
            strip(0, 0.9, 6, width, 5, 12, walnut, b=0.49)
            strip(0, 1.4, 13.1, width, 4.6, 2.2, saddle, b=0.41)
        if z1 >= 106:
            strip(0, 1.15, 100, width, 6, 12, malachite, P, 0.4)
            strip(0, 1.3, 105, width, 8, 3.8, saddle, b=0.44)
            strip(0, 3.35, 94.66, width, 2.1, 1.4, Cedar, b=0.29)
    if z1 > 106:
        bot = max(z0, 106)
        n = max(1, round((z1 - bot) / 22))
        ht = (z1 - bot) / n
        for j in range(n):
            strip(
                0,
                -1.5,
                bot + (j + 0.5) * ht,
                width,
                3.62,
                ht - 0.14,
                mul((0.55, 0.68, 0.61), u(0.78, 1.01)),
                K,
                0.12,
            )
        for z, h, d, c in [(297, 3, 4, saddle), (305, 12, 8, walnut), (313, 5, 12, Oak)]:
            strip(0, 1.7, z, width, d, h, c, b=0.52)


for s in (-1, 1):
    lining((375 * s, 0, 0), Y, -s * X, 552)
for lo, hi, bottom, top in [
    (-376, -290, 0, 316),
    (-290, -170, 0, 95),
    (-290, -170, 205, 316),
    (-170, -20, 0, 316),
    (-20, 120, 230, 316),
    (120, 376, 0, 316),
]:
    lining(((lo + hi) / 2, -275, 0), X, Y, hi - lo, bottom, top)
for lo, hi, bottom in [(-376, 215, 0), (215, 325, 220), (325, 376, 0)]:
    lining(((lo + hi) / 2, 275, 0), X, -Y, hi - lo, bottom)
for i in range(16):
    for lo, hi in [(-400, 198), (342, 399)]:
        box(W, ((lo + hi) / 2, 298.6, 10 + i * 20), (hi - lo, 4, 19.85), mul(Oak, u(0.65, 1.07)))
    box(W, (-397.7, 0, 10 + i * 20), (5, 595, 19.79), mul(Oak, u(0.67, 1.19)))
for s in [-1, 1]:
    for j in [-1, 1]:
        box(W, (371 * s, 271 * j, 156), (13, 14, 312), walnut, 0.64)
    box(W, (s * 374, 0, 315), (20, 580, 10), Dark)
# Ceiling planks and open joists.
for k in range(25):
    box(W, (-360 + k * 30, 0, 313.5), (29.83, 562, 4.4), mul(saddle, u(0.65, 0.97)), 0.16)
for y in [-235, -128, -18, 94, 205]:
    box(W, (0, y, 304.2), (747, 16, 15), walnut, 0.83)
    for s in (-1, 1):
        box(W, (366 * s, y, 290), (16, 16, 31), Oak, 0.7)
        beam(W, (365 * s, y, 272), (319 * s, y, 300), 12, 9, Dark, 0.53)
        bolt((362 * s, y - 8, 287), -Y, 1.86, 0.58)
finish()


start("OfficeFront", shop, "01   Low Ferry telegraph")
# Inset jambs and trim. The entrance and the high sill match the openings in the collision wall.
for x, r, base, h in [(-230, 60, 95, 205), (50, 70, 0, 230)]:
    for side in (-1, 1):
        box(W, (x + side * (r + 3.2), -287, (base + h) / 2), (6.4, 28, h - base), saddle, 0.26)
        box(W, (x + side * (r + 5.5), -273, (base + h) / 2), (11, 9, h - base), walnut, 0.56)
        box(P, (x + side * (r + 4), -268.2, (base + h) / 2), (2.9, 1.15, h - base), fir, 0.18)
        box(W, (x + side * (r + 6.5), -270.8, h + 6.5), (14, 11.5, 13), saddle, 0.5)
        disc(Bz, (x + side * (r + 6.5), -264.8, h + 6.5), 3.27, 1.1, 0.71, 10, Y)
    box(W, (x, -286, h + 5.3), (2 * r, 35, 10.6), walnut, 0.52)
    box(W, (x, -270.1, h + 14), (2 * r + 33, 13, 4), Oak, 0.42)
    box(W, (x, -287, base - 2.7 if base else -0.75), (2 * r + 24, 38, 6 if base else 3.5), Oak, 0.31)
# A rolled blind leaves the street visible through the window.
rod(W, (-294, -265, 204), (-166, -265, 204), 3.8, Dark)
disc(C, (-230, -265, 204), 5.4, 118, (0.73, 0.641, 0.43), 16, X)
for j in range(6):
    box(W, (-230, -265.5, 197 - j * 4.48), (118, 5.5, 1.3), mul(Cedar, u(0.86, 1)), 0.19, rot(-40, "X"))
for i in [-1, 1]:
    rod(J, (-230 + 44 * i, -263, 175), (-230 + 44 * i, -263, 206), 0.45, Oak, 6)
tube(
    J,
    [(-175, -262, 201), (-174, -262, 139), (-173, -262, 136), (-171, -262, 140), (-171, -262, 201)],
    0.27,
    Cedar,
)
lathe(W, (-174, -262, 132), [(0, 1.8), (3, 1.85), (6, 0.8)], Dark, 9)
# Visible all the way from the hotel. Gilt raised lettering, painted lightning and coach bolts.
box(W, (0, -314, 276), (555, 8, 57), walnut, 0.92)
box(P, (0, -318.7, 276), (548, 3.8, 51.8), malachite, 0.54)
frame((0, -321, 276), 546, 49, 2.35, 1.05, ivory, K, 0.2)
print_line("TELEGRAPH", (0, -321.2, 276), 329, 31.2, (1, 0.865, 0.487), mat=K)
for s in [-1, 1]:
    disc(P, (216 * s, -321, 276), 18, 2.19, oxblood, 24, -Y)
    hoop(Bz, (216 * s, -322, 276), 17.5, 0.82, brass, -Y, 24)
    flash((216 * s, -322.35, 276), 24.6)
    for t in [-1, 1]:
        bolt((263 * s, -321.4, 276 + t * 14), -Y, 1.73, 0.71, Bz)
# The insulators are carried by a bracket bolted to the false front.
for x in (307, 330):
    box(W, (x, -315.3, 219), (6, 17, 13), Dark, 0.51)
    rod(Fe, (x, -319, 218), (x, -342, 218), 1.63, 0.59, 8)
    lathe(
        "Glass",
        (x, -340, 217),
        [(0, 1.1), (4, 2), (5, 5), (8, 4), (9, 2), (12, 3.8), (14, 3.8), (16, 2)],
        (0.19, 0.54, 0.44),
        12,
    )
    sag(Fe, (x, -340, 227), (392, -322, 358), 24, 0.56, 0.48)
    tube(Fe, [(x, -340, 226), (x - 6, -335, 217), (x - 6, -329, 212), (x - 6, -301, 210)], 0.49, 0.32)
box(W, (394, -321, 355), (23, 26, 12), Dark, 0.61)
finish()

# The customer side is panelled, the clerk's side is fitted with drawers.
start("OfficeCounter", shop, "02   The counter")
box(W, (-75, 10, 53), (594, 43, 101), walnut, 0.5)
for z, h, width, deep, c in [
    (5, 10, 600, 50, walnut),
    (12, 4, 599, 52, saddle),
    (16, 4, 597, 47, Oak),
    (93, 6, 599, 48, walnut),
    (98, 4, 600, 52, Oak),
    (101.5, 3, 600, 54, Dark),
]:
    box(W, (-75, 10, z), (width, deep, h), c, 0.55)
for j in range(6):
    x = -325 + j * 100
    box(P, (x, -12.2, 54), (88, 3, 73), mul(malachite, u(0.71, 1.16)), 0.8)
    frame((x, -14, 54), 84, 64, 4.2, 4, walnut)
    frame((x, -15, 54), 77, 57, 1.25, 1.7, Cedar)
    box(W, (x, -14, 54), (69, 3, 48), mul(saddle, u(0.68, 1.09)), 1.05)
    for k in range(3):
        z = 29.7 + k * 24.5
        box(W, (x, 32.4, z), (88, 3.4, 23.6), mul(saddle, u(0.77, 1.02)), 0.44)
        box(W, (x, 34.1, z), (76, 1, 17), walnut, 0.32)
        box(Bz, (x, 34.91, z + 2.25), (16, 1, 7), brass, 0.26)
        box(silk, (x, 35.44, z + 2.3), (13.7, 0.24, 5.12), buff)
        tube(
            Bz,
            [
                (x - 6, 34, z - 2),
                (x - 6, 36, z - 3),
                (x - 4, 37, z - 4),
                (x + 4, 37, z - 4),
                (x + 6, 36, z - 3),
                (x + 6, 34, z - 2),
            ],
            0.8,
            brass,
        )
for j in range(7):
    x = -369 + j * 98
    box(W, (x, -13.72, 55.5), (11, 6, 80), walnut, 0.38)
    for z, h in [(20, 7), (88, 5), (83, 2)]:
        box(W, (x, -15, z), (12, 9, h), saddle, 0.47)
    for s in range(3):
        box(W, (x - 2.7 + 2.7 * s, -16.83, 53), (1.22, 1.43, 52), saddle, 0.31)
    disc(Bz, (x, -20, 88), 1.17, 0.85, brass, 9, -Y)
    box(W, (x, 32, 54), (10, 5, 78), Oak, 0.54)
# Raised end panel visible all the way around to the closet.
for y in [-10, 30]:
    box(W, (221, y, 54), (8, 8, 80), saddle, 0.62)
box(P, (221.3, 10, 54), (5, 33, 74), malachite, 0.42)
box(W, (224, 10, 54), (2, 23, 62), walnut, 0.47)
for j in range(4):
    box(W, (-75, -12.5 + 15 * j, 105.5), (600, 14.95, 5), mul(saddle, u(0.88, 1.12)), 0.34)
for y in (-19.2, 39.15):
    box(Bz, (-75, y, 104.24), (599, 2.2, 1.05), 0.86, 0.21)
# Worn edge and narrow inlaid rules on the customer side.
box(W, (-75, -19.15, 106.23), (600, 3.3, 3.22), Cedar, 0.63)
for y in (-14.25, -11.5):
    box(W, (-75, y, 107.96), (598, 0.71, 0.23), Dark)
for x in (-340, -243, 201):
    for z, r in [(109, 3.3), (115, 2.2), (125, 2.4)]:
        disc(Bz, (x, -11, z), r, 1.4, 0.94, 12)
    lathe(Bz, (x, -11, 108), [(0, 3.1), (4, 2.52), (7, 1.32), (16, 1.11), (20, 2.46), (22, 1.14)], brass, 12)
rod(Bz, (-340, -11, 124), (-243, -11, 124), 1.42, brass)
# A short gallery around the end of the desk, outside Wick's resting hand.
tube(
    Bz,
    [
        (201, -11, 124),
        (211, -11, 124),
        (215, -9, 124),
        (217, -5, 124),
        (217, 28, 124),
        (216, 30, 124),
        (216, 31, 121),
        (216, 31, 108),
    ],
    1.17,
    brass,
    10,
)
# Pen strokes, knife cuts and the dark felt writing pad.
box(C, (-2, 14, 108.12), (120, 43, 0.38), (0.19, 0.264, 0.187), 0.13)
for i in range(22):
    x = u(-224, -91)
    y = u(-6, 30)
    box(W, (x, y, 108.015), (u(1.26, 7), 0.19, 0.045), mul(Oak, u(0.3, 1)), 0, rot(u(-45, 45)))
# Enamel sign over the middle panel.
box(Bz, (-25, -17.7, 55), (65, 2.28, 28), brass, 0.87)
box(P, (-25, -18.94, 55), (62, 1.4, 25), malachite, 0.62)
print_line("SEND", (-25, -19.74, 55.6), 40, 10.3, ivory)
for s in [-1, 1]:
    for v in [-1, 1]:
        bolt((-25 + s * 27, -19.66, 55 + v * 8.4), -Y, 1.09, 0.93, Bz)
finish()


# The wire comes in high against the north wall, then falls to a pair of ceramic terminals.
start("OfficeFittings", shop, "03   Station fittings")
for j in [0, 1]:
    h = 236 + 13 * j
    tube(
        Fe,
        [
            (301 + 23 * j, -281, 210),
            (317 + 23 * j, -265, 219),
            (364, -260, h),
            (364, 232, h),
            (359, 251, h),
            (344, 259, h),
            (106, 259, h),
            (95, 259, h - 9),
            (95, 260, 188 - 12 * j),
        ],
        0.78,
        0.42,
    )
    for y in [-248, -103, 46, 206]:
        disc(silk, (367, y, h), 3.5, 8, buff, 10, X)
    for x in [339, 173, 110]:
        disc(silk, (x, 263, h), 3.3, 11, buff, 10, Y)
    sag(Fe, (95, 260, 188 - 12 * j), (38 + 7 * j, 247, 112), 15, 0.53, 0.35)
    tube(
        Fe,
        [
            (38 + 7 * j, 247, 112),
            (38 + 7 * j, 241, 100),
            (38 + 7 * j, 241, 18),
            (38 + 7 * j, 241, 4),
            (38 + 7 * j, 34, 4),
        ],
        0.66,
        0.27,
    )
# The fixture is flush to the wall. Doors, drawers and letters have relief.
box(W, (-30, 258.25, 160), (207, 28, 117), walnut, 0.61)
for z, w, d, h, c in [
    (104, 216, 36, 7, walnut),
    (110, 214, 38, 4, saddle),
    (212, 215, 34, 6, saddle),
    (218, 221, 38, 6, walnut),
    (222, 225, 39, 3, Cedar),
]:
    box(W, (-30, 256, z), (w, d, h), c, 0.56)
for row in range(5):
    z = 121.8 + row * 19.6
    for col in range(7):
        x = -116.4 + 28.8 * col
        if col in (1, 2, 3, 4, 5) and row >= 2:
            box(W, (x, 243.65, z), (27.3, 1.7, 18.2), (0.111, 0.057, 0.04))
            if R.random() < 0.71:
                for k in range(R.randint(1, 3)):
                    box(
                        silk,
                        (x + u(-1, 1), 241.4 - k * 0.81, z - 5.25 + k * 2),
                        (u(20, 25), u(5.4, 9.1), u(0.7, 2.02)),
                        mul(ivory, u(0.67, 1.0)),
                        0.09,
                        rot(u(-7, 7), "Y"),
                    )
            box(W, (x, 241, z - 9.5), (30.2, 10, 1.85), saddle, 0.22)
            box(W, (x - 13.9, 241, z), (2.1, 10, 19.6), Oak, 0.21)
        else:
            pull = u(1, 4) if (col + row * 3) % 9 else u(6, 11)
            box(W, (x, 243.6 - pull * 0.5, z), (27.6, pull + 3, 18.6), mul(saddle, u(0.61, 1)), 0.39)
            box(Bz, (x, 241.4 - pull, z), (13, 2.2, 8), brass, 0.41)
            box(silk, (x, 240.24 - pull, z + 0.5), (10, 0.16, 5), mul(buff, u(0.67, 1)))
            box(Bz, (x, 239.55 - pull, z - 2.5), (10, 2.7, 1.65), brass, 0.33)
for x in [-133, 73]:
    box(W, (x, 241, 160), (4, 10, 104), saddle, 0.48)
# A round station clock suspended off the file case.
clock = V((-46, 263, 260))
for y, r, t, mat, c in [(0, 32, 12, W, walnut), (-6, 30, 5, Bz, brass), (-9, 27, 2, silk, ivory)]:
    disc(mat, clock + y * Y, r, t, c, 40, -Y, 0.61)
hoop(Bz, clock - 10 * Y, 26.4, 1.05, 0.98, -Y, 42)
for i in range(60):
    wide = i % 5 == 0
    m = rot(i * 6, "Y")
    box(
        Fe,
        clock - 10.1 * Y + m @ Z * (21.1 if wide else 23),
        (1.55 if wide else 0.49, 0.35, 5.8 if wide else 2.23),
        0.17,
        0,
        m,
    )
for angle, length in [(141, 14.7), (-23, 20.4)]:
    p = clock - 10.6 * Y
    beam(Fe, p - rot(angle, "Y") @ Z * 4, p + rot(angle, "Y") @ Z * length, 0.65, 1.72, 0.16, 0.24, X)
disc(Bz, clock - 11 * Y, 2.61, 3, brass, 12, -Y)
# Milk glass pendants with enamel caps and rolled brass edges.
for i, x in enumerate([-237, 96]):
    y = -18
    rod(Fe, (x, y, 244), (x, y, 305), 0.96, 0.48, 8)
    lathe(Bz, (x, y, 250), [(0, 6), (3, 4.1), (4, 4.7), (8, 4.7), (10, 2.1)], brass, 12)
    lathe(Bz, (x, y, 291), [(0, 2), (1, 3), (4, 6), (6, 10)], brass, 12)
    lathe(P, (x, y, 232), [(0, 28), (2, 28), (7, 21), (11, 11), (17, 7), (20, 6)], malachite, 24)
    hoop(Bz, (x, y, 232.4), 28.1, 1.2, 0.83, Z, 32)
    lathe(L, (x, y, 221), [(0, 1.8), (2, 8.5), (6, 15), (9, 21), (11, 27), (12, 27)], (1, 0.706, 0.344), 32)
    disc(Bz, (x, y, 221), 3, 3, 0.82, 12)
    disc(F, (x, y, 219.7), 1.9, 2, (1, 0.68, 0.29), 12)
finish()


# The supply cupboard has a hollow interior, a separate door and removable contents.
start("OfficeCupboard", shop, "04   The cupboard")
for s in (-1, 1):
    x = 270 + s * 55
    box(W, (x + s * 8, 361, 120), (16, 174, 240), Dark, 0.29)
    for i in range(10):
        box(P, (x + s * 1.2, 283 + i * 16.4, 113), (3, 16.22, 226), mul(fir, u(0.67, 0.97)), 0.19)
    box(W, (x + s * 6, 271, 110), (12, 9, 220), saddle, 0.5)
    box(P, (x + s * 10, 265.3, 113), (4.6, 3, 226), malachite, 0.37)
    box(W, (x + s * 7.5, 269, 221), (15, 14, 13), Dark, 0.36)
box(W, (270, 361, 228), (110, 173, 16), Oak, 0.48)
box(W, (270, 361, -1.67), (110, 176, 4.61), walnut, 0.28)
box(W, (270, 267, 227), (145, 11, 14), walnut, 0.72)
box(W, (270, 267, 235.1), (155, 14, 3.7), saddle, 0.71)
box(W, (270, 450, 119), (149, 22, 238), Dark)
for j in range(8):
    box(P, (222.75 + 13.5 * j, 437, 110), (13.32, 5, 220), mul(fir, u(0.63, 1.12)), 0.16)
box(W, (270, 393, 245), (149, 143, 15), walnut, 0.39)
for j in range(12):
    box(W, (270, 460.6, j * 20 + 10), (151, 5, 19.87), mul(Oak, u(0.63, 1.03)))
finish()

start("OfficeLeaf", shop + V((215, 278, 0)), "04   The cupboard")
box(W, (55, 0, 110), (108, 4.2, 217), malachite, 0.3)
for z, h in [(55, 72), (158, 83)]:
    for s in [-1, 1]:
        box(P, (55, 2 * s, z), (74, 1.22, h), fir, 0.37)
        frame((55, 2.63 * s, z), 79, h + 4, 4.5, 2.5, walnut)
for x in [8, 102]:
    box(W, (x, 0, 110), (14, 6.9, 217), walnut, 0.46)
for z, h in [(10, 17), (105, 16), (209.5, 18)]:
    box(W, (55, 0, z), (80, 7, h), walnut, 0.39)
for z in (36, 183):
    box(Fe, (9, -3.5, z), (20, 1.27, 6), 0.46, 0.43)
    disc(Fe, (1, -4, z), 2, 12, 0.56, 10)
    for x in [5, 14]:
        bolt((x, -4.3, z), -Y, 0.82, 0.87, Bz)
box(Bz, (99, -4, 106), (10, 1.65, 21), brass, 0.72)
disc(Fe, (99, -5, 100), 1.51, 1.17, 0.3, 10, -Y)
lathe(Bz, (99, -4.4, 109), [(0, 2.75), (3, 1.46), (5, 3.19), (7, 3.8), (9, 2.97), (10, 1.53)], brass, 14, -Y)
box(Bz, (55, -3, 160), (53, 1.3, 14), brass, 0.58)
box(P, (55, -4, 160), (51, 1, 12), malachite, 0.59)
print_line("SUPPLIES", (55, -4.63, 160), 42, 5.87, ivory)
finish()
