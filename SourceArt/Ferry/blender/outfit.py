# The shore freight still occupies the five original collision primitives.
start("Outfit", deck, "02   Freight")
for x, y, z, dim, turn in [(2250, 400, 40, 80, 12), (2335, 430, 30, 60, -20), (2270, 395, 105, 50, 30)]:
    base = V((x, y, z)) - V(deck)
    a = rot(turn)

    def plank(p, dim, c):
        box(W, base + a @ V(p), dim, c, 0.48, a)

    half = dim * 0.5
    plank((0, 0, 0), (dim - 9, dim - 9, dim - 8), Dark)
    for s in (-1, 1):
        for k in range(5):
            m = (dim - 7) / 5
            plank(((half - 4) * s, m * (k - 2), 0), (3, m - 0.26, dim - 5), mul(Bone, u(0.47, 0.82)))
            plank((m * (k - 2), (half - 4) * s, 0), (m - 0.3, 3, dim - 5), mul(Oak, u(0.81, 1.05)))
            plank((m * (k - 2), 0, s * (half - 3)), (m - 0.23, dim - 8, 3), Oak)
        for j in [-1, 1]:
            plank(((half - 1.5) * s, (half - 3) * j, 0), (2.9, 6, dim), Oak)
            plank(((half - 1.5) * s, 0, (half - 3) * j), (2.9, dim - 12, 6), Oak)
            plank((0, (half - 1.5) * s, (half - 3) * j), (dim - 6, 2.9, 6), Cedar)
        p = V(((half - 1.6) * s, -half + 7, -half + 7))
        q = V(((half - 1.6) * s, half - 7, half - 7))
        beam(W, base + a @ p, base + a @ q, 6, 3, Cedar, 0.46, up=a @ X)
for x, y in [(2210, -380), (2290, -410)]:
    p = V((x, y, 0)) - V(deck)
    profile = [(0, 25), (7, 26), (28, 28.55), (45, 29.61), (60, 29), (83, 26), (90, 25)]
    for k in range(18):
        a = pi * k / 9
        b = pi * (k + 0.97) / 9
        col = mul(Oak, u(0.83, 1.12))
        for j in range(len(profile) - 1):
            h, r = profile[j]
            i, s = profile[j + 1]
            quad(
                W,
                [
                    p + V((r * cos(a), r * sin(a), h)),
                    p + V((r * cos(b), r * sin(b), h)),
                    p + V((s * cos(b), s * sin(b), i)),
                    p + V((s * cos(a), s * sin(a), i)),
                ],
                col,
                uv=[(k / 11, h / 153), ((k + 1) / 11, h / 153), ((k + 1) / 11, i / 153), (k / 11, i / 153)],
            )
    for z, r in [(5, 26.8), (24, 28.9), (62, 29.3), (84, 26.71)]:
        disc(M, p + Z * z, r, 4, 0.71, 18, Z, 0.52)
    disc(W, p + Z * 86, 25, 3.25, Oak, 18, Z, 0.41)
    disc(W, p + Z * 89 + X * 15, 3.1, 2.6, Dark, 8)
    hoop(J, p + Z * 89, 24, 1.28, 0.84, n=18)
# Flush square hatchways with weathered iron dogs and several strands of mooring cable.
for x, y in [(-878, -42), (327, 301), (-270, -546), (719, -219)]:
    box("Black", (x, y, 0.25), (176, 132, 0.3), 0.57)
    for k in (-1, 1):
        box(W, (x + 82 * k, y, 0.77), (11, 131, 1.33), Dark, 0.36)
        box(W, (x, y + 60 * k, 0.77), (153, 11, 1.31), Oak, 0.33)
    for i in range(7):
        box(W, (x, y + (i - 3) * 15.1, 0.72), (151, 14.33, 1.12), mul(Oak, u(0.64, 0.91)), 0.21)
    for t in (-1, 1):
        box(M, (x + 59 * t, y, 0.98), (8, 114, 1.44), 0.55, 0.52)
        for j in [-51, -12, 12, 51]:
            bolt((x + 59 * t, y + j, 1.72), Z, 1.23, 0.7)
        disc(M, (x, y + t * 42, 1.3), 9, 1.4, 0.45, 14)
        hoop(Fe, (x, y + t * 42, 2.22), 6, 1.22, 0.68, n=12)
for x, y in [(298, -721), (-905, 704), (1090, -622), (-964, -506)]:
    coil((x, y, 2.14), 7, 7, width=1.87)
    tube(
        J,
        [
            (x + 30, y, 2.2),
            (x + 30, y + 27, 2.2),
            (x + 13, y + 42, 2.2),
            (x - 30, y + 47, 2.2),
            (x - 60, y + 29, 2.2),
            (x - 89, y - 3, 2.2),
            (x - 133, y - 8, 2.2),
        ],
        1.88,
        0.74,
        6,
    )
# Bales, spare lines, russet sailcloth and salt stains clipped to the outside of the rails.
for x, sy in [(-432, -1), (942, 1), (602, -1), (-1083, 1), (240, 1)]:
    y = sy * 789
    matColor = R.choice([(0.63, 0.49, 0.357), (0.26, 0.434, 0.449), (0.64, 0.227, 0.135)])

    def cloth(i, j):
        a = i / 30
        b = j / 13
        d = sin(17 * a + 0.3 * b) + 0.48 * sin(41 * a + 2 * b) + 0.1 * sin(90 * a + b)
        t = b - 0.47
        z = 94 - abs(t) * (88 + 29 * sin(a * 3)) + d * 1.85
        if j == 6:
            z = 93.6 + d * 0.65
        return V(
            (
                x + (a - 0.5) * 106 + sin(b * 9 + a) * 1.41,
                y + sy * (5 + min(1, max(-1, t * 13)) * (10 + abs(t) * 7 + d * 2.3)),
                z,
            )
        )

    for i in range(30):
        for j in range(13):
            c = Bone if i in (2, 26) else matColor
            quad(
                C,
                [cloth(i, j), cloth(i + 1, j), cloth(i + 1, j + 1), cloth(i, j + 1)],
                mul(c, u(0.8, 1.0)),
                uv=[(i / 15, j / 8), ((i + 1) / 15, j / 8), ((i + 1) / 15, (j + 1) / 8), (i / 15, (j + 1) / 8)],
                smooth=True,
            )
# The service side of the actual bar is left clear for the existing logbook and photograph.
# Coordinates are deck local. Bar front X 1955; shelf edge X 2085.
for k in range(26):
    y = (k - 12.5) * 26.69
    box(W, (1953.1, y, 53), (5, 26.32, 101), mul(Dark, u(0.83, 1.12)), 0.65)
box(W, (1980, 0, 106.25), (64, 713, 3.89), Oak, 0.76)
for y in (-354, 354):
    box(W, (1980, y, 52), (59, 10, 103), Dark, 0.98)
    box(M, (1981, y, 96), (62, 12, 6), 0.59, 0.61)
for z in (9, 91):
    box(W, (1950, 0, z), (12, 711, 13), Oak, 0.72)
for k in range(9):
    box(W, (1949, (k - 4) * 85, 51), (9, 11, 78), Oak, 0.81)
rod(Bz, (1930, -349, 16), (1930, 349, 16), 2.81, 0.6, 9)
for y in [-328, -166, 0, 166, 328]:
    rod(Bz, (1930, y, 16), (1950, y, 12), 2.22, 0.64, 8)
for k in range(25):
    y = -335 + k * 30
    if y > 342:
        continue
    box(W, (2083.3, y, 95), (4.31, 29.76, 189), mul(Oak, u(0.68, 0.97)), 0.21)
for k in range(4):
    z = 17 + 53 * k
    box(W, (2079, 0, z), (13, 694, 7), Dark, 0.53)
    for t in range(17):
        if R.random() < 0.29:
            continue
        y = -325 + t * 39 + u(-8, 8)
        if z > 120 and y > 281:
            continue
        mat = R.choice([Teal, Red, Dark])
        scale = u(0.69, 1.34)
        lathe(Fe, (2076, y, z + 3.5), [(0, 4), (18 * scale, 4), (21 * scale, 1.64), (27 * scale, 1.64)], mat, 8)
        disc(C, (2076, y, z + 3.5 + 9 * scale), 4.18, 6.41 * scale, Bone, 8)
for k in range(6):
    box(W, (2077, -339 + k * 136, 94), (13, 8, 189), Cedar, 0.4)
for s in [-1, 1]:
    y = 320 * s
    rod(Fe, (1940, y, 385), (1940, y, 287), 1.55, 0.46, 7)
    lathe(M, (1940, y, 265), [(0, 32), (4, 32), (24, 9), (29, 7)], 0.62, 14)
    disc(L, (1940, y, 260), 10, 17, lampTint, 12)
# Carved surround. The photograph and its three real figures remain owned by the record.
for i in range(3):
    box(W, (2085, 353 + 31 * i, 95), (3.72, 30.85, 189), Oak, 0.42)
for side in (-1, 1):
    box(W, (2080, 381 + 47 * side, 96), (12, 9, 192), Dark, 0.35)
    box(W, (2080, 381, 93 + 91 * side), (12, 95, 9), Dark, 0.4)
    for q in (-1, 1):
        bolt((2078, 380 + side * 20, 150 + q * 16), X, 1.34, 0.71, Bz)
    box(W, (2080.4, 380 + side * 18.2, 150), (4, 8.5, 36), Dark, 0.44)
    box(W, (2080.4, 380, 150 + side * 13.35), (4, 33, 6.88), Dark, 0.35)
    box(Bz, (2078.2, 380 + side * 14.54, 150), (1.53, 1.41, 24), 0.97, 0.33)
    box(Bz, (2078.2, 380, 150 + side * 10.85), (1.53, 30, 1.43), 0.97, 0.32)
box(W, (2074, 380, 123), (28, 64, 6), Cedar, 0.47)
box(W, (2075, 380, 61), (26, 81, 7), Oak, 0.6)
for y in (352, 380, 407):
    lathe(Fe, (2074, y, 65), [(0, 5.9), (12, 6.5), (16, 4.1), (20, 4.1)], Teal, 12)
    disc(Bz, (2074, y, 86), 4.52, 3, 0.66, 10)
# Leather binding and brass corners surround the real written pages.
box(W, (1980, 170, 108.6), (29, 42, 1.7), (0.35, 0.098, 0.063), 0.36)
for a, b in product((-1, 1), repeat=2):
    box(Bz, (1980 + 13.3 * a, 170 + 19.6 * b, 109.55), (2.5, 2.91, 0.54), 0.78, 0.18)
disc(Fe, (1984, 204, 112), 4, 7, Teal, 12, Z, 0.62)
disc(Bz, (1984, 204, 116.1), 2.13, 2, 0.81, 9)
rod(W, (1984, 204, 117), (1976, 208, 136), 0.48, Bone, 6)
box(C, (1980, -136, 108.38), (33, 79, 0.34), (0.56, 0.47, 0.52))
for q in [-1, 1]:
    box(C, (1980, -136 + q * 33, 108.7), (33, 3, 0.21), Red)
disc(G, (1984, -125, 115), 4.6, 12.5, 0.69, 12, Z, 0.21)
disc("Black", (1984, -125, 121.34), 4.13, 0.15, 0.67, 12)
# One used table still standing on a faded woven runner. Leave Nat's station clear.
for x, y, r, h in [(1620, -432, 45, 75), (1545, -412, 16, 46), (1650, -510, 16, 46), (1925, -485, 15, 48)]:
    wide = r > 20
    disc(W, (x, y, h - 3), r, 6, Oak, 24 if wide else 16, Z, 1)
    hoop(M, (x, y, h - 3), r, 1.19, 0.77, n=24 if wide else 16)
    disc(W, (x, y, h - 11), r - 3, 10, Dark, 16, Z, 0.91)
    for k in range(4):
        a = k * 1.570796 + 0.61
        p = V((x + cos(a) * r * 0.8, y + sin(a) * r * 0.8, 0))
        q = V((x + cos(a) * r * 0.61, y + sin(a) * r * 0.61, h - 14))
        rod(W, p, q, 3.23, Oak, 9)
        rod(Fe, p, p.lerp(q, 0.08), 3.54, 0.67, 9)
    hoop(W, (x, y, 14), r * 0.73, 2.28, Dark, n=16)
    if wide:
        for j in range(9):
            offset = (j - 4) * 9.6
            w = 2 * sqrt(44**2 - (abs(offset) + 4.6) ** 2)
            box(W, (x, y + offset, h + 0.19), (w, 9.32, 0.36), mul(Cedar, u(0.56, 1.04)), 0.1)
        lathe(Fe, (x + 14, y + 5, h + 0.4), [(0, 4), (17, 4), (22, 1.7), (28, 1.7)], (0.26, 0.47, 0.32), 12)
        disc(C, (x + 14, y + 5, h + 9), 4.21, 7, Cedar, 12)
        for dx, dy in [(-19, 2), (4, 13)]:
            disc(M, (x + dx, y + dy, h + 6), 4.42, 11, 0.81, 14, Z, 0.4)
            disc("Black", (x + dx, y + dy, h + 11.56), 3.99, 0.11, 0.62, 14)
            hoop(Fe, (x + dx - 5.3, y + dy, h + 5.7), 2.83, 0.61, 0.71, axis=Y, n=12)
box(C, (1620, -424, 0.38), (273, 296, 0.47), (0.42, 0.183, 0.11), 0.17)
for s in (-1, 1):
    for off, c, w in [(1, Cedar, 3.6), (7, Dark, 6), (14, Cedar, 2.6)]:
        box(C, (1620 + s * (134 - off), -424, 0.71), (w, 293, 0.11), c)
        box(C, (1620, -424 + s * (146 - off), 0.78), (269, w, 0.11), c)
# Splintered rail, worn cleats and an empty line locker under the stern windows.
for k in range(36):
    x = 1426 + k * 24
    for sg in (-1, 1):
        box(W, (x, sg * 773, 48), (23.6, 7, 95), mul(Oak, u(0.49, 1.06)))
for s in (-1, 1):
    box(P, (1802, s * 766, 92), (904, 12, 8), Teal, 0.72)
    box(W, (1802, s * 765, 8), (904, 12, 12), Dark, 0.54)
finish()
