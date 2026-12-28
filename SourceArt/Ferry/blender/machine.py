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


def tackle(x, y, z, stop):
    h = z - 30
    for t in [-1, 1]:
        box(M, (x + t * 6, y, h), (2, 16, 28), 0.66, 0.95)
        bolt((x + 7 * t, y, h), X, 3, 0.78)
    disc(Fe, (x, y, h), 10, 10, 0.85, 16, X, 1)
    hoop(J, (x, y, h + 1), 10, 1.8, 0.89, axis=X, n=16)
    tube(Fe, [(x + 6, y, h + 10), (x + 6, y, z), (x - 6, y, z), (x - 6, y, h + 10)], 2.25, 0.52)
    hoop(Fe, (x, y, h - 16), 5.1, 1.62, 0.81, axis=X, n=12)
    chain((x, y, h - 20), (x, y, stop), max(3, round((h - 20 - stop) / 9)), 6.2, Fe, 0.92, 10, 5)


# A single timber gantry carries both blocks. Feet outboard, braces above the shot lanes.
start("Davit", deck, "04   Rigging")
for s in [-1, 1]:
    x = 76
    y = 820 * s
    h = 568 if s < 0 else 484
    lathe(W, (x, y, -3), [(0, 17), (80, 16), (370, 14), (h - 8, 11), (h, 9)], mul(Oak, 1.32), 12)
    box(M, (x, y, 11), (57, 39, 27), 0.62, 2)
    for z in (30, 88, 310, 383, 435, h - 22):
        disc(M, (x, y, z), 17.8 if z < 300 else 15.6, 11, 0.68, 14, Z, 0.8)
        for dx in (-1, 1):
            bolt((x + dx * (18 if z < 300 else 15.5), y, z), X, 2.4)
    for k in range(6):
        hoop(J, (x, y, 105 + k * 3.8), 16.3, 2.1, 0.74, n=14, w=6)
    for dx in [-1, 1]:
        beam(W, (x + dx * 159, y, 0), (x, y, 287), 15, 15, Dark, 0.92, up=Y)
        box(M, (x + dx * 154, y, 8), (38, 29, 20), 0.52, 1.22)
        sag(J, (x + dx * 754, y, 6), (x, y, h - 20), 12, 1.98, 0.6, 18)
        sag(M, (x + dx * 1072, y - s * 1, 0), (x, y, h - 67), 19, 1.12, 0.79, 20)
    for a in [-1, 1]:
        beam(W, (x + a * 16, y, 257), (x + a * 16, y * 0.75, 397), 14, 15, Oak, 0.68)
        bolt((x + a * 23, y, 267), X, 3)
        bolt((x + a * 23, y * 0.761, 386), X, 3)
        box(W, (x + 16 * a, 0, 398), (15, 1700, 22), mul(Oak, 1.13), 1.15) if s == 1 else None
        for yy in [806, 732, 618, 361, 131]:
            bolt((x + 23 * a, s * yy, 398), X, 2.7, 0.73)
    sag(J, (x, y, h - 17), (x, 0, 411), 18, 1.95, 0.76)
    sag(Fe, (x + 10, y, h - 46), (x + 10, -y * 0.31, 409), 30, 0.91, 0.45, 22)
    if s == -1:
        # Outboard house pennant. Double hem, separate frayed swallowtails, wind runs astern.
        for k in range(4):
            hoop(J, (x, y, 542 + k * 3), 12.4, 1.6, 0.78, n=12)

        def flag(a, b):
            l = 171 - 47 * max(0, 1 - abs(2 * b - 1)) * a**3
            return V(
                (
                    x + sin(8 * a + b) * 15 * a,
                    y - 6 - l * a,
                    543 - 64 * b - 25 * a + 11 * a * sin(9 * a + 2 * b),
                )
            )

        # U runs from zero on the pole to three at the tail. Unreal uses it for the
        # free cloth's falloff, normalised to a material displacement of under 24 cm.
        seq = R.getstate()
        for j in range(48):
            for k in range(14):
                a = j / 48
                b = k / 14
                t = (j + 1) / 48
                v = (k + 1) / 14
                tint = Bone if k in [2, 3] else (0.84, 0.19, 0.091)
                if k in (0, 13) or j in (0, 47):
                    tint = mul(tint, 0.65)
                if j < 4:
                    tint = (0.395, 0.179, 0.105)
                quad(
                    "Pennant",
                    [flag(a, b), flag(t, b), flag(t, v), flag(a, v)],
                    tint,
                    uv=[(a * 3, b), (t * 3, b), (t * 3, v), (a * 3, v)],
                    smooth=True,
                )
        R.setstate(seq)
    # Tail of a hauling line hung off each belaying pin.
    for a in range(5):
        hoop(
            J,
            (x + 19 + u(-2, 2), y + u(-2, 2), 162 + a * 1.87),
            9.5 + u(-1, 1),
            1.48,
            0.81,
            axis=X,
            n=20,
            w=5,
            oval=3.42,
            roll=0.086 * a,
        )
    rod(Fe, (x, y, 200), (x + 29, y, 203), 2.8, 0.65)
for yy in (-820, -642, -335, -118, -40, 255, 552, 820):
    box(M, (76, yy, 399), (52, 10, 25), 0.61, 1.15)
    for side in (-1, 1):
        bolt((76 + side * 26, yy, 399), X, 2.35, 0.75)
# Transverse beams and pin blocks above the objects they suspend.
for x, y, stop in [(33.62, -39.76, 286), (119, -118, 282)]:
    box(W, (76, y, 386), (137, 17, 13), Oak, 0.74)
    box(M, (x, y, 383), (14, 20, 18), 0.68, 1.0)
    tackle(x, y, 383, stop)
    sag(J, (x, y, 358), (76, -817, 232), 74 if y == -118 else 35, 1.5, 0.59, 24)
sag(J, (76, -820, 450), (-1140, -820, 245), 40, 1.15, 0.69)
sag(J, (76, 820, 455), (-1140, 820, 245), 65, 1.2, 0.8)
# Mooring posts catch the stays at the stern. The small hooded lights face down.
for s in (-1, 1):
    y = 820 * s
    lathe(W, (-1140, y, -5), [(0, 17), (32, 16), (237, 11), (265, 10)], Oak, 10)
    beam(W, (-1290, y, 1), (-1140, y, 200), 12, 13, Dark, 1, up=Y)
    for z in [24, 87, 225, 250]:
        disc(M, (-1140, y, z), 13.8 if z > 145 else 17, 9, 0.71, 12)
    for j in range(3):
        hoop(J, (-1140, y, 236 + 3 * j), 12, 1.82, 0.9, n=12)
    sag(J, (-1140, y, 204), (-1268, y, 4), 5, 1.38, 0.61, 10)
    sag(Fe, (-1140, y, 242), (-1140, -y, 242), 28, 1.05, 0.66, 28) if s < 0 else None
    box(W, (-1140, y - 36 * s, 222), (13, 109, 11), Oak, 0.88)
    beam(W, (-1140, y, 170), (-1140, y - 58 * s, 221), 9, 9, Dark, 0.53, up=X)
    rod(M, (-1140, y - 72 * s, 222), (-1140, y - 72 * s, 200), 1.44, 0.76)
    lathe(M, (-1140, y - 72 * s, 189), [(0, 19), (4, 19), (12, 8), (15, 5)], 0.57, 16)
    lathe(L, (-1140, y - 72 * s, 174), [(0, 5), (4, 8), (15, 8)], (1, 0.52, 0.197), 12)
    disc(Fe, (-1140, y - 72 * s, 174), 9, 3, 0.55, 10)
    for k in range(3):
        hoop(J, (-1127, y, 130 + k * 2.33), 12, 1.4, 0.69, axis=X, n=16, w=5, oval=2.5)
finish()
# The bell has a spherical shoulder, a hollow mouth, a cast bead and a visibly separate tongue.
start("Bell", (4333.62, -39.76, 348), "03   Bank shots")
profile = [
    (-29, 34.8),
    (-28, 36),
    (-25.8, 36),
    (-24.5, 35.4),
    (-23.7, 34.9),
    (-22, 34.9),
    (-21.5, 34),
    (-19, 32.4),
    (-15, 31.4),
    (-9, 30.4),
    (0, 29.6),
    (6, 29.1),
    (12, 28.3),
    (16, 27.3),
    (19, 25.9),
    (22, 23.8),
    (24.5, 20.9),
    (26.6, 17),
    (28.2, 11),
    (28.5, 6.8),
    (22, 5.8),
    (21, 13),
    (18, 18),
    (15, 21),
    (10, 23),
    (0, 24.6),
    (-9, 25),
    (-16, 26.4),
    (-26, 29),
    (-29, 31.2),
]
lathe(Bz, O, profile, (0.92, 0.74, 0.55), 44, closed=True)
for z, r, w in [
    (-25, 35.47, 0.96),
    (-17, 31.77, 0.93),
    (-14.3, 31.35, 0.45),
    (8, 28.91, 0.81),
    (11, 28.62, 0.43),
    (17, 26.97, 0.64),
    (26.5, 17.36, 0.82),
]:
    hoop(Bz, (0, 0, z), r, w, (1, 0.96, 0.78), n=44)
# Recessed nameplate and cast lifting eye.
disc(Bz, (0, 0, 26), 10, 8, 0.76, 20, Z, 1)
hoop(Bz, (0, 0, 33), 6.7, 2.53, 0.79, axis=X, n=22)
disc(Fe, (0, 0, -4), 1.98, 47, 0.65, 12)
lathe(Fe, O, [(-40, 1.5), (-38, 4), (-34, 5.4), (-30, 5), (-26, 2.8)], 0.89, 14)
for i in range(8):
    theta = pi * i / 4
    axis = V((cos(theta), sin(theta), 0))
    disc(Bz, axis * 29.85 - Z * 5, 2.1, 1.03, (1, 0.94, 0.7), 10, axis)
# A short, limp pull, stopped well above head height.
tube(J, [(0, 0, -38), (1, 0, -43), (1, -1, -48), (-1, -1, -51), (-2, 1, -53)], 1.2, 0.76)
finish()
start("Lantern", (4419, -118, 338), "03   Bank shots")
# This part remains after impact. Vented cap, pressed rim, brass air tubes and wick reservoir.
lathe(
    Fe,
    O,
    [
        (15, 12),
        (17, 23),
        (19, 24),
        (20, 23.3),
        (20.9, 18),
        (24, 12),
        (25, 12),
        (26, 10.6),
        (30, 10.6),
        (31, 12),
        (32, 11.4),
        (34, 7),
        (34.5, 1),
    ],
    (0.62, 0.65, 0.67),
    32,
)
lathe(
    Fe,
    O,
    [(-29, 12), (-28, 15), (-26, 16), (-21, 16), (-19, 14), (-17.5, 13), (-16, 17.5), (-14, 17.5), (-13, 10)],
    0.81,
    28,
)
for z, r in [(17.5, 23.6), (-16, 17), (-27.3, 15)]:
    hoop(Bz, (0, 0, z), r, 0.77, 0.73, n=28)
for i in range(12):
    a = pi * i / 6
    box("Black", (10.56 * cos(a), 10.56 * sin(a), 28.3), (0.5, 2.7, 2.65), 0.43, 0.18, rot(i * 30))
for s in (-1, 1):
    tube(
        Fe,
        [
            (0, s * 12, -23),
            (0, s * 19, -18),
            (0, s * 23, -12),
            (0, s * 23, 12),
            (0, s * 17, 19),
            (0, s * 8, 24),
        ],
        2.12,
        0.74,
        10,
    )
    disc(Bz, (0, s * 23, 6), 2.7, 4, 0.97, 10)
    tube(Fe, [(0, s * 23, 7), (0, s * 25, 28), (0, s * 19, 37), (0, s * 9, 43), (0, 0, 44)], 0.9, 0.61, 7)
for j in range(6):
    a = (0.5 + j) * pi / 3
    tube(
        Fe,
        [(cos(a) * r, sin(a) * r, h) for h, r in [(-16, 15), (-8, 20), (1, 21.4), (10, 17.4), (18, 15)]],
        0.56,
        0.26,
        6,
    )
hoop(Fe, (0, 0, 1), 21.45, 0.57, 0.64, n=30)
finish()
start("ChimneyGlass", (4419, -118, 338), "06   Moving pieces")
lathe(
    F,
    O,
    [(-15, 10.8), (-13, 14), (-9, 17.6), (-5, 19.6), (-2, 20.35), (2, 20), (8, 17.6), (12, 15), (17, 13.5)],
    lambda p: mul((1, 0.485, 0.135), 0.18 + 0.82 * clamp(1 - abs(p.z + 3) / 17)),
    32,
)
finish()
start("Shard", (4419, -118, 338), "06   Moving pieces")
part.add(
    [V(a) for a in [(-0.6, 0, 0), (1.2, -2, 1), (-1, 3, 2), (0.2, -2, -4)]],
    [(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)],
    "Glass",
    (0.93, 0.83, 0.62),
)
finish()

# The keeper plate and chain bed present broad, readable returning faces. Cast-iron bevels
# stay within the original boxes, and the winding drum can move independently of the brake.
start("Windlass", (3042, -448, 165), "03   Bank shots")
box(Fe, (0, 0, -56), (60, 364, 17), 0.7, 2.0)
box(M, (-21, 0, -3), (14, 356, 108), 0.81, 2.0)
for z in [-39, 56]:
    box(G, (23.8, 0, z), (12, 363, 13), (0.71, 0.61, 0.48), 1.74)
    for i in range(-7, 8):
        bolt((29.9, i * 24, z), X, 1.6, 0.68, Bz)
# Solid reflecting knee plate under the drum with shallow oval ports.
box(Fe, (19, 0, -10), (13, 352, 49), (0.78, 0.69, 0.57), 2)
for i in range(-5, 6):
    if abs(i) == 3:
        continue
    hoop(G, (26, i * 30, -15), 6.6, 1.21, 0.68, axis=X, n=14, w=6, oval=0.79)
    disc(M, (26.0, i * 30, -15), 5.42, 1, 0.34, 12, X)
for y in [-172, -88, 88, 172]:
    box(G, (0, y, 0), (59, 11, 121), (0.51, 0.57, 0.63), 2.0)
    for s in [-1, 1]:
        beam(Fe, (s * 24, y, -45), (s * 6, y + 7, 34), 9, 11, 0.81, 1)
        for z in (-30, -6, 28, 52):
            bolt((29.5 * s, y, z), X, 2.7, 0.83, M)
    for k in [-1, 1]:
        disc(G, (-0.7, y + 6 * k, 27), 9, 5, 0.61, 16, Y, 0.93)
for s in [-1, 1]:
    # Two compact hand wheels with contrasting worn grips.
    y = s * 134
    hoop(G, (27.2, y, 6), 22.2, 2.87, (0.75, 0.79, 0.76), axis=X, n=28, w=8)
    for j in range(6):
        a = pi * j / 3
        rod(Fe, (27, y, 6), (27, y + cos(a) * 21.6, 6 + sin(a) * 21.6), 1.7, 0.87, 7)
    disc(Bz, (26, y, 6), 5.43, 8, 0.96, 12, X, 0.88)
    box(G, (4, s * 151, 58), (49, 53, 12), 0.55, 1.16)
    for d in [-1, 1]:
        bolt((17, y + d * 6, 64), Z, 3.1, 0.83)
    box(M, (0, 135 * s, -62), (56, 67, 6), 0.67, 0.73)
finish()
start("Drum", (3042, -448, 192), "06   Moving pieces")
disc(Fe, O, 12, 360, 0.61, 20, Y, 1)
for y in [0, 130, -130]:
    width = 144 if y == 0 else 55
    disc(G, (0, y, 0), 18, width, 0.86, 24, Y, 1.2)
    for j in range(3 if y != 0 else 2):
        by = y + (j - 1 if y else j * 2 - 1) * (width * 0.44)
        disc(Fe, (0, by, 0), 27.8, 5, 0.89, 28, Y, 1)
        if j == 1 and y != 0:
            for k in range(18):
                a = 2 * pi * k / 18
                box(Bz, (26.8 * cos(a), by, 26.8 * sin(a)), (4.9, 6, 5), 0.71, 0.5, rot(-k * 20, "Y"))
for j in range(22):
    hoop(G if j % 4 else Bz, (0, (j - 10.5) * 5.42, 0), 20.2, 2.73, (0.72, 0.72, 0.71), axis=Y, n=24, w=6)
finish()
start("ChainBed", (3020, 436.5, 165), "03   Bank shots")
# Dense courses of flattened, interlocked links over dark iron.
box(Fe, (-4.5, 0, 0), (3, 355, 79), 0.64, 1.0)
for top in [-1, 1]:
    box(G, (0, 0, top * 37.45), (11.4, 355, 5.1), 0.78, 0.75)
for j in range(4):
    z = (j - 1.5) * 17.5
    # Offset alternating links laterally rather than leaving bright gaps into the rail.
    for i in range(24):
        y = (i - 11.5) * 14.51
        t = 0.11 if (i + j) % 2 == 0 else -0.63
        v = Z * cos(t) + X * sin(t)
        tube(
            G if j % 2 else Fe,
            [V((1.1, y, z)) + Y * (10.41 * cos(a * pi / 6)) + v * (6.1 * sin(a * pi / 6)) for a in range(12)],
            2.09,
            1,
            6,
            True,
            Y.cross(v),
        )
for y in (-173, 0, 173):
    box(Fe, (2, y, 0), (8, 8, 80), 0.66, 1.0)
    for j in range(5):
        bolt((6, y, (j - 2) * 17), X, 1.72, 0.9, Bz)
finish()
start("PaidOut", (3042, -448, 100), "06   Moving pieces")
chain((11, -170, 4), (11, -398, 4), 16, 12, Fe, 0.81, 10, 5, Z)
chain((11, -398, 4), (11, -413, -97), 8, 12, Fe, 0.94, 10, 5, X)
for i, (a, b) in enumerate(
    [
        ((11, -413, -97), (65, -487, -96)),
        ((65, -487, -96), (141, -443, -97)),
        ((141, -443, -97), (77, -422, -96)),
    ]
):
    chain(a, b, 6 if i != 2 else 5, 12, Fe, 0.89, 10, 5, Z)
finish()
