# The ferry is grounded. Layered dry ridges close the horizon in both camera modes.
start("Sky", (0, 0, 0), "07   Dry lake")
vs = []
fs = []
uv = []
steps = 128
rows = 30
for i in range(rows + 1):
    a = radians(-8 + 97.62 * i / rows)
    for j in range(steps):
        t = j * 2 * pi / steps
        vs.append(V((cos(a) * cos(t), cos(a) * sin(t), sin(a))) * 16000)
        if i == rows:
            continue
        s = j + steps * i
        v = (j + 1) % steps + steps * i
        fs.append((s, s + steps, v + steps, v))
        uv.append(
            [
                (j / steps, clamp((math.degrees(a)) / 90)),
                (j / steps, clamp((math.degrees(a) + 97.62 / rows) / 90)),
                ((j + 1) / steps, clamp((math.degrees(a) + 97.62 / rows) / 90)),
                ((j + 1) / steps, clamp(math.degrees(a) / 90)),
            ]
        )
# Leave a fraction of a texel at the wrap line.
uv = [[(s, max(0.001 + i // steps * 0.001, min(0.998, t))) for s, t in face] for i, face in enumerate(uv)]
part.add(vs, fs, H, 1, uv)
finish()
start("Basin", O, "07   Dry lake")


def ground_color(x, y):
    h = (
        0.67
        + 0.088 * sin(0.0013 * x + 0.0018 * y)
        + 0.064 * sin(0.0047 * y - 0.0057 * x)
        + 0.054 * cos(0.0082 * x + 0.0061 * y)
        + 0.059 * sin(0.0133 * y - 0.0168 * x)
    )
    wear = exp(-(((abs(y) - 81) / 35) ** 2)) if -5500 < x < 2400 else 0.0
    road = clamp((253 - abs(y)) / 85) * clamp((2740 - x) / 455) * clamp((x + 5520) / 522)
    h *= 1 - road * (0.24 + wear * 0.23)
    return mul((1, 0.894, 0.759), h)


stations = sorted(set([*range(-10000, 10001, 275), -41000, -24100, -16000, 13500, 23100, 41000]))
beamY = sorted(set([*range(0, 4100, 185), 65, 93, 157, 200, 241, 266, 5800, 9000, 12100, 15100, 21000, 26000]))
lines = sorted(set(beamY + [-v for v in beamY]))
vs = []
fs = []
colors = []
for i, x in enumerate(stations):
    for j, y in enumerate(lines):
        t = len(vs)
        xx = x + u(-55, 55)
        yy = y + u(-4, 4)
        # Same height as the collision plane throughout town. Slight rises beyond the wreck.
        z = clamp((abs(y) - 1520) / 2000) * u(1, 29)
        vs.append(V((xx, yy, z)))
        colors.append(ground_color(xx, yy))
        n = len(lines)
        if i and j:
            fs.append((t - n - 1, t - 1, t, t - n))
part.add(vs, fs, T, colors, lambda j, i: (vs[i].x / 452, vs[i].y / 452), True)


# Separate rings of sedimentary rock, eroded bluffs with abrupt caps tapering to alluvial fans.
def ridge(layer, radius, lift, freq, col):
    # A low band of foothills, a broken escarpment and high sandstone buttes.
    N = 1072 if layer == 0 else 755
    a = np.linspace(0, 2 * pi, N, endpoint=False)
    g = np.random.default_rng(270 + layer)

    def octave(k, amp):
        vals = g.uniform(-amp, amp, k)
        return np.interp(a, np.linspace(0, 2 * pi, k + 1), np.r_[vals, vals[0]])

    def fbm(k, amp):
        return sum(octave(k * 2**j, amp * 0.57**j) for j in range(5))

    def smooth1(arr, s):
        for _ in range(s):
            arr = (np.roll(arr, -1) + 2 * arr + np.roll(arr, 1)) * 0.25
        return arr

    bowl = fbm(18, 0.183) + 0.025 * np.sin(7 * a + 0.26) + fbm(32, 0.07)
    plate = np.zeros(N)
    if layer != 2:
        for j in range(15 if layer == 0 else 6):
            mid = g.random() * 2 * pi
            width = g.uniform(1.4, 8.2)
            h = g.uniform(0.27, 0.84)
            delta = abs(((a - mid + pi) % (2 * pi) - pi) * 180 / pi)
            outside = np.maximum((delta - width) / width, 0.0)
            plate = np.maximum(plate, h * np.exp(-((outside * 3.1) ** 1.38)))
    h = lift * (0.72 + smooth1(bowl, 2) + plate + octave(N // 2, 0.024))
    extent = radius * (1 + smooth1(fbm(12, 0.071), 7))
    flutes = fbm(84, 0.007)
    nstrata = [
        (-0.06, 0.62),
        (0.13, 0.726),
        (0.317, 0.825),
        (0.475, 0.913),
        (0.498, 0.922),
        (0.597, 0.944),
        (0.655, 0.969),
        (0.737, 0.977),
        (0.83, 0.986),
        (0.93, 0.991),
        (0.966, 0.998),
        (1, 1),
        (1.004, 1.09),
    ]
    n = len(nstrata)
    vs = []
    cs = []
    fs = []
    faceuv = []
    for j, (t, q) in enumerate(nstrata):
        scale = 1 if layer == 0 else 1.6
        step = extent * (q + flutes * 0.6 * smooth1(np.ones(N), 1)) + radius * smooth1(octave(172, 0.0025), 1)
        z = h * (t + fbm(42, 0.011)) - 103
        weather = fbm(47, 0.067)
        for i, theta in enumerate(a):
            p = V((cos(theta) * step[i], sin(theta) * step[i], z[i]))
            vs.append(p)
            v = [0.68, 0.75, 0.84, 0.81, 0.672, 0.76, 0.69, 0.74, 0.82, 0.79, 0.75, 0.86, 0.88][j]
            c = mul(col, (v + weather[i]) * (0.82 + 0.16 * cos(3 * theta)))
            cs.append(c)
            if j == 0:
                continue
            x = (i + 1) % N
            y = (j - 1) * N
            b = j * N
            fs.append((y + i, b + i, b + x, y + x))
            us = radius * 2 * pi / N / 1447
            v0 = t * lift / 1240
            v1 = nstrata[j - 1][0] * lift / 1240
            faceuv.append([(i * us, v1), (i * us, v0), ((i + 1) * us, v0), ((i + 1) * us, v1)])
    part.add(vs, fs, Mt, cs, faceuv, True)


ridge(0, 43800, 4280, 9, (0.925, 0.684, 0.587))
ridge(1, 25600, 1640, 12, (0.63, 0.41, 0.354))
ridge(2, 16200, 661, 15, (0.55, 0.404, 0.334))
finish()
# Dry shoreline. Only low drift and broken fittings break the silhouettes in the lanes.
start("Shore", (0, 0, 0), "07   Dry lake")
# Bent telegraph wire follows the rutted track, then vanishes toward the basin rim.
for s in [-1, 1]:
    last = None
    for i in range(10):
        x = 2250 - 1595 * i
        y = s * (1680 + i * 94 + u(-99, 99))
        p = V((x, y, 0))
        top = p + V((u(-13, 13), u(-36, 36), u(674, 773)))
        rod(W, p, top, 12, Dark, 9)
        prev = last
        for k in range(2 if s < 0 else 1):
            mid = top - Z * (32 + 76 * k)
            box(W, mid, (14, 211, 14), Oak)
            for h in [-1, 1]:
                beam(Fe, mid - Z * 68, mid + Y * (66 * h), 6, 6, 0.51)
                for index in [1, 2]:
                    at = mid + Y * (h * (index * 43))
                    rod(Fe, at, at + Z * 21, 4, 0.63, 6)
                    disc(Fe, at + Z * 16, 6.3, 9, 0.71, 8)
                    if prev is not None and (k or index == 2):
                        sag(M, prev + (at - top) + Z * 18, at + Z * 18, u(42, 89), 1.05, 0.51, 14, 4)
        last = top
# Pilings of a landing left high and dry, a few sloping walk boards, scattered dock rope.
for s in [-1, 1]:
    for j in range(17):
        p = V((2250 + j * 359 + u(-17, 17), s * (1221 + u(-35, 35)), 0))
        h = u(42, 193)
        ang = rot(u(-13, 13), "Y")
        top = p + ang @ Z * h
        rod(W, p, top, 18, mul(Oak, u(0.71, 1.34)), 9)
        disc(M, top - Z * 10, 18.6, 12, 0.71, 9, ang @ Z)
        if j % 5 == 2 or j % 5 == 3:
            sag(J, last - Z * 20, top - Z * 20, 34, 2.34, 0.79, 10)
        last = top
    for j in range(8):
        p = V((3100 + j * 179, s * 985, 0))
        box(W, p + Z * 27, (164, 15, 35), Dark, 1.5, rot(14 * s, "X"))
        for k in range(R.randint(1, 7)):
            box(
                W,
                p + V((k * 21 - 76, s * 36, 50 + u(-6, 6))),
                (20, u(120, 241), 6),
                mul(Cedar, u(0.64, 1)),
                0.7,
                rot(u(-14, 16), "Z") @ rot(u(-27, 22), "X"),
            )
    for j in range(4):
        p = V((2872 - 55 * j, s * (712 + j * 83), 0))
        rod(W, p, p + Z * (93 + j * 5), 17, mul(Oak, u(0.72, 1.21)), 10)
        disc(M, p + Z * (75 + j * 5), 18, 11, 0.77, 10)
    coil((2861, 770 * s, 2.3), 11, 5, c=0.61, width=1.8)
# Desert plants and rubble are silhouettes, well clear of the gangway and the path to the bar.
for i in range(648):
    s = R.choice([-1, 1])
    x = u(-8600, 11900)
    y = s * (u(1360, 8660) if i > 145 else u(1080, 2150))
    p = V((x, y, clamp((abs(y) - 1420) / 1990) * 6))
    r = u(7, 54)
    if i % 3 == 0:
        h = u(0.33, 0.76) * r
        lathe(
            Mt,
            p,
            [(-13, r), (0.55 * h, r * 0.89), (0.84 * h, r * 0.72), (h, r * 0.44)],
            mul(Cedar, u(0.53, 0.84)),
            6,
            V((u(-0.41, 0.41), u(-0.37, 0.37), 1)),
            cap=False,
        )
    else:
        shade = mul((0.65, 0.52, 0.23), u(0.76, 1.12))
        for k in range(10):
            a = u(0, 6.28)
            d = V((sin(a), cos(a), 0))
            o = p + d * r * u(0.04, 0.65) - Z * 2
            tip = o + Z * r * u(0.55, 1.47) + d * r * u(0.5, 1.2)
            v = Z.cross(d) * r * u(0.038, 0.13)
            part.add([o - v, o + v, tip], [(0, 1, 2)], Mt, [mul(shade, 0.3), mul(shade, 0.4), shade])
# Low timber parapets cap the nearest silhouettes in the view over the stern.
for x, y, a, b in [
    (1275, -750, 650, 600),
    (800, 725, 700, 550),
    (-600, -750, 700, 600),
    (-650, 750, 800, 600),
    (-2050, -725, 600, 550),
    (-3600, -725, 700, 550),
]:
    if x == -600:
        # The separate Pike room now owns the roof, siding and open sash. Skip
        # the old 39 boxes and 16 board tints without re-rolling the rest of town.
        for _ in range(39 * 6 + 16):
            R.random()
        continue
    box(W, (x, y, 322), (a + 74, b + 92, 13), Dark, 0.73)
    for s in [-1, 1]:
        x1 = x + (a / 2 - 5) * s
        if s == 1:
            for j in range(16):
                box(
                    W if j % 5 != 0 else P,
                    (x1 + 7, y, 10 + j * 20),
                    (4.9, b - 0.3, 19.74),
                    mul(Oak if x > 0 else Teal, u(0.67, 1)),
                )
            # Faint painted advertisement on the blank back of the provisions shed.
            if x == 1275:
                letters("DRY GOODS", (x1 + 11, y, 168), 389, 65, (0.835, 0.606, 0.343), 1)
                for z in (122, 212):
                    box(W, (x1 + 10, y, z), (2, 402, 4), Cedar)
            if x == 800:
                letters("FEED", (x1 + 11, y, 173), 215, 59, (0.676, 0.488, 0.301), 1)
            for q in [-1, 1]:
                box(W, (x1 + 9, y + q * (b * 0.5 - 31), 154), (9, 15, 309), Dark)
                box(W, (x1 + 11, y, 151 + 139 * q), (9, b, 14), Oak)
        box(W, (x1, y, 337), (15, b + 80, 24), Oak, 0.72)
        box(W, (x1, y, 207), (15, b + 12, 11), Dark, 0.68)
        for t in [-1, 1]:
            box(W, (x1, y + t * (b / 2 - 4), 162), (16, 16, 324), Dark, 0.59)
        for j in range(3):
            box(P, (x1 + 4 * s, y, s * 11 + 279 + 16 * j), (9, b + 33, 15.74), Teal if s == 1 else Oak)
        box(W, (x, y + (b / 2 + 4) * s, 331), (a + 72, 14, 27), Oak)
    box(M, (x - 136, y + 56, 366), (40, 38, 95), 0.67, 0.8)
    box(M, (x - 136, y + 56, 421), (53, 44, 15), 0.84, 0.8)
    # Only the elevations in the player's sightline off the stern. Leave every door
    # and window in the remaining rooms open.
    seq = R.getstate()
    side = -1 if y > 0 else 1
    front = y + side * (b / 2 + 2.37)
    door, window, half, bottom, top = {
        1275: (1275, 1090, 60, 95, 205),
        800: (800, 600, 60, 95, 205),
        -650: (-600, -880, 60, 95, 205),
        -2050: (-2050, -2230, 60, 95, 205),
        -3600: (-3400, -3720, 90, 85, 215),
    }[x]
    tint = {
        1275: (0.32, 0.46, 0.453),
        800: (0.77, 0.646, 0.45),
        -650: (0.55, 0.327, 0.23),
        -2050: Oak,
        -3600: (0.656, 0.674, 0.59),
    }[x]
    edges = [x - a / 2, window - half, window + half, door - 70, door + 70, x + a / 2]
    for j, (lo, hi) in enumerate(zip(edges, edges[1:])):
        tops = [(0, 320)] if j != 1 and j != 3 else ([(0, bottom), (top, 320)] if j == 1 else [(230, 320)])
        for z0, z1 in tops:
            n = max(1, round((hi - lo) / 19))
            for i in range(n):
                w = (hi - lo) / n
                at = lo + (i + 0.5) * w
                box(
                    P if (i + j) % 4 else W,
                    (at, front, (z0 + z1) * 0.5),
                    (w - 0.31, 4.1, z1 - z0 - 0.21),
                    mul(tint, u(0.7, 1.21)),
                    0.28,
                )
    for e in (x - a / 2 + 6, x + a / 2 - 6):
        box(W, (e, front + side * 4, 155), (14, 12, 310), Oak, 0.53)
    for mid, halfwidth, z0, z1 in [(window, half, bottom, top), (door, 70, 0, 230)]:
        for j in (-1, 1):
            box(
                W,
                (mid + j * (halfwidth + 5), front + side * 3, (z0 + z1) / 2),
                (10, 13, z1 - z0 + 1),
                Dark,
                0.61,
            )
        box(W, (mid, front + side * 5, z1 + 7), (2 * halfwidth + 30, 21, 14), Oak, 0.65)
        if z0 > 0:
            box(W, (mid, front + side * 4, z0 - 4.4), (2 * halfwidth + 30, 19, 8), Oak, 0.52)
    for z, c, h in [(313, Dark, 14), (329, Oak, 11), (353, tint, 34), (377, Cedar, 14)]:
        box(W, (x, front + side * 6, z), (a + 60, 16, h), c, 0.66)
    for t in (-1, 1):
        for r in (80, 285):
            box(W, (x + t * (a / 2 - r), front + side * 8, 342), (9, 17, 60), Dark, 0.54)
    # No alteration to the telegraph office's rear closet or to the south-facing window.
    if x > 0:
        for j in range(16):
            box(W, (x - a / 2 - 1.9, y, 10 + 20 * j), (4, b, 19.72), mul(tint, u(0.66, 1.12)))
    R.setstate(seq)
finish()
# An old ranch pump and its tail, cut against the horizon. Well outside the shootable area.
start("Pump", (1360, -2430, 0), "07   Dry lake")
for sx, sy in product([-1, 1], repeat=2):
    root = V((147 * sx, 147 * sy, 0))
    top = V((25 * sx, 25 * sy, 866))
    beam(W, root, top, 15, 15, Dark, 1.21)
    for j in range(4):
        pa = root.lerp(top, j / 4)
        pb = root.lerp(top, (j + 1) / 4)
        q = pb.copy()
        q.x *= -1
        rod(M, pa, q, 2.39, 0.63, 5)
        q = pb.copy()
        q.y *= -1
        rod(M, pa, q, 2.39, 0.63, 5)
        q = pa.copy()
        q.y *= -1
        if sy > 0:
            beam(W, pa, q, 11, 10, Oak)
box(W, (0, 0, 857), (191, 202, 14), Oak, 1)
rod(M, (0, 0, 800), (0, 0, 1006), 12, 0.84)
rod(Fe, (100, 0, 978), (-333, 0, 978), 9, 0.73)
box(M, (-284, 0, 979), (156, 7, 105), Rust, 1.2)
finish()
start("Vanes", (1470, -2430, 978), "07   Dry lake")
for j in range(18):
    a = 2 * pi * j / 18
    v = Y * cos(a) + Z * sin(a)
    t = X.cross(v)
    rod(Fe, O, v * 181, 2.2, 0.52, 5)
    p = v * 59
    q = v * 195
    # Thin tapered blades tilt away from the wind.
    quad(
        Mt,
        [p - t * 7, p + t * 7 - X * 6, q + t * 22 - X * 11, q - t * 20 + X * 6],
        mul(Rust if j % 4 == 0 else (0.48, 0.44, 0.42), u(0.61, 1.1)),
    )
for r in [66, 179]:
    hoop(M, O, r, 2.41, 0.73, axis=X, n=36, w=5)
disc(M, O, 19, 36, 0.72, 10, X)
finish()
# Backlit motes, paired with slow group motion. No particles obscure the crosshair.
start("Motes", (4420, -84, 232), "06   Moving pieces")
for j in range(93):
    p = V((u(-357, 357), u(-511, 511), u(-111, 144)))
    x, y, z = basis((u(-1, 1), u(-1, 1), u(-1, 1)))
    r = u(0.28, 1.27)
    part.add([p - x * r, p + y * r, p + x * r], [(0, 1, 2)], A, mul((1, 0.76, 0.429), u(0.41, 1)))
finish()
