"""A lamp over three settings. The chair and dish remain when the other line comes home."""

R.seed(512)
house_at = V((-3600, -725, 0))
parlor = "03   Supper"
spruce = (0.291, 0.443, 0.421)
butter = (0.89, 0.75, 0.477)
clay = (0.542, 0.185, 0.086)
supper = V((-120, 75, 0))
sash = Elevation(275 * Y, Y)
side_window = Elevation(-350 * X, -X)

start("StreetHome", house_at, parlor)
floorboards(700, 550, 320)
sash.wall(700, 320, spruce, [(-120, 180, 85, 215), (200, 140, 0, 230)], butter)
side_window.wall(550, 320, spruce, [(25, 140, 95, 205)], butter)
Elevation(-275 * Y, -Y).wall(700, 320, spruce, trim=butter)
Elevation(350 * X, X).wall(550, 320, spruce, trim=butter)
sash.surround(-120, 180, 85, 215, cream)
side_window.surround(25, 140, 95, 205, cream)
sash.surround(200, 140, 0, 230, cream)
sash.plank(200, -11, 115, 141, 10, 230, pitch)
# A single dark door in a bay with two narrow sidelights.
for dx in (-1, 1):
    p = 200 + dx * 59
    sash.plank(p, -4, 114, 19, 7, 227, canal, W, 0.57)
    for dz in (103, 146, 189):
        sash.plank(p, 0.6, dz, 14, 2, 36, (0.39, 0.181, 0.051), Vt, 0.27)
        sash.picture(p, 1.3, dz, 17, 42, 2, 2.5, pine)
sash.plank(200, -4, 115, 95, 7, 228, canal, P, 0.59)
for dx in (-1, 1):
    for z, h in ((56, 77), (161, 103)):
        sash.picture(200 + dx * 21, 1, z, 36, h, 6, 4, pine, W, 0.54)
        sash.plank(200 + dx * 21, 1.6, z, 28, 3, h - 9, Dark, W, 0.48)
sash.plank(161, 5, 101, 7, 2, 21, brass, Bz, 0.71)
disc(Bz, sash(161, 9, 104), 3.8, 7, brass, 14, Y, 1.3)
roof(700, 550, 322, 123, cream, (0.46, 0.48, 0.497))
# A brick flue directly above the cookstove.
for j in range(11):
    for s in sides:
        pos = V((196, -169, 361 + 11 * j))
        m = rot(90 * (j % 2))
        box(stone, pos + m @ X * 12 * s, (23.6, 47.5, 10.75), aged((0.69, 0.324, 0.196)), 0.46, m)
box(stone, (196, -169, 480), (63, 63, 12), Dark, 0.74)
disc(M, (196, -169, 497), 16, 29, 0.79, 11)
disc(M, (196, -169, 513), 21, 6, 0.53, 11)

# An open gallery. All three porch posts are outside the window, door and inspection lane.
deckwalk(sash, -350, 350, 114, -17)
for x in (-333, 54, 333):
    p = sash(x, 98, 0)
    lathe(
        W,
        p,
        [
            (0, 9),
            (22, 9),
            (26, 6),
            (67, 6),
            (72, 9),
            (81, 9),
            (86, 5.7),
            (172, 5.1),
            (180, 6.4),
            (183, 5.2),
            (217, 7),
            (230, 11),
            (245, 11),
        ],
        aged(cream),
        8,
        theta=pi / 8,
    )
    for s in sides:
        if abs(x + s * 53) > 360:
            continue
        beam(W, p + Z * 184, p + Z * 240 + X * s * 56, 7, 8, pine, 0.62)
    for z in (72, 181, 226):
        disc(P, p + Z * z, 9, 5, canal, 8)
    beam(W, p + Z * 211, p + Z * 268 - Y * 81, 7, 9, Dark, 0.51)
sash.plank(0, 98, 246, 737, 14, 18, cream, W, 0.84)
sash.plank(0, 121, 243, 735, 10, 10, canal, W, 0.61)
for x, step in boards(-369, 369, 28):
    sash.plank(x, 62, 263, step - 0.15, 135, 5, aged(Oak), W, 0.36, rot(-14, "X"))
    sash.plank(x, 62, 266.48, step - 0.13, 135, 2, aged((0.55, 0.492, 0.354)), M, 0.19, rot(-14, "X"))
for x in (-293, 272):
    oil_lamp(sash(x, 32, 186), 0.71)
    rod(Fe, sash(x, 34, 201), sash(x, 34, 266), 0.97, 0.88, 6)
for face, mid, w, lo, hi in [(sash, -120, 180, 85, 215), (side_window, 25, 140, 95, 205)]:
    face.picture(mid, -10, (lo + hi) / 2, w, hi - lo, 10, 5, Dark)
    face.plank(mid, -12, hi - 23, w, 5, 4, pine, W, 0.26)
    for i in (-1, 0, 1):
        face.plank(mid + w * i / 4, -12, hi - 12, 3, 6, 21, pine, W, 0.24)
    for s in sides:
        face.plank(mid + s * (w / 2 + 37), 8, (lo + hi) / 2, 44, 5, hi - lo, indigo, P, 0.54)
        face.picture(mid + s * (w / 2 + 37), 12, (lo + hi) / 2, 44, hi - lo, 4, 4, pine)
        for j in range(12):
            face.plank(
                mid + s * (w / 2 + 37), 11, lo + 11 + 8 * j, 35, 4, 6.6, aged(canal), W, 0.28, rot(25, "X")
            )
finish()


def drape(f, mid, half, height, side):
    # Bunched at the cord, with a striped hem that follows the folds.
    rows = 18
    cols = 20
    verts = []
    faces = []
    colors = []
    for j in range(rows + 1):
        t = j / rows
        gather = 1 - exp(-(((t - 0.43) * 5.8) ** 2))
        for i in range(cols + 1):
            q = i / cols
            x = side * (half + 9 - q * (13 + gather * half * 0.29 + 8 * t))
            y = -32 - 3.16 * cos(q * 8 * pi + 0.32 * sin(t * 7)) * (0.36 + gather)
            z = height - 4 - (1 - t) * (height - 66 + 3 * sin(q * 8 * pi))
            verts.append(f(mid + x, y, z))
            colors.append(mul(clay if j in [1, 3, 16] else cream, 0.73 + 0.16 * cos(q * 8 * pi)))
            if i * j:
                m = len(verts) - 1
                faces.append((m - cols - 2, m - cols - 1, m, m - 1))
    part.add(verts, faces, C, colors, smooth=True)
    a = f(mid + side * (half + 3), -32, height - 4 - 0.57 * (height - 66))
    hoop(Bz, a, 8, 0.91, brass, Z, 14, 5)
    rod(J, a - X * side * 5, a - X * side * 8 - Z * 20, 0.86, 0.84, 6)


def chair(center, yaw):
    turn = rot(yaw)
    p = V(center)

    def q(x, y, z):
        return p + turn @ V((x, y, z))

    for s in sides:
        for t in sides:
            rod(W, q(s * 19, t * 19, 1), q(s * 16, t * 16, 43), 2.7, pitch, 7)
        rod(W, q(16, s * 17, 16), q(-18, s * 17, 16), 1.54, Oak, 7)
        rod(W, q(-17, s * 17, 42), q(-24, s * 17, 96), 2.71, Oak, 8)
        disc(Bz, q(-24, s * 17, 97), 3, 3, 0.81, 10)
    for j in range(5):
        box(W, q(-16 + 8 * j, 0, 44), (7.84, 40, 4.3), aged(pine), 0.42, turn)
    for h in (57, 72, 87):
        box(W, q(-17 - (h - 42) * 0.13, 0, h), (4, 33, 7), aged(pine), 0.61, turn @ rot(-7, "Y"))


def crock(at, size, tint):
    lathe(
        porcelain,
        at,
        [(z * size, r * size) for z, r in [(0, 5), (1, 6), (10, 7.3), (15, 7), (19, 4), (22, 4.1), (23, 5)]],
        tint,
        12,
    )
    disc(P, V(at) + Z * 23 * size, 5.1 * size, 1.2 * size, Oak, 10)


start("StreetSupper", house_at, parlor)
for f, mid, w, h in [(sash, -120, 180, 215), (side_window, 25, 140, 205)]:
    rod(Bz, f(mid - w * 0.64, -33, h), f(mid + w * 0.64, -33, h), 1.78, 0.84, 9)
    for s in sides:
        drape(f, mid, w / 2, h, s)
for pos, yaw in [((-108, 0, 0), 0), ((0, -78, 0), 90), ((128, 26, 0), 205)]:
    chair(supper + V(pos), yaw)
for s, t in product(sides, repeat=2):
    p = supper + V((63 * s, 35 * t, 0))
    lathe(W, p, [(0, 4.5), (8, 5), (13, 3.5), (45, 4), (50, 6), (54, 4), (64, 5), (72, 5)], pine, 9)
    box(W, p, (11, 11, 3), pitch, 0.43)
for s in sides:
    box(W, supper + V((0, 35 * s, 63)), (127, 5, 13), Oak, 0.43)
    box(W, supper + V((63 * s, 0, 63)), (5, 68, 13), Oak, 0.43)
for y, w in boards(-45, 45, 18):
    box(W, supper + V((0, y, 72)), (150, w - 0.16, 6), aged(pine), 0.49)
# Glazed rims, one cup at each setting and a spoon beside each plate.
for x, y, yaw in ((-48, 13, -10), (48, 13, 182), (0, -25, 90)):
    p = supper + V((x, y, 75.15))
    orient = rot(yaw)
    lathe(porcelain, p, [(0, 8), (0.43, 9), (2.8, 13.4), (3.28, 13.4), (3.28, 11.8), (1, 8)], cream, 24)
    hoop(porcelain, p + Z * 3.32, 12.49, 0.26, indigo, Z, 24, 4)
    q = p + orient @ V((-7, -24, 0.07))
    lathe(porcelain, q, [(0, 4.25), (1, 4.8), (10.5, 5), (10.5, 4.32), (1.8, 4.18)], cream, 17)
    disc(coal, q + Z * 8.4, 4.26, 0.22, 0.57, 14)
    hoop(Fe, q + Z * 10.5, 4.79, 0.39, 0.74, Z, 17, 5)
    hoop(porcelain, q + orient @ Y * 5.45 + Z * 5, 3.19, 0.84, cream, orient @ X, 12, 5)
    q = p + orient @ V((0, 17, 1))
    rod(steel, q - orient @ X * 10, q + orient @ X * 5, 0.61, 0.92, 7)
    disc(steel, q + orient @ X * 6, 2.39, 0.66, 0.9, 9)
# Scalloped tea towel over a serving dish. The rim still catches the lamplight.
dish = supper + V((0, 13, 75.24))
lathe(porcelain, dish, [(0, 10), (2, 12), (7, 13), (8, 14), (9, 13)], indigo, 24)
for j in range(12):

    def cloth(v, k):
        a, b = v / 6 - 1, k / 6 - 1
        r = math.hypot(a, b)
        return dish + V(
            (
                a * (22 - 6 * abs(b) ** 3),
                b * 20,
                max(0.52, 15 - 7.3 * min(r, 1.27) ** 4 + 0.66 * sin(14 * a + 2 * b) + 0.63 * sin(14 * b)),
            )
        )

    for i in range(12):
        quad(
            C,
            [cloth(i, j), cloth(i + 1, j), cloth(i + 1, j + 1), cloth(i, j + 1)],
            wine if j in (1, 10) else cream,
            smooth=True,
        )
# A warmer pool on the table than on the bed or door.
rod(Fe, supper + Z * 231, supper + Z * 318, 1.1, 0.73, 7)
lathe(Bz, supper + Z * 221, [(0, 24), (2, 24), (9, 11), (12, 4)], brass, 22)
lathe(L, supper + Z * 200, [(0, 4), (3, 9), (15, 11), (21, 6)], (1, 0.713, 0.353), 18)
hoop(Bz, supper + Z * 221, 24, 1, brass, Z, 24, 5)


# China press at the back of the room, a cookstove and a low chest beneath the other sash.
hutch = Elevation((-118, -235, 0), Y)
for x in (-97, 97):
    hutch.plank(x, 12, 111, 7, 45, 222, Oak, W, 0.57)
hutch.plank(0, -7, 108, 196, 9, 215, canal, P)
for z in (9, 80, 123, 168, 211):
    hutch.plank(0, 15, z, 202, 49, 7, pine, W, 0.65)
for s in sides:
    hutch.plank(s * 48, 39, 44, 93, 5, 66, jade, P, 0.42)
    hutch.picture(s * 48, 43, 44, 86, 60, 4, 5, pine)
    disc(Bz, hutch(s * 11, 46, 58), 2.31, 6, 0.89, 9, Y)
for z, row in [(84, (-71, -51, -9, 9)), (127, (-77, -14, 32, 67)), (172, (-39, -19, 18, 41, 68))]:
    for j, x in enumerate(row):
        crock(hutch(x, u(5, 22), z), u(0.64, 1.17), aged(R.choice([cream, indigo, clay])))
for dx, z in [(-62, 172), (-56, 127), (12, 127)]:
    for j in range(R.randint(2, 7)):
        disc(porcelain, hutch(dx, 19, z + 1.36 * j), 9, 1.46, aged(cream), 14)
for j in range(12):
    hutch.plank(64, 18, 85 + j * 1.98, 42, 25, 1.96, aged(cream), porcelain, 0.64, rot(u(-7, 7)))
for s in sides:
    disc(Fe, (196, -169, 96 + 101 * (s + 1) / 2), 13, 110, 0.66, 11)
box(M, (196, -169, 51), (141, 93, 88), 0.45, 1.96)
box(Fe, (196, -169, 97), (155, 99, 9), 0.48, 1.45)
rod(Fe, (196, -169, 101), (196, -169, 320), 12.55, 0.46, 12)
for x in (163, 227):
    box(Fe, (x, -119, 55), (59, 8, 51), 0.48, 1.52)
    rod(Bz, (x - 20, -112, 74), (x + 20, -112, 74), 1.72, 0.9, 9)
lathe(Fe, (158, -154, 102), [(0, 13), (5, 15), (16, 15), (20, 10), (23, 5)], 0.82, 15)
hoop(Bz, (158, -154, 122), 16, 1.35, 0.84, Y, 18, 5)
box(P, (-285, 11, 26), (65, 117, 48), canal, 0.86)
box(W, (-284, 11, 53), (72, 121, 7), pine, 0.73)
for j in range(3):
    box(C, (-284, 14 + j * 2, 61 + j * 9), (45, 57, 9), aged([cream, indigo, wine][j]), 3.1, rot(u(-6, 6)))
finish()


def folded(mat, p, profile, color, rotator=I, waves=0, steps=24):
    # Horizontal sections of a garment or a turned profile. The per-ring
    # offset lets the casting lean and the folds deepen below the belt.
    vs = []
    fs = []
    colors = []
    for j, (z, rx, ry, dx, dy) in enumerate(profile):
        for i in range(steps):
            a = 2 * pi * i / steps
            grain = sin(7 * a + 0.04 * z) + 0.5 * sin(11 * a + 0.088 * z)
            r = 1 + grain * waves
            vs.append(V(p) + rotator @ V((dx + rx * cos(a) * r, dy + ry * sin(a) * r, z)))
            colors.append(mul(color, 1 + 0.085 * grain))
            if j:
                a0 = (j - 1) * steps + i
                a1 = (j - 1) * steps + (i + 1) % steps
                fs.append((a0, a1, a1 + steps, a0 + steps))
    fs.extend([tuple(range(steps - 1, -1, -1)), tuple(range(len(vs) - steps, len(vs)))])
    part.add(vs, fs, mat, colors, smooth=True)


# The householder is only ever seen against the lamp through the opening.
# Keep the profile anonymous and the table visible over the nearer shoulder.
start("StreetWatcher", house_at, parlor)
root = V((-151, 209, 1))
coat = (0.035, 0.051, 0.056)
hair = (0.044, 0.023, 0.014)
skin = (0.083, 0.044, 0.025)
spin = rot(-103)
folded(
    C,
    root,
    [
        (4, 30, 25, 0, -3),
        (33, 27, 21, 0, -2),
        (85, 19, 13, 0, 0),
        (101, 14, 10, 0, 1),
        (115, 16, 11, 0, 3),
        (128, 18, 13, 0, 4),
        (138, 19, 10, 0, 4),
        (143, 11, 8, 0, 4),
        (148, 7, 7, 0, 5),
    ],
    coat,
    spin,
    0.04,
)
folded(
    W, root, [(96, 15, 11, 0, 1), (101, 14.8, 10.9, 0, 1), (104, 14.9, 11, 0, 1)], (0.099, 0.041, 0.019), spin
)
folded(
    C,
    root,
    [(129, 20, 15, 0, 4), (135, 24, 14, 0, 4), (140, 21, 11, 0, 4), (145, 10, 8, 0, 5), (149, 9, 8, 0, 5)],
    (0.062, 0.039, 0.032),
    spin,
    0.04,
)
head = root + spin @ V((0, 5, 0))
turn = rot(-128)


def skull(x, y, z):
    return head + turn @ V((x, y, z))


folded(
    board,
    head,
    [
        (143, 5, 5, 0, 0),
        (150, 5, 5, 0, 0),
        (151, 4, 5, 0, 4.1),
        (153, 5.5, 7.6, 0, 2.5),
        (157, 7.3, 9.4, 0, 0.8),
        (160, 7.8, 9.5, 0, 0.6),
        (164, 7.8, 9.2, 0, 0.5),
        (166, 8, 10, 0, 0.3),
        (170, 8.1, 9.5, 0, 0),
        (174, 7.5, 8.2, 0, -0.6),
        (177, 5.7, 6, 0, -1),
        (178, 3.1, 3, 0, -1),
    ],
    skin,
    turn,
)
folded(board, head, [(158.5, 1.8, 1, 0, 9), (159.8, 1.6, 2.3, 0, 10.2), (164.9, 1, 1.1, 0, 9.3)], skin, turn)
folded(
    W,
    head,
    [
        (150, 5.5, 5.7, 0, -6),
        (157, 8, 8.6, 0, -4),
        (165, 8.8, 10, 0, -2.6),
        (170, 8.8, 10.9, 0, -0.55),
        (174, 8, 10, 0, -0.8),
        (177, 6.5, 7.6, 0, -1.3),
        (179, 3.1, 4, 0, -1),
    ],
    hair,
    turn,
    0.017,
)
folded(
    W,
    skull(0, -13, 0),
    [(147, 2, 4, 0, 0), (151, 6, 6, 0, 0), (156, 6.2, 6, 0, 0), (160, 4, 4, 0, 0), (161, 1, 2, 0, 0)],
    hair,
    turn,
    0.053,
)
for s in sides:
    tube(
        W,
        [skull(0, 9, 173), skull(s * 7, 5, 169), skull(s * 8, 2, 160), skull(5 * s, -10, 151)],
        1.58,
        hair,
        7,
    )
    # Loose pins, the low bun and a folded shawl are what identify the figure
    # against the window. No readable features on the far side of the head.
    for i in range(6):
        tube(
            C,
            [
                skull(s * (1.1 + i), 1 - i, 178 - i * 0.34),
                skull(s * (6.21 + i * 0.45), 1 - i, 173.1),
                skull(s * (8.86 - 0.1 * i), 2 - 1.92 * i, 164.5 - i * 0.24),
                skull(s * (8.3 - 0.58 * i), -2 - i * 1.8, 158 - i * 0.18),
                skull(s * 4.4, -12, 153.5 - i * 0.33),
            ],
            0.71,
            aged(hair),
            6,
        )
    tube(
        C,
        [
            skull(s * 7.4, 3, 167),
            skull(s * 9, 1, 161),
            skull(s * 8.3, 1.7, 157),
            skull(s * 8.8, 2.1, 154),
            skull(s * 9, 1, 151),
            skull(s * 6.5, 1, 148),
        ],
        0.49,
        hair,
        6,
    )
    shoulder = root + spin @ V((s * 18, 4, 135))
    elbow = root + spin @ V((s * 21, 5, 108))
    wrist = root + spin @ V((s * 17, 14, 85))
    tube(C, [shoulder + Z, shoulder - Z * 5, elbow, wrist], 6.27, coat, 10)
    disc(C, elbow, 6.51, 5, coat, 10)
    disc(W, wrist, 5.69, 7, hair, 10)
    rod(board, wrist, wrist - Z * 14, 3.52, skin, 8)
# A wool wrap falls unevenly down the back.
for j in range(5):
    vs = []
    cs = []
    faces = []
    for i in range(33):
        a = i * pi / 16
        h = j / 4
        back = max(0, -sin(a))
        fall = 6 + 13 * abs(cos(a)) + 35 * back**2
        ripple = 1.09 * sin(7 * a + 0.3 * j) + 0.41 * cos(13 * a)
        rx = 9 + 16 * sin(h * pi * 0.674) + ripple
        ry = 9 + 6.1 * sin(h * pi * 0.7) + ripple
        vs.append(root + spin @ V((cos(a) * rx, 4 + sin(a) * ry, 147 - fall * h + 1.83 * sin(4 * a))))
        if i:
            faces.append((i - 1, i, i + 33, i + 32))
    cs = [
        (0.071, 0.041, 0.027),
        (0.052, 0.033, 0.026),
        (0.055, 0.036, 0.029),
        (0.063, 0.041, 0.029),
        (0.11, 0.064, 0.038),
    ]
    if j:
        part.add(
            prev + vs, [(d, c, b, a) for a, b, c, d in faces], C, [cs[j - 1]] * 33 + [cs[j]] * 33, smooth=True
        )
    prev = vs
finish()
