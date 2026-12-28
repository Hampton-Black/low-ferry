# The planks and surroundings use a common datum at the centre of the deck, Z on the soles.
deck = (4300, 0, 100)
start("Planking", deck, "01   Hull and decking")
box("Black", (0, 0, -6.8), (2600, 1600, 7), 0.28)
# Long planks. Pairs of dark nail heads follow the underlying joist spacing.
for i in range(84):
    width = 1600 / 84
    y = width * (i - 41.5)
    cuts = [0] + list(range(R.randint(2, 6), 40, R.choice([6, 7, 8, 9, 10]))) + [40]
    if cuts[-1] - cuts[-2] == 1:
        cuts.pop(-2)
    for a, b in zip(cuts, cuts[1:]):
        x0 = -1300 + a * 65
        x1 = -1300 + b * 65
        z = u(-0.105, 0.065)
        tone = mul(
            R.choice([(1, 0.82, 0.67), (0.89, 0.791, 0.68), (0.77, 0.68, 0.59), (0.955, 0.84, 0.715)]),
            u(0.7, 1.04),
        )

        def stain(pt):
            edge = min(800 - abs(pt.y), 1300 - abs(pt.x))
            return mul(tone, (0.76 + 0.24 * clamp(edge / 84.0)) * (0.61 + 0.39 * clamp((pt.z + 3.8) / 3.8)))

        box(
            W,
            ((x0 + x1) / 2, y, z - 2.15),
            (x1 - x0 - u(0.26, 0.52), width - u(0.14, 0.46), 4.3),
            stain,
            u(0.21, 0.42),
            grain=0,
        )
        for x in [x0 + u(3, 5), x1 - u(3, 5)]:
            for s in [-1, 1]:
                # Flush nail heads, only the top face is visible.
                center = V((x + u(-0.4, 0.4), y + s * u(4.6, 6.3), z + 0.048))
                r = u(0.57, 0.83)
                part.add(
                    [center + V((cos(j * pi / 3), sin(j * pi / 3), 0)) * r for j in range(6)],
                    [tuple(range(6))],
                    M,
                    u(0.19, 0.51),
                )
# Gouges, chips, flecks of bark, and drifts of grit at the seams. The middle lane stays quiet.
for i in range(1070):
    x = u(-1290, 1280)
    y = u(-782, 782) if i % 4 == 0 else R.choice([-1, 1]) * u(706, 788)
    a = V((x, y, 0.22))
    b = rot(u(-15, 15) if i % 7 else u(-150, 150)) @ X
    size = R.choice([1.3, 1.8, 3.0, 6.7, 14.0])
    v = b.cross(Z)
    part.add(
        [a - b * size, a + v * u(0.11, 0.63), a + b * size * u(0.35, 1.07)],
        [(0, 1, 2)],
        W,
        mul(R.choice([Oak, Bone, Dark]), u(0.35, 1.3)),
    )
finish()
start("Hull", deck, "01   Hull and decking")
# The stranded hull sits two centimetres below the deck. Absolute limits X 2996 to 6860.
box(M, (628, 0, -54), (3864, 1679.4, 89), 0.38, 3)
for s in [-1, 1]:
    for i in range(5):
        tone = mul(Red if i < 2 else Dark, u(0.74, 1.05))
        # Cut the 38 m hull strakes into staggered, individually caulked lengths.
        sequence = R.getstate()
        for j in range(8 + (i % 2)):
            a = max(-1304, -1304 + (j - 0.5 * (i % 2)) * 483)
            b = min(2560, -1304 + (j + 1 - 0.5 * (i % 2)) * 483)
            box(
                W,
                ((a + b) * 0.5, s * 839, -92 + i * 18.6),
                (b - a - 0.39, 5, 18.25),
                mul(tone, u(0.76, 1.04)),
                0.55,
            )
        R.setstate(sequence)
        for _ in range(6):
            R.random()
    for i in range(27):
        x = -1294 + i * 147.6
        box(M, (x, s * 843, -53), (6, 4, 96), 0.59, 0.7)
        for z in (-85, -46, -12):
            bolt((x, s * 845, z), Y)
    for i in range(8):
        box(W, (628, s * (810 + i * 0.22), -7.8), (3864, 57, 9.9), Dark, 1.25) if i == 0 else None
        box(P, (-1062 + i * 483, s * 820, -4.9), (482.8, 39.9, 5.5), (0.31, 0.39, 0.38), 0.55)
    for z in [-70, -26]:
        box(M, (628, s * 844, z), (3864, 9, 6), 0.65, 0.81)
    for i in range(6):
        box(
            W,
            (-1304, s * 420, -94.5 + i * 16),
            (4.5, 838, 15.5),
            mul(Red if i < 2 else Oak, u(0.58, 1.05)),
            0.32,
        )
    for y in [138, 235, 418, 619, 763, 829]:
        box(M, (-1309, s * y, -54), (6, 11, 94), 0.55, 1.3)
        for z in [-80, -26]:
            bolt((-1312, s * y, z), X, 2.25, 0.68)
    for z in [-74, -22]:
        box(M, (-1311, s * 420, z), (10, 832, 5), 0.42, 0.71)
    # Cork fenders, bound and suspended outboard.
    for x in (-990, -289, 410, 1012, 1880):
        lathe(J, (x, 865 * s, -84), [(0, 5), (5, 11), (14, 13), (54, 13), (60, 11), (66, 5)], 0.73, 10)
        for j in range(7):
            hoop(J, (x, s * 865, -70 + j * 6.5), 12.7, 1.46, 0.55, n=12, w=5)
        tube(J, [(x, 838 * s, -3), (x, 858 * s, -4), (x, 865 * s, -22)], 2.2, 0.78)
    for x in [-1170, -690, 710, 1238]:
        box(Fe, (x, s * 820, 1), (59, 33, 6), 0.45, 1)
        for d in [-13, 13]:
            lathe(Fe, (x + d, 820 * s, 4), [(0, 12), (5, 9), (27, 9), (28, 13), (34, 13), (35, 11)], 0.5, 12)
        for k in range(3):
            hoop(J, (x, 820 * s, 13 + k * 3.8), 24, 1.84, 0.71, n=16, w=5, oval=0.55)
        sag(J, (x + 12, s * 819, 16), (x + 103, s * 994, -101), 18, 2.6, 0.61)
# Long belly exposed under the bar.
box(W, (2030, 0, -9), (1054, 1600, 10), Dark, 1)
finish()


def railing(name, length, count, where):
    start(name, where, "01   Hull and decking")
    # Oversized faded top rail on narrow tongue-and-groove bulwarks.
    w = length / count
    for j in range(count):
        x = -length * 0.5 + w * (j + 0.5)
        for k in range(5):
            z = -35 + 16 * k
            tint = mul(
                [
                    (0.38, 0.28, 0.22),
                    (0.56, 0.42, 0.32),
                    (0.51, 0.48, 0.46),
                    (0.38, 0.52, 0.53),
                    (0.3, 0.48, 0.49),
                ][k],
                u(0.76, 1.17),
            )
            box(W if k != 3 else P, (x, 0, z), (w - 0.25, 5, 15.59), tint, 0.5)
        for d in (-1, 1):
            box(
                M if j % 3 == 0 else W,
                (x - w * 0.5 + 4.5, 0, 0),
                (9, 10, 89),
                0.52 if j % 3 == 0 else Oak,
                0.52,
            ) if d == 1 else None
            for z in (-28, 26):
                bolt((x - w * 0.5 + 4.5, 5 * d, z), Y, 1.52, 0.46)
        box(W, (x, 0, 39.5), (w - 0.2, 11.4, 10.93), mul(Cedar, u(0.83, 1)), 1.25)
        box(W, (x, 0, -41.5), (w - 0.2, 10, 7), Dark, 0.6)
        if j % 2:
            box(P, (x, 0, 28), (w - 7, 6.7, 4), Bone, 0.32)
    finish()


railing("Bulwark", 2600, 16, (4300, -795, 145))
railing("Transom", 690, 5, (3005, -455, 145))
# Gangway, in the local basis of the sloping walkable ramp, top centred on the surface.
start("Gangway", (2750, 0, 50), "01   Hull and decking")
for i in range(11):
    box(W, (0, (i - 5) * 20, -5), (510, 19.3, 10), mul(Cedar, u(0.61, 1)), 0.56)
for s in [-1, 1]:
    box(W, (0, s * 106, 0), (512, 8, 19.75), Oak, 0.9)
    for x in [-226, -116, -6, 104, 214]:
        box(W, (x, s * 117, 34), (13, 14, 99), mul(Dark, 1.42), 1.4, rot(11.31, "Y"))
        for z in [5, 69]:
            box(M, (x + (z - 34) * 0.2, s * 117, z), (14.8, 15, 7), 0.53, 0.7, rot(11.31, "Y"))
        for z in [5, 69]:
            bolt((x + (z - 34) * 0.2, s * 109, z), Y, 1.54, 0.67)
        for j in range(3):
            hoop(J, (x + 3.5, s * 117, 52 + j * 3), 9.45, 1.4, 0.92, n=12, w=5)
        if x < 214:
            sag(J, (x + 4, s * 117, 56), (x + 114, s * 117, 56), 11, 2, 0.7)
    box(W, (0, 75 * s, -11), (515, 18, 15), Dark, 1)
    for i in range(17):
        bolt((-234 + i * 29, 89 * s, 0.21), Z, 0.93, 0.4)
for j in range(12):
    box(W, (-228 + 41 * j, 0, 0.77), (5.5, 203, 1.56), mul(Oak, 1.17), 0.4)
finish()
# The fight bar closes only during the job.
start("Latch", (3000, 0, 100), "06   Moving pieces")
for s in [-1, 1]:
    box(W, (0, 125 * s, 50), (10, 10, 100), Dark, 0.7)
    box(M, (0, 125 * s, 94), (13, 13, 12), 0.57, 1)
box(P, (0, 0, 95), (9.9, 257, 10), (0.62, 0.25, 0.12), 0.84)
for y in range(-112, 113, 37):
    box(W, (0, y, 95), (10.42, 12, 10.2), Cedar, 0.1)
finish()


# Different freight families with a common collision envelope. Marks remain legible on both faces.
def freight(name, dims, variant, at):
    start(name, at, "02   Freight")
    x, y, z = V(dims) * 0.5
    tint = [Cedar, Oak, Bone, Oak, Cedar][variant]
    edge = [Oak, Teal, (0.49, 0.34, 0.26), (0.39, 0.45, 0.40), Red][variant]

    def stain(c):
        def weather(p):
            k = clamp((p.z + z) / z * 0.92)
            return mul(c, 0.55 + 0.48 * sqrt(k))

        return weather

    box("Black", O, (2 * x - 10, 2 * y - 10, 2 * z - 8), 0.78, 0.6)
    # Split one cover into a pair of strapped sea chests.
    levels = 2 if variant in (1, 4) else 1
    for lv in range(levels):
        t = z / levels
        h = -z + t + lv * t * 2
        for side in [-1, 1]:
            xp = side * (x - 5.05)
            yp = side * (y - 5)
            n = round((y - 4) * 2 / 16)
            gap = (y * 2 - 8) / n
            for j in range(n):
                box(
                    W,
                    (xp, -y + 4 + gap * (j + 0.5), h),
                    (3, gap - 0.37, 2 * t - 4),
                    stain(mul(tint, u(0.64, 1.16))),
                    0.4,
                )
            for j in range(4):
                box(
                    W,
                    (-x + 5.5 + (x * 2 - 11) / 4 * (j + 0.5), yp, h),
                    ((x * 2 - 11) / 4 - 0.26, 3, 2 * t - 5),
                    stain(mul(tint, u(0.66, 1.1))),
                    0.4,
                )
            for e in [-1, 1]:
                box(
                    W,
                    ((x - 1.83) * side, (y - 5.1) * e, h),
                    (3.59, 10.04, 2 * t - 0.31),
                    stain(mul(edge, u(0.88, 1.11))),
                    0.43,
                )
                box(
                    W,
                    ((x - 7.4) * e, (y - 1.8) * side, h),
                    (7.9, 3.5, 2 * t - 0.36),
                    stain(mul(edge, u(0.87, 1.14))),
                    0.52,
                )
                box(W, ((x - 1.86) * side, 0, h + (t - 5.1) * e), (3.55, 2 * y - 20.2, 9.88), stain(edge), 0.5)
                box(W, (0, (y - 1.89) * side, h + (t - 5.34) * e), (2 * x - 23, 3.7, 10.1), stain(edge), 0.52)
                for k in [-1, 1]:
                    bolt((x * side, (y - 5) * k, h + (t - 5.4) * e), X, 1.45, 0.53)
                    bolt(((x - 7) * k, y * side, h + (t - 5.3) * e), Y, 1.31, 0.53)
                if variant in (0, 2, 3):
                    # Wide lap braces and their blackened studs.
                    if e > 0 or variant == 2:
                        p = V(((x - (2.23 if e < 0 else 1.65)) * side, (-y + 12.7) * e, h - t + 12))
                        q = V(((x - (2.23 if e < 0 else 1.65)) * side, (y - 12.7) * e, h + t - 12))
                        beam(W, p, q, 10.83, 2.33 if e < 0 else 3.28, stain(mul(Cedar, 0.93)), 0.44, up=X)
                        for pt in [p.lerp(q, 0.046), q.lerp(p, 0.046)]:
                            bolt(pt + X * (side * 1.67), X, 1.4, 0.61)
            if variant in (1, 4, 3):
                for e in [-1, 1]:
                    a = (y - 14) * e
                    box(M, (side * (x - 0.54), a, h), (1.0, 4.25, 2 * t - 0.44), 0.51, 0.17)
                    box(M, (0, a, h + t - 0.6), (2 * x - 1, 4.2, 1), 0.58, 0.17)
                    for b in [-1, 1]:
                        bolt((side * x, a, h + (t - 4) * b), X, 0.95, 0.88)
            # Hand holds cut in the short side rails.
            box(W, (0, side * (y - 2), h + 1), (30, 3.8, 10), mul(edge, 0.94), 0.64)
            box("Black", (0, side * (y - 0.07), h + 0.7), (20, 0.36, 4.5), 0.39, 0.16)
            for a in [-12, 12]:
                bolt((a, side * y, h), Y, 1, 0.43)
            if lv == levels - 1 and variant in (1, 4):
                letters(
                    "L • F" if variant == 1 else "27",
                    (side * (x - 3.23), 0, h + 3.6),
                    min(2 * y - 42, 40),
                    11,
                    (0.13, 0.092, 0.066) if variant == 4 else Bone,
                    side,
                )
                box(K, (side * (x - 3.18), 0, h - 5), (0.32, 25, 1.3), (0.17, 0.116, 0.085))
            if variant == 0 and side < 0:
                for s1 in [-1, 1]:
                    star((side * (x - 3.1), 27 * s1, h - side * s1 * 30), 6.7, (0.14, 0.107, 0.083), side)
        for k in range(5):
            box(
                W,
                ((k - 2) * (2 * x - 8) / 5, 0, h + t - 2.67),
                ((2 * x - 8) / 5 - 0.3, 2 * y - 9, 4.5),
                stain(mul(tint, u(0.75, 1.15))),
                0.46,
            )
        if variant == 3:
            for b in [-1, 1]:
                a = V((b * (x - 1.7), -y + 12.7, h + t - 12))
                q = V((b * (x - 1.7), y - 12.7, h - t + 12))
                beam(W, a, q, 9.3, 3.48, stain(edge), 0.53, up=X)
    if variant == 0:
        # Haldane's crate. Frayed lashing with a rope handle on each end, old strap and catch.
        for e in [-1, 1]:
            for j in range(2):
                d = e * (y - 18 - j * 2.35)
                tube(
                    J,
                    [
                        (-x - 0.5, d, -z + 1),
                        (-x - 0.5, d, z - 1),
                        (-x + 1.5, d, z + 0.38),
                        (x - 1.3, d, z + 0.38),
                        (x + 0.6, d, z - 1),
                        (x + 0.6, d, -z + 2),
                    ],
                    0.95,
                    0.77,
                    7,
                )
            tube(
                J,
                [
                    (-10, e * y, 6),
                    (-10, e * (y + 2), 4),
                    (0, e * (y + 2), -3),
                    (10, e * (y + 2), 4),
                    (10, e * y, 6),
                ],
                0.93,
                0.88,
                7,
            )
            for k in [-1, 1]:
                box(M, (k * (x - 0.31), e * (y - 6), z - 5), (1.07, 12, 10), 0.64, 0.23)
                bolt((k * x, e * (y - 4), z - 4), X, 1.31, 0.84)
            box(M, (e * (x - 0.35), 0, z - 7), (0.87, 11, 14), 0.57, 0.31)
            box(Fe, (e * (x + 0.23), 0, z - 7), (1.1, 4.6, 10), 0.82, 0.29)
            disc(M, (e * (x + 1.28), 0, z - 6), 1.18, 7, 0.94, 10, Y)
        letters("EXPRESS", (x - 3.09, -26, 29), 32, 7, (0.085, 0.071, 0.062), 1)
    finish()


freight("Express", (60, 140, 120), 0, (5210, 0, 160))
freight("Stores", (60, 120, 130), 1, (3580, 316, 165))
freight("Freight", (60, 120, 130), 2, (4300, 348, 165))
freight("Case", (80, 80, 130), 3, (5080, 380, 165))
freight("Tea", (80, 80, 130), 4, (5000, 600, 165))
