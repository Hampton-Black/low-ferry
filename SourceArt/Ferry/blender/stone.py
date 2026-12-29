"""Masonry and foot traffic. Coords in cm from the windlass centre line, facing the street at -Y."""

R.seed(69052)
site = V((-2000, 560, 0))
stone = "Fieldstone"
aqua = "Water"
slate = (0.32, 0.435, 0.49)
old_paint = (0.16, 0.445, 0.402)
honey = (0.87, 0.584, 0.313)
wine = (0.625, 0.159, 0.086)
linen = (0.944, 0.842, 0.647)
coal = (0.13, 0.133, 0.145)
first_pail = V((-150, -60, 0))
pails = [first_pail + V((-44 * i, 4 * i, 0)) for i in range(3)]


def brick(a, b, r1, r2, z, h, tint):
    # The chamfer follows the arch of the stone. No exact copy of a block or a vertical joint.
    half = 0.5 * (r2 - r1)
    chip = u(1.2, 2.42)
    front = u(-1.65, 1.8)
    pixels = []
    faces = []
    colors = []
    # Trace outer arc counter-clockwise then reverse along the inner.
    trace = [
        (0, 0.12),
        (0.036, 0.032),
        (0.11, 0),
        (0.38, 0),
        (0.68, 0),
        (0.92, 0),
        (0.974, 0.04),
        (1, 0.14),
        (1, 0.61),
        (0.988, 0.89),
        (0.934, 1),
        (0.54, 1),
        (0.089, 1),
        (0.014, 0.929),
        (0, 0.78),
    ]
    n = len(trace)
    dent = [u(0.0, 1.8) if i in (1, 2, 5, 6) else u(0, 0.52) for i in range(n)]
    for row, (bevel, zz, shade) in enumerate(
        [(1, 0, 0.58), (0, chip, 0.88), (0, h - chip, 1), (0.98, h, 1.03)]
    ):
        for i, (x, y) in enumerate(trace):
            inset = chip * bevel + dent[i]
            theta = a + (b - a) * x + ((0.5 - x) * 2 * inset + u(-0.4, 0.4)) / r2
            rad = r2 + (r1 - r2) * y + (y - 0.5) * 2 * inset + u(-0.61, 0.61) + (1 - y) * front
            alt = z + zz + u(-0.6, 0.6)
            pixels.append(V((cos(theta) * rad, sin(theta) * rad, alt)))
            colors.append(
                mul(tint, shade * (1 - 0.59 * y) * u(0.85, 1.09) * (0.7 + 0.3 * clamp((alt - 1) / 33)))
            )
            if row:
                j = (i + 1) % n
                faces.append(((row - 1) * n + i, (row - 1) * n + j, row * n + j, row * n + i))
    faces.extend([tuple(range(n - 1, -1, -1)), tuple(range(3 * n, 4 * n))])
    # The first three top vertices are almost collinear. Project the caps explicitly.
    u0, v0 = u(0, 1), u(0, 1)
    uv = []
    for j, face in enumerate(faces):
        v1, v2 = map(pixels.__getitem__, face[:2])
        along = (v2 - v1).normalized()
        if j < len(faces) - 2:
            uv.append([(u0 + pixels[i].dot(along) / 137, v0 + pixels[i].z / 137) for i in face])
        else:
            uv.append([(u0 + pixels[i].x / 137, v0 + pixels[i].y / 137) for i in face])
    part.add(pixels, faces, stone, colors, uv)


start("WellRing", site, "01   Hand laid stone")
# Dusk down the shaft. The visual depth is contained inside the player blocker.
lathe(stone, O, [(0, 106.5), (70, 106.5), (70, 83), (1, 83)], (0.16, 0.16, 0.146), 64, closed=True)
disc("Black", (0, 0, 1), 84, 1, 0.29, 56)
for row, (z, h, count) in enumerate([(-3, 17, 20), (14, 14, 23), (28, 15, 21), (43, 14, 20), (57, 15, 16)]):
    radius = 113 if row == 4 else 109
    arc = u(-3, 0)
    widths = [u(0.71, 1.34) for i in range(count)]
    for i, w in enumerate(widths):
        extent = 2 * pi * w / sum(widths)
        shade = R.choice([(1, 0.96, 0.84), (0.79, 0.82, 0.845), (0.98, 0.884, 0.755), (0.778, 0.654, 0.555)])
        brick(
            arc + 0.002,
            arc + extent - 0.002,
            80 if row == 4 else 82,
            radius,
            z,
            h - 0.22,
            mul(shade, u(0.66, 1.05)),
        )
        arc += extent
# A worn rusty staple stays in the capstone when the chain is gone.
for x in (-8, 8):
    disc(M, (x, -105, 72), 3.6, 1.65, 0.69, 8)
tube(
    Fe,
    [(-8, -105, 69), (-8, -105, 78), (-6, -105, 80), (6, -105, 80), (8, -105, 78), (8, -105, 69)],
    1.19,
    0.6,
    8,
)
finish()


def flake(origin, r, depth, color, n=7, mat=stone, squash=0.66):
    p = V(origin)
    ring = [V((cos(i * 2 * pi / n), sin(i * 2 * pi / n) * squash, 0)) * u(0.73, 1.2) * r for i in range(n)]
    verts = [p + v * 0.99 - Z * (0.27 * depth) for v in ring] + [
        p + v * u(0.56, 0.83) + Z * depth * u(0.45, 1.07) for v in ring
    ]
    faces = [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)] + [tuple(range(n, 2 * n))]
    part.add(verts, faces, mat, [mul(color, 0.3)] * n + [mul(color, u(0.81, 1.08)) for i in range(n)])


def scrub(p, r):
    # Two or three fans of fine silver sage with their old flower stalks.
    for i in range(25):
        near = u(0, 2 * pi)
        aim = V((cos(near), sin(near), 0))
        across = Z.cross(aim)
        root = p + aim * r * u(0.0, 0.36) - Z * 1
        height = u(0.32, 1.05) * r
        k = root + aim * height * 0.32 + Z * height * 0.73
        tip = k + aim * height * 0.45 + Z * height * 0.13
        wide = across * r * u(0.014, 0.057)
        c = mul(R.choice([(0.49, 0.58, 0.338), (0.895, 0.64, 0.339), (0.72, 0.75, 0.49)]), u(0.62, 1.24))
        points = [root - wide * 0.45, root + wide * 0.45, k + wide, k - wide, tip]
        part.add(points, [(0, 1, 2, 3), (3, 2, 4)], Mt, [Dark, Dark, c, c, linen])
    for i in range(4 if r > 18 else 1):
        d = V((u(-0.6, 0.6), u(-0.6, 0.6), u(0.81, 1.4))) * r
        top = p + d
        rod(W, p, top, 0.235, Cedar, 3)
        for j in range(3):
            tip = top - d * (0.12 * j) + V((u(-2, 2), u(-2, 2), u(0.9, 2.3)))
            rod(W, top - d * (0.15 * j + 0.07), tip, 0.33, linen, 3)


start("WellYard", site, "02   Path to the houses")
# A soft apron of rubbed ground, with the same UVs as the street beneath.
N = 69
vs = []
fs = []
cs = []
for j, (r, f) in enumerate(((89, 0.23), (115, 0.33), (129, 0.415), (162, 0.578), (226, 0.7))):
    for i in range(N):
        a = i * 2 * pi / N
        rr = r + u(-1, 1) * (2 + j * j * 1.9)
        p = V((cos(a) * rr, sin(a) * rr, 0.14 + u(0, 0.05)))
        vs.append(p)
        cs.append(mul((1, 0.815, 0.651), f * u(0.86, 1.06)))
        if j:
            ix = i + (j - 1) * N
            jx = (i + 1) % N + (j - 1) * N
            fs.append((ix, ix + N, jx + N, jx))
part.add(vs, fs, T, cs, lambda j, i: ((vs[i] + site).x / 452, (vs[i] + site).y / 452), True)
# Footstones in a broad approach, worn almost level to the cracked lake bed.
for i in range(18):
    x = -190 + u(-26, 49) + i * 4
    y = -119 - i * 52 + u(-11, 22)
    if i in (1, 4, 11, 13, 16):
        continue
    flake((x, y, 0.1), u(16, 32), u(0.56, 1.89), mul((0.74, 0.63, 0.527), u(0.61, 1)), 8)
for i in range(292):
    a = u(0, 2 * pi)
    r = u(114, 160) if i < 102 else u(148, 670)
    p = V((cos(a) * r, sin(a) * r, 0.06))
    sz = u(0.7, 5.6)
    if p.y > 167 and R.random() < 0.21:
        sz *= 2.7
    flake(p, sz, u(0.19, 0.58) * sz, mul(Cedar, u(0.42, 0.975)), R.randint(4, 6))
for i in range(49):
    x = u(-745, 716)
    y = u(251, 679)
    if i < 11:
        x = R.choice([-1, 1]) * u(368, 665)
        y = u(-128, 266)
    p = V((x, y, 0))
    r = u(12, 46)
    scrub(p, r)
    flake(p + X * r * 0.47, r * 0.58, r * 0.23, mul(Oak, 0.86), 7)
for s in (-1, 1):
    for k in range(4):
        scrub(V((s * u(87, 116), u(74, 103), 0)), u(9, 24))
finish()

# A broken hitch rail defines the occupied patch of the otherwise bare floodplain.
# The cattle gate between the two runs is deliberately unobstructed.
start("WellRail", site, "02   Path to the houses")
for x1, x2 in [(-438, -107), (62, 393)]:
    for x in (x1, (x1 + x2) * 0.5, x2):
        h = u(118, 141)
        lean = u(-3, 3)
        box(W, (x, 289, h / 2), (14, 16, h), mul(Oak, u(0.74, 1.12)), 1.05, rot(lean, "Y"))
        box(M, (x, 289, 10), (15, 17, 10), 0.47, 0.51)
        hoop(Fe, (x, 274, 89), 6.2, 0.85, 0.66, Y, 12, 5)
        studs_y = (x, 278, 95)
        bolt(studs_y, -Y, 2.92, 0.58)
    for k in (0, 1):
        a = x1 + (x2 - x1) * 0.5 * k
        b = a + (x2 - x1) * 0.5
        beam(W, (a, 289, 113), (b, 289, 113), 13, 13, mul(Cedar, 0.66), 0.8)
        beam(W, (a, 279, 66), (b, 279, 62), 6.2, 15, Oak, 0.61)
        for x in (a + 3, b - 3):
            bolt((x, 275, 64), -Y, 1.61)
        for j in range(6):
            ring = (a + 19 + j * 2.8, 289, 113)
            hoop(J, ring, 10.35, 1.35, mul(Cedar, 0.6), X, 12, 5)
        if k == 0:
            sag(J, (a + 21, 282, 115), (a + 157, 282, 115), 52, 1.37, Dark, 20)
    for j in range(9):
        scrub(V((u(x1, x2), u(279, 309), -0.3)), u(12, 29))
# A spare wheel leaned against the rail.
hub = V((-285, 251, 54))
up = rot(-13, "X") @ Z
normal = rot(-13, "X") @ Y
for rad, wire, mat in [(51, 3.94, W), (54, 1.27, Fe)]:
    hoop(mat, hub, rad, wire, Dark if mat == W else 0.73, normal, 42, 8)
for i in range(14):
    a = 2 * pi * i / 14
    toward = up * cos(a) + X * sin(a)
    rod(W, hub + toward * 6, hub + toward * 50.6, 1.94, mul(Oak, u(0.61, 1.0)), 7)
disc(W, hub, 9, 27, Oak, 15, normal, 1)
for s in [-1, 1]:
    disc(Fe, hub + normal * s * 10, 9.8, 4.5, 0.47, 14, normal)
    bolt(hub + normal * s * 13.6, normal * s, 6.5)
coil((-216, 264, 1.82), 12, 6, c=Oak, width=1.61)
finish()
