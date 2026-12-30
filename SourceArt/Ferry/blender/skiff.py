"""The water once came right up to the window. A lapstrake boat left on the mud."""

skiff_at = V((-4240, -704, 0))
gauge_at = V((-4134, -391, 0))


def stranded(origin):
    R.seed(519)
    hull = rot(74) @ rot(-10, "X")
    mid = skiff_at - origin

    def p(x, y, z):
        return mid + hull @ V((x, y, z))

    def sheer(t):
        return (1 - t**2) * (0.987 - 0.084 * t) + 0.49 * ((1 - t) / 2) ** 4

    def plank(t, v, s, extra=0):
        radius = (75 * math.sin(v * 1.32) + 3) * sheer(t) + extra
        return p(t * (195 + 15 * v), s * radius, 4 + 56 * v**1.74 + (16 + 5 * t + 7 * v) * t * t)

    stations = [i / 9 for i in range(-9, 10)]
    for s in sides:
        for j in range(7):
            lo = j / 7
            hi = (j + 1) / 7
            tint = [pitch, Dark, indigo, indigo, canal, cream, indigo][j]
            # Outer lap and inner lining have different finishes. Extend each lip
            # slightly beyond the board below so that the strakes cast shadows.
            vs = []
            fs = []
            coords = []
            for i, t in enumerate(stations):
                vs.extend(
                    [
                        plank(t, lo, s, 2.4) - Z * 0.82,
                        plank(t, hi, s, 0.9),
                        plank(t, hi, s, -1.32),
                        plank(t, lo, s, -0.23),
                    ]
                )
                if i:
                    for a in range(4):
                        k = 4 * (i - 1) + a
                        l = 4 * (i - 1) + (a + 1) % 4
                        fs.append((k, l, l + 4, k + 4) if s > 0 else (k, k + 4, l + 4, l))
                        coords.append(a)
            for face, mat, c in [(0, P, aged(tint)), (2, W, aged(pine)), (-1, W, aged(Oak))]:
                faces = [q for n, q in zip(coords, fs) if (n == face or (face == -1 and n % 2))]
                used = sorted(set(v for q in faces for v in q))
                indices = {v: i for i, v in enumerate(used)}
                part.add([vs[v] for v in used], [tuple(indices[v] for v in q) for q in faces], mat, c)
        # Rubbing strake, cap rail, rivets and internal ribs.
        for i, t in enumerate(stations[1:], 1):
            prev = stations[i - 1]
            for v, r, c, w, h in [(1, 0, Oak, 8, 5), (0.79, 2.3, Dark, 4, 3.1)]:
                beam(W, plank(prev, v, s, r), plank(t, v, s, r), w, h, aged(c), 0.0, hull @ Z)
            if i % 2 == 1:
                for j in range(1, 6):
                    beam(W, plank(t, j / 6, s, -2.6), plank(t, (j + 1) / 6, s, -2.6), 4.3, 4.8, aged(Oak))
                for j in (0.59, 0.73, 0.93):
                    bolt(plank(t, j, s, 2.12), hull @ (Y * s), 0.92, 0.83, Bz)
        for x in (-35, 77):
            at = plank(x / 210, 1, s)
            rod(Fe, at - Z * 3, at + Z * 8, 1.38, 0.71, 7)
            hoop(Fe, at + Z * 11, 4.56, 0.93, 0.71, hull @ X, 12, 5)
    # The keel, stem, transom and two thwarts.
    for i, t in enumerate(stations[1:], 1):
        beam(W, plank(t, 0, 1, -3), plank(stations[i - 1], 0, 1, -3), 11, 16, Dark, 0, hull @ Z)
    beam(W, p(194, 0, 22), p(214, 0, 96), 11, 9, aged(Oak), 0.63, hull @ Y)
    for i in range(6):
        a, b = i / 6, (i + 1) / 6
        box(
            W,
            p(-(195 + 15 * b), 0, 4 + 56 * (a**1.74 + b**1.74) / 2 + 11 + 7 * b),
            (6.4, 7 + 73 * math.sin(b * 1.32), 5 + 56 * (b**1.74 - a**1.74)),
            aged(pine),
            0.68,
            hull,
        )
    for x in (-115, -12, 109):
        width = 2 * sheer(x / 210) * 69
        for i in [-7.6, 7.6]:
            box(W, p(x + i, 0, 42 + 19 * (x / 210) ** 2), (15, width, 4.2), aged(pine), 0.54, hull)
        for s in sides:
            bolt(p(x, s * (width / 2 - 5), 44.1 + 19 * (x / 210) ** 2), hull @ Z, 1.18)
    # The oar rests across the seats, with a leather sleeve and painted tip.
    blade = hull @ rot(-9) @ rot(1, "Y")

    def oar(x):
        return p(-6, 12, 56) + blade @ X * x

    rod(W, oar(-56), oar(152), 2.64, aged(Cedar), 9)
    for start, stop, m, c, r in [
        (131, 151, W, Dark, 3.4),
        (26, 55, C, pitch, 3.36),
        (24, 26, Bz, brass, 3.46),
        (55, 57, Bz, brass, 3.46),
    ]:
        rod(m, oar(start), oar(stop), r, c, 9)
    for x, l, w, c in [(-99, 98, 15, pine), (-150.5, 5, 15, wine), (-159, 12, 15, cream)]:
        box(W, oar(x), (l, w, 3.71), c, 0.82, blade)
    # A gauge still fixed above the old high-water mark.
    g = gauge_at - origin
    post = g + Z * 154
    rod(W, g - Z * 4, post, 14.6, aged(Oak), 11)
    for z, h in [(20, 9), (101, 5), (142, 13)]:
        disc(M, g + Z * z, 15.33, h, 0.76, 11)
    scale = Elevation(g - 14.7 * X, -X)
    scale.plank(0, 1, 82, 14, 3.1, 137, cream, P, 0.47)
    for i in range(27):
        w = 12 if i % 6 == 0 else 7 if i % 3 == 0 else 4
        scale.plank(-6 + w / 2, 2.88, 17 + 5 * i, w, 1, 1.42, wine if i % 6 == 0 else pitch, W)
    for i in range(1, 5):
        scale.word(str(i), 2.45, 2.89, 10 + 30 * i, 4.9, 7, pitch, ink)
    for i in range(3):
        hoop(J, g + Z * (76 + 4 * i), 16.83, 1.93, 0.86, Z, 18, 5)
    tube(J, [g + X * 13 + Z * 80, g + Y * 16 + Z * 89, g - X * 17 + Z * 79, g - Y * 15 + Z * 74], 2, 0.77, 6)
    ring = p(212, 0, 75)
    hoop(Fe, ring, 5, 1.12, 0.61, hull @ Y, 12, 5)
    sag(J, ring + Y * 3, g - Y * 15 + Z * 76, 39, 1.86, 0.73, 15, 6)
    coil(g - X * 22 - Y * 36 + Z * 1.64, 8, 4, c=0.77, width=1.74)
    for i in range(36):
        at = p(u(-184, 213), R.choice(sides) * u(45, 125), 0)
        r = u(2.9, 16.44)
        lathe(
            stone, V((at.x, at.y, 0)), [(-6, r), (1, r), (u(3, 8), r * 0.35)], aged((0.68, 0.473, 0.263)), 6
        )
