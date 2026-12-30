"""Three open shops, each built to the existing footprint and usable from both cameras."""

row = "04   The trades"
wright = V((-2050, -725, 0))
feed = V((800, 725, 0))
goods = V((1275, -750, 0))
ochre = (0.744, 0.444, 0.163)
tar = (0.121, 0.156, 0.184)


def shop_shell(at, w, d, wall, trim, window, normal, caption, style):
    f = Elevation(normal * d / 2, normal)
    outer = Elevation(X * w / 2, X)
    floorboards(w, d, 320)
    f.wall(w, 320, wall, [(0, 140, 0, 230), (window, 120, 95, 205)], trim, upright=style == 1)
    for axis in (-X, X):
        Elevation(axis * w / 2, axis).wall(d, 320, wall, trim=trim, upright=style == 2)
    Elevation(-normal * d / 2, -normal).wall(w, 320, wall, trim=trim)
    f.surround(0, 140, 0, 230, trim)
    f.surround(window, 120, 95, 205, trim)
    f.plank(0, -9, 2, 140, 36, 3, Oak, W, 0.46)
    # The top sash and a door swung back on the inside do not narrow either entrance.
    f.plank(window, -12, 181, 120, 6, 5, trim, W, 0.43)
    for x in (-30, 0, 30):
        f.plank(window + x, -12, 193, 4, 7, 24, trim)
    f.plank(-166 if window > 0 else 166, -29, 113, 134, 7, 225, Dark, W, 0.57)
    for z in (61, 167):
        f.picture(-166 if window > 0 else 166, -33, z, 121, 94, 6, 7, Oak)
    for s in sides:
        f.plank(s * (w / 2 - 42), 5.8, 147, 14, 11, 294, trim, W, 0.44)
        f.plank(s * (w / 2 - 42), 9, 38, 22, 13, 76, Dark, W, 0.49)
        f.plank(s * (w / 2 - 42), 9, 252, 22, 15, 47, Dark, W, 0.51)
    if style == 0:
        roof(w, d, 320, 98, Dark, (0.47, 0.363, 0.297))
        # A long ghost sign on the wall that catches the sunset.
        ad = Elevation(-X * w / 2, -X)
        ad.word("WHEELS", 0, 2.9, 200, 340, 59, (0.875, 0.578, 0.321))
        ad.word("REPAIRED", 0, 2.9, 133, 230, 32, cream)
        for z in (86, 261):
            ad.plank(0, 3, z, 402, 2, 5, pitch)
        for x in (-178, 178):
            ad.plank(x, 2, 106, 27, 2, 5, cream, ink)
        f.plank(0, 12, 350, 465, 17, 72, tar, W, 0.58)
        f.picture(0, 21, 350, 460, 71, 4, 5, cream)
        f.word(caption, 0, 23.65, 350, 417, 35, cream)
        for s in sides:
            f.plank(s * 207, 9, 313, 24, 12, 146, Dark, W, 0.68)
    else:
        # The cornice steps up on the provisioner, above the flat parapet on the feed house.
        box(W, (0, 0, 325), (w + 36, d + 33, 14), Dark, 0.73)
        for s in sides:
            box(M, (s * (w / 2 + 8), 0, 334), (19, d + 43, 9), 0.57, 0.41)
        crown = 411 if style == 2 else 378
        f.plank(0, 2, 344, w + 34, 18, 98, aged(wall), W, 0.55)
        f.plank(0, 11, 347, w + 24, 8, 74, tar if style == 1 else wine)
        f.picture(0, 16, 347, w + 18, 77, 5, 5, cream)
        f.word(caption, 0, 19.83, 347, w - 129, 42)
        if style == 2:
            for i in range(3):
                f.plank(0, 4, 389 + 10 * i, 472 - 84 * i, 24, 11, trim, W, 0.44)
            f.plank(0, 4, 423, 331, 31, 9, Dark, W, 0.71)
            f.plank(0, 19, 379, 151, 11, 10, cream)
        for z in (294, 307, 388, 397):
            f.plank(0, 10, z, w + 58, 34, 10, Dark if z in [294, 388] else trim, W, 0.54)
        for s in sides:
            for i in range(3):
                f.plank(s * (w / 2 - 19), 10 + i * 2, 372 + i * 13, 35 + 8 * i, 28, 12, aged(trim), W, 0.66)
        # Seen coming back down from the ferry.
        outer.word(
            "FEED" if style == 1 else "DRY GOODS",
            0,
            2.9,
            193,
            337 if style == 1 else 416,
            64,
            (0.39, 0.147, 0.057) if style == 1 else (0.91, 0.662, 0.318),
        )
        outer.word("GRAIN  &  SEED" if style == 1 else "CLOTH   &   NOTIONS", 0, 2.95, 122, 298, 23, cream)
        for z in (86, 248):
            outer.plank(0, 2.9, z, 439, 1.8, 4.8, Dark)
        for x in (-161, -54, 53, 160):
            beam(W, f(x, -15, 373), f(x, -134, 332), 9, 8, pitch, 0.35)
        # Short stove chimney and a rain cap, silhouetted leaving the ferry.
        disc(M, (151, 0, 376), 13, 98, 0.74, 10)
        lathe(Fe, (151, 0, 426), [(0, 18), (4, 22), (14, 4)], iron, 10)
    deckwalk(f, -w / 2, w / 2, 124, -8)
    for x in (39 - w / 2, w / 2 - 39):
        f.plank(x, 106, 125, 15, 16, 250, Oak, W, 0.54)
        f.plank(x, 106, 23, 18, 19, 45, 0.61, Fe, 0.47)
        for s in sides:
            if abs(x + 66 * s) < w / 2:
                beam(W, f(x, 106, 191), f(x + 66 * s, 106, 243), 7, 8, trim, 0.44)
        beam(W, f(x, 106, 192), f(x, 20, 262), 9, 9, Oak, 0.52)
        for z in (34, 153, 231):
            bolt(f(x, 116, z), normal, 1.2)
    f.plank(0, 108, 242, w + 20, 15, 14, pitch, W, 0.6)
    # Shallow shade over the entry. A striped canvas one, a slatted one and a zinc lean-to.
    for j, (x, step) in enumerate(boards(-w / 2 - 12, w / 2 + 12, 26)):
        if style == 2:
            c = cream if j % 3 else wine

            def shade(a, b):
                return f(
                    x + a * step, 7 + 132 * b, 284 - 42 * b - 26 * sin(b * pi) * 0.38 + 1.4 * cos(a * 2 * pi)
                )

            for i in range(6):
                quad(
                    C,
                    [
                        shade(-0.5, i / 6),
                        shade(0.5, i / 6),
                        shade(0.5, (i + 1) / 6),
                        shade(-0.5, (i + 1) / 6),
                    ],
                    c,
                )
            f.plank(x, 139, 235, step - 0.19, 1.3, 11, c, C)
            for i in range(6):
                a = i / 6 - 0.5
                b = i / 6 + 0.5 / 3 - 0.5
                quad(
                    C,
                    [
                        f(x + a * step, 139, 231),
                        f(x + b * step, 139, 231),
                        f(x + b * step, 139, 229 - 6 * cos(b * pi)),
                        f(x + a * step, 139, 229 - 6 * cos(a * pi)),
                    ],
                    c,
                )
        else:
            f.plank(x, 63, 267, step - (4 if style == 0 else 0.21), 146, 6, aged(Oak), W, 0.46, rot(-14, "X"))
            if style == 1:
                f.plank(x, 63, 271, step - 0.1, 146, 2.71, aged(iron), M, 0.2, rot(-14, "X"))
    oil_lamp(f(95 if window < 0 else -95, 56, 222), 0.69)
    rod(Fe, f(95 if window < 0 else -95, 56, 238), f(95 if window < 0 else -95, 56, 271), 0.86, 0.79, 6)
    # The projecting boards can be read along the street in either direction.
    x = -(w / 2 - 42) if window > 0 else w / 2 - 42
    f.plank(x, 104, 303, 9, 225, 10, Oak, W, 0.47)
    # Brace anchors to the corner upright, including on the lower gable.
    f.plank(x, 8, 316, 12, 18, 87, Dark, W, 0.49)
    f.plank(x, 18, 339, 9, 3, 21, iron, Fe, 0.32)
    beam(Fe, f(x, 18, 344), f(x, 202, 307), 5, 4, iron, 0.3)
    for t in (-26, 26):
        rod(Bz, f(x, 171 + t, 301), f(x, 171 + t, 275 if style else 268), 1.12, 0.75, 6)
    if style:
        f.plank(x, 171, 256, 8, 89, 45, wall, P, 0.5)
        for s in sides:
            placard = Elevation(f(x, 171, 256), X * s)
            placard.picture(0, 4.4, 0, 89, 45, 1.8, 2.71, cream)
            placard.word("FEED" if style == 1 else "CLOTH", 0, 5.71, 0, 68, 15, cream)
    return f


def wheel(center, r, axis, spokes=12):
    axis = V(axis).normalized()
    dx, dy, _ = basis(axis)
    p = V(center)
    lathe(W, p, [(-3.5, r - 6.1), (-3.5, r - 1), (3.5, r - 1), (3.5, r - 6.1)], aged(pine), 32, axis, True)
    lathe(Fe, p, [(-3.8, r - 1.7), (-3.8, r), (3.8, r), (3.8, r - 1.7)], 0.51, 32, axis, True)
    for i in range(spokes):
        a = i * 2 * pi / spokes
        vec = cos(a) * dx + sin(a) * dy
        rod(W, p + vec * 5, p + vec * (r - 5), 1.84, aged(pine), 6)
    disc(W, p, 7.1, 22, Oak, 12, axis, 0.94)
    disc(Fe, p, 5, 24, 0.61, 11, axis)
    for s in sides:
        hoop(Fe, p + axis * s * 8, 6.9, 1.19, 0.75, axis, 14, 4)


def bench(p, width, depth, h):
    p = V(p)
    for s, t in product(sides, repeat=2):
        box(W, p + V((s * (width / 2 - 8), t * (depth / 2 - 7), h / 2)), (8, 8, h), aged(Oak), 0.41)
    for z in [h, 23]:
        for y, step in boards(-depth / 2, depth / 2, 21):
            box(W, p + V((0, y, z - 3)), (width, step - 0.14, 6), aged(pine), 0.42)


def rack(back, width):
    for z in (12, 56, 100, 144, 188, 232):
        back.plank(0, 19, z, width, 45, 5, aged(pine), W, 0.41)
    for x, step in boards(-width / 2, width / 2, 82):
        back.plank(x - step / 2, 15, 119, 5, 46, 233, Oak, W, 0.36)
    back.plank(width / 2, 15, 119, 5, 46, 233, Oak, W, 0.36)


R.seed(513)
start("StreetWright", wright, row)
face = shop_shell(wright, 600, 550, (0.553, 0.234, 0.117), pine, -180, Y, "WHEELWRIGHT", 0)
wheel(face(258, 171, 250), 34, X, 9)
wheel(face(165, 36, 59), 58, (0.05, 1, -0.27))
wheel(face(207, 58, 45), 44, (0.19, 1, -0.14))
# The bench, a wheel on the trestle and iron tyres hung against the gable end.
bench((0, -195, 0), 413, 78, 87)
wheel((-113, -193, 100), 52, Z)
for i in range(8):
    box(W, (81, -185, 90 + i * 4), (122, 9, 3.82), aged(pine), 0.52, rot(u(-7, 7)))
for i in range(6):
    p = V((-216 + 86 * i, -238, 184 - u(0, 43)))
    disc(Fe, p + Z * 41, 3, 35, 0.61, 7, Y)
    hoop(Fe, p, 39, 2.2, 0.58, Y, 27, 5)
for i in range(4):
    wheel((234, 136 - i * 83, 62), 57, (1, 0, 0.26))
for i in range(10):
    base = V((-215 + u(-25, 16), 22 + i * 16, 2))
    beam(W, base, base + V((-37, 3, u(171, 265))), 11, 8, aged(pine), 0.26)
for j in range(3):
    wheel((-268, 131 * j - 148, 163), 52, X, 10)
# A clamp, mallet, spoke blanks and shavings. The straight path through
# each shop stays clear even with a shoulder camera.
box(Fe, (27, -160, 85), (19, 32, 9), 0.68, 0.5)
for y in [-153, -140]:
    box(M, (27, y, 94), (19, 4, 12), 0.66, 0.5)
rod(Fe, (27, -173, 83), (27, -124, 83), 2.24, 0.55, 9)
rod(Fe, (22, -124, 72), (32, -124, 94), 0.84, 0.81, 7)
rod(W, (-43, -159, 89), (-12, -202, 91), 2.01, pine, 8)
disc(W, (-12, -202, 94), 6.7, 23, Oak, 9, V((0.8, 0.59, 0)), 0.88)
for i in range(43):
    p = V((u(-182, 122), u(-192, -116), 0.91))
    box(W, p, (u(2, 13), u(0.57, 1.92), 0.55), aged(Cedar), 0, rot(u(1, 179)))
finish()


def sack(at, angle, base):
    ori = rot(angle)
    folded(
        C,
        at,
        [
            (0, 17, 14, 0, 0),
            (5, 22, 17, 0, 0),
            (18, 24, 18, 0, 1),
            (38, 23, 19, 1, 0),
            (49, 20, 15, 3, 1),
            (56, 16, 11, 3, 1),
            (62, 6, 6, 4, 0),
            (66, 6, 6, 4, 0),
            (69, 11, 9, 6, 0),
        ],
        base,
        ori,
        0.049,
        14,
    )
    disc(J, V(at) + ori @ X * 4 + Z * 63, 7.2, 4.8, 0.67, 10)
    p = V(at) + ori @ Y * 19.1 + Z * 28
    rod(J, p - ori @ X * 20, p + ori @ X * 20, 0.62, 0.51, 6)
    for s in sides:
        rod(J, p + ori @ X * 20 * s, p + ori @ X * s * 24 - ori @ Y * 19, 0.61, 0.63, 6)


def flour(at, angle, size):
    folded(
        C,
        at,
        [
            (h * size, w * size, g * size, 0, 0)
            for h, w, g in [(0, 27, 21), (4, 36, 25), (16, 38, 26), (25, 31, 23), (28, 22, 14)]
        ],
        aged(cream),
        rot(angle),
        0.034,
        12,
    )
    for s in sides:
        disc(J, V(at) + Z * 13 + rot(angle) @ X * s * 36, 2, 13, 0.77, 7)


R.seed(514)
start("StreetFeed", feed, row)
face = shop_shell(feed, 700, 550, ochre, Dark, 200, -Y, "FEED  &  GRAIN", 1)
back = Elevation((0, 244, 0), -Y)
rack(back, 433)
for z in (15, 59, 103, 147, 191):
    for i in range(5):
        if R.random() < 0.23:
            continue
        flour(back(-174 + i * 86, 24, z), u(-6, 6), u(0.79, 1.02))
for i in range(8):
    sack((-279 + u(-9, 7), -156 + 49 * i, 1), u(-128, -62), aged(cream))
for i in range(6):
    sack((275 + u(-7, 6), -178 + 42 * i, 1), u(52, 112), aged((0.74, 0.586, 0.297)))
# Counter kept on the old collision, with a balance, scoop, paper and price cards.
bench((200, 95, 0), 200, 60, 100)
for x, w in boards(100, 300, 14):
    box(W, (x, 66, 52), (w - 0.19, 4, 87), aged(canal), 0.22)
for h in (12, 91):
    box(W, (200, 64, h), (200, 6, 9), pine, 0.39)
disc(Fe, (175, 93, 103), 19, 5, 0.61, 14)
lathe(Bz, (175, 93, 105), [(0, 15), (5, 10), (16, 5), (20, 12)], brass, 14)
disc(Fe, (175, 91, 120), 12, 17, 0.7, 16, Y)
disc(board, (175, 81, 120), 10, 4, cream, 15, Y)
rod(Fe, (175, 78, 120), (180, 78, 125), 0.91, 0.61, 6)
lathe(steel, (175, 93, 124), [(0, 9), (8, 19), (9, 19), (2, 9)], 0.79, 16)
for j in range(4):
    box(board, (243, 93, 101 + j * 1.64), (27, 19, 1.57), aged(cream), 0.39, rot(u(-11, 8)))
for j in range(2):
    sack(face(-170 + j * 54, 47, 1), u(152, 209), aged(cream))
flour(face(-161, 90, 1), -6, 1)
for z in (31, 61):
    flour(face(-164, 90, z), u(-9, 3), 1)
face.plank(-164, 120, 51, 52, 4, 25, canal, W, 0.46)
face.word("OATS", -164, 122.75, 51, 42, 12)
# Price boards live with the goods. They make no reference to the cast.
price = Elevation((0, 0, 0), -Y)
for x, caption in [(-174, "OATS"), (0, "FEED"), (173, "CORN")]:
    price.plank(x, -200, 183, 46, 2, 14, cream, W, 0.25)
    price.word(caption, x, -198.85, 183, 37, 8, indigo, ink, kalam)
for j in range(12):
    a = j * pi / 6
    d = X * cos(a) + Z * sin(a)
    rod(Fe, V((175, 78.91, 120)) + d * 7.4, V((175, 78.91, 120)) + d * 9.2, 0.24, 0.79, 5)
finish()

R.seed(515)
start("StreetGoods", goods, row)
face = shop_shell(goods, 650, 600, (0.163, 0.328, 0.357), pine, -185, Y, "DRY GOODS", 2)
back = Elevation((0, -266, 0), Y)
rack(back, 490)
dyed = [wine, cream, jade, indigo, ochre, clay, canal, (0.445, 0.328, 0.286)]
for j in range(6):
    x = (j - 2.5) * 490 / 6
    for z in (15, 59, 103, 147, 191):
        if z <= 59:
            back.plank(x, 26, z + 19, 74, 37, 37, aged(Oak), W, 0.49)
            back.picture(x, 46, z + 19, 69, 34, 2, 3, Dark)
            back.plank(x, 48, z + 22, 22, 1, 9, cream, board)
            disc(Bz, back(x, 50, z + 13), 2.19, 6, brass, 9, Y)
        elif (j + z) % 3:
            for i in range(R.randrange(2, 5)):
                back.plank(
                    x + u(-6, 6),
                    25,
                    z + 4.6 + 9.32 * i,
                    50,
                    34,
                    9.24,
                    aged(R.choice(dyed)),
                    C,
                    3.1,
                    rot(u(-7, 7)),
                )
        else:
            for g in range(4):
                crock(back(x - 26 + 17 * g, 22, z), u(0.77, 1.3), aged(R.choice(dyed)))
bench((-244, 4, 0), 65, 272, 80)
for i in range(7):
    p = V((-246, -105 + i * 34, 80))
    disc(C, p + Z * 13, 13, 55, aged(dyed[i]), 11, X, 2.4)
    disc(W, p + Z * 13, 4.1, 60, 0.64, 8, X)
for i in range(8):
    at = V((264, u(-129, 106), 1))
    rod(C, at, at + V((16, 0, u(102, 165))), 12, aged(dyed[i]), 12, 1.3)
# Bolts of cloth over the window rail and a few festooned swatches inside.
for i, c in enumerate([wine, ochre, cream]):
    x = -219 + i * 34
    for k in range(6):
        face.plank(x, 16.84, 83 - k * 8, 31, 1.4, 8.1, c if k != 4 else indigo, C, 0.34)
    face.plank(x, -9, 96, 31, 54, 2, c, C, 0.5)
for x in (-288, 288):
    rod(Fe, (x, 104, 217), (x, -156, 217), 1.7, 0.77, 8)
    for j, c in enumerate(dyed[:4]):
        p = V((x, 76 - j * 55, 217))
        hoop(Bz, p, 5, 0.81, brass, Y, 12, 4)
        for i in range(6):
            box(C, p + Y * (i * 7 - 22) - Z * 69 + X * (2.1 * cos(i * 3)), (3.95, 7.2, 129), aged(c), 1.51)
finish()

# Boardwalk ends, worn stepping stones and scatter at the perimeter.
# The crossing between the houses and all of the playable lane remain level.
R.seed(516)
for key, origin, groups in [
    (
        "South",
        V((-3700, 0, 0)),
        [
            (-4700, 520, 150),
            (-4200, 636, 160),
            (-3948, -381, 137),
            (-3200, -643, 180),
            (-3550, 615, 180),
            (-2980, 451, 216),
        ],
    ),
    (
        "North",
        V((140, 0, 0)),
        [
            (-2220, -384, 129),
            (-1620, -518, 173),
            (-1186, 435, 136),
            (-233, -567, 140),
            (362, 555, 155),
            (869, -563, 186),
            (1290, 516, 147),
            (1655, -487, 154),
            (1917, -442, 122),
            (2164, 591, 180),
        ],
    ),
]:
    start("Street" + key, origin, "05   Roadside")
    for x, y, radius in groups:
        for i in range(19):
            p = V((x + u(-radius, radius), y + u(-97, 114), 0)) - origin
            if abs(p.y) < 307:
                continue
            radius_cm = u(2.6, 14.3)
            if i % 3:
                lathe(
                    stone,
                    p,
                    [(-4, radius_cm), (2, 0.86 * radius_cm), (radius_cm * 0.53, 0.39 * radius_cm)],
                    aged((0.59, 0.444, 0.316)),
                    6,
                    V((u(-0.35, 0.35), u(-0.31, 0.31), 1)),
                )
                continue
            for j in range(11):
                theta = u(0, pi * 2)
                v = cos(theta) * X + sin(theta) * Y
                root = p + v * u(0, 7) - Z * 1.22
                base = Z.cross(v) * u(0.22, 1.21)
                tip = root + v * u(5, 18) + Z * u(8, 27)
                part.add(
                    [root + base, root - base, tip],
                    [(0, 1, 2)],
                    Mt,
                    [(0.22, 0.15, 0.06), (0.29, 0.203, 0.097), (0.79, 0.65, 0.337)],
                )
    if key == "South":
        before_boat = R.getstate()
        stranded(origin)
        R.setstate(before_boat)
    else:
        # A dry trough under the feed store advertisement. The rings are
        # burnished where a halter has run through them.
        p = V((1360, 523, 0)) - origin
        for s in sides:
            foot = p + X * s * 137
            box(W, foot + Z * 56, (14, 14, 119), aged(Oak), 0.85)
            box(M, foot + Z * 108, (16, 16, 9), 0.65, 0.48)
            box(W, p + X * s * 81 + V((0, -35, 12)), (13, 82, 24), Dark, 0.55)
            box(W, p + X * s * 110 + V((0, -35, 39)), (8, 57, 43), aged(pine), 0.62)
            for j in range(3):
                box(W, p + V((0, -35 + s * (23 + j * 2), 25 + 14 * j)), (224, 6, 14), aged(pine), 0.43)
        box(W, p + V((0, -35, 17)), (217, 49, 6), Dark, 0.84)
        for x in [-79, 0, 79]:
            for s in sides:
                beam(M, p + V((x, -35 + s * 24, 16)), p + V((x, -35 + s * 31, 60)), 2, 7, 0.74, 0.32)
                bolt(p + V((x, -35 + s * 32, 53)), Y * s, 1.54)
        box(W, p + Z * 91, (314, 12, 17), Oak, 0.96)
        for x in [-120, 0, 120]:
            rod(Fe, p + X * x + Z * 93, p + X * x - Y * 13 + Z * 93, 1.89, 0.71, 8)
            hoop(Fe, p + X * x - Y * 11 + Z * 86, 7.88, 0.99, 0.88, Y, 16, 5)
        for j in range(5):
            at = p + X * (76 - 3 * j)
            hoop(J, at + Z * 92, 12, 1.51, 0.61, X, 15, 5)
        sag(J, p + V((68, -9, 84)), p + V((121, -11, 84)), 33, 1.37, 0.66)
        for i in range(14):
            at = p + V((u(-101, 101), u(-54, -18), 24))
            box(W, at, (u(4, 14), u(1, 4), 1.82), aged(pine), 0, rot(u(-50, 70)))
    finish()
