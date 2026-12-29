# Tied cargo. The shipping skids are as wide as the original collision envelopes.
# Keep lids clear for Haldane's hand. No invisible extension into a playable lane.
R.seed(50992)


def skid(x, y, z=-65):
    for side in (-1, 1):
        box(W, (0, side * (y - 8), z + 3.6), (2 * x - 1, 10, 7.2), Dark, 0.65)
        box(W, (0, side * (y - 8), z + 5.9), (2 * x, 12, 1.91), Oak, 0.45)
    for k in range(5):
        box(
            W,
            (0, (k - 2) * 0.4 * y, z + 9.2),
            (2 * x - 0.19, 0.4 * y - 0.27, 4),
            mul(Cedar, u(0.7, 1.1)),
            0.54,
        )


def sack(at, dims, angle, tone, stripe):
    # Flattened grain bags. They have pressed seams, full middles and gathered ears.
    half = V(dims) / 2
    spin = rot(angle)
    base = V(at)
    cols, rows = 28, 8
    phase = u(0, 5)

    def sig(t, p):
        return math.copysign(abs(t) ** p, t) if abs(t) > 1.0e-6 else 0.0

    def point(j, i):
        lat, a = (j / rows - 0.5) * pi * 0.997, i / cols * 2 * pi
        r = sig(cos(lat), 0.44)
        x, y, z = sig(cos(a), 0.50), sig(sin(a), 0.53), sig(sin(lat), 0.55)
        crease = sin(a * 7 + phase + lat * 1.35) * 0.013 + 0.009 * cos(a * 11 - phase * 2 + lat * 0.6)
        gather = 0.84 * (abs(y) ** 7) * (1.0 - abs(z)) * sin(a * 13 + phase)
        return base + spin @ V(
            (
                half.x * x * (r + crease) + gather,
                half.y * y * (r + crease * 0.5) + x * 0.69,
                half.z * z + 0.84 * sin(phase + a * 5) * (1.0 - z * z) + 0.61 * x * y,
            )
        )

    vs = [point(j, i) for j in range(rows + 1) for i in range(cols)]
    fs = []
    uv = []
    for j in range(rows):
        for i in range(cols):
            k = (i + 1) % cols
            fs.append((j * cols + i, j * cols + k, (j + 1) * cols + k, (j + 1) * cols + i))
            uv.append(
                [
                    (i * 0.14, j * 0.112),
                    ((i + 1) * 0.14, j * 0.112),
                    ((i + 1) * 0.14, (j + 1) * 0.112),
                    (i * 0.14, (j + 1) * 0.112),
                ]
            )
    for j, order in ((0, -1), (rows, 1)):
        indices = tuple(j * cols + i for i in range(cols))[::order]
        fs.append(indices)
        uv.append([(vs[i].x / 32, vs[i].y / 32) for i in indices])
    part.add(vs, fs, C, lambda p: mul(tone, 0.73 + 0.27 * clamp((p.z - at[2] + half.z) / half.z)), uv, True)
    tube(J, [point(4, i) for i in range(cols)], 0.63, mul(tone, 1.08), 5, True)
    for side in (-1, 1):
        end = point(4, 7 if side > 0 else 21)
        rod(J, end, end + spin @ V((2, side * 1.93, 2.1)), 1.27, tone, 7)
    if stripe:
        for k in (0, cols // 2):
            strip = [point(j, k) + spin @ V((0.41 if k == 0 else -0.41, 0, 0)) for j in range(1, rows)]
            tube(J, strip, 0.78, stripe, 5)


start("Bales", (4198, -348, 163), "02   Freight")
skid(30, 60)
for level in range(4):
    for side in (-1, 1):
        color = R.choice([(0.88, 0.71, 0.47), (0.61, 0.56, 0.43), (0.72, 0.58, 0.41), (0.77, 0.69, 0.55)])
        sack(
            (u(-0.72, 0.72), side * (29 + u(-1.2, 0.9)), -39.19 + level * 29.46),
            (56.9, 58.26, 30.58),
            u(-4, 4),
            color,
            Teal if level % 2 else Red,
        )
for y in (-42, -15, 15, 42):
    tube(
        J,
        [
            (-29.7, y, -57),
            (-29.74, y, -39),
            (-28.9, y, -22),
            (-29.23, y, 3),
            (-29.5, y, 45),
            (-27.8, y, 58),
            (-22, y, 63.5),
            (-6, y, 64.15),
            (20, y, 63.5),
            (27, y, 60),
            (29.55, y, 50),
            (29.2, y, 4),
            (29.65, y, -41),
            (29.77, y, -57),
        ],
        1.17,
        0.68,
        7,
    )
    for side in (-1, 1):
        hoop(M, (side * 29.31, y, -56), 3.1, 0.68, 0.64, axis=X, n=10)
for side in (-1, 1):
    box(W, (29.6 * side, 0, -17.53), (2.4, 117.6, 9), mul(Oak, 0.82), 0.6)
    for y in (-42, -15, 15, 42):
        for dy in (-1.09, 1.09):
            tube(
                J,
                [
                    (29.6 * side, y + dy, -28),
                    (31.36 * side, y + dy, -21),
                    (31.37 * side, y + dy, -13),
                    (29.5 * side, y + dy, -8),
                ],
                0.8,
                0.81,
                5,
            )
finish()

start("Cask", (5000, -600, 165), "02   Freight")
skid(40, 40)
# A large staved water butt in its transport cradle.
profile = [(-54, 31), (-49, 32), (-27, 35.66), (0, 37.1), (26, 36.1), (53, 32.5), (60, 31.4)]
for i in range(24):
    a, b = i * pi / 12, (i + 0.977) * pi / 12
    tone = mul(Cedar, u(0.61, 1.31))
    for (z0, r0), (z1, r1) in zip(profile, profile[1:]):
        quad(
            W,
            [
                (cos(a) * r0, sin(a) * r0, z0),
                (cos(b) * r0, sin(b) * r0, z0),
                (cos(b) * r1, sin(b) * r1, z1),
                (cos(a) * r1, sin(a) * r1, z1),
            ],
            tone,
            uv=[
                (i * 0.085, z0 / 153),
                ((i + 1) * 0.085, z0 / 153),
                ((i + 1) * 0.085, z1 / 153),
                (i * 0.085, z1 / 153),
            ],
        )
lathe("Black", O, [(z, r - 0.65) for z, r in profile], 0.63, 24)
for z, r in [(-46, 33.82), (-24, 37.31), (20, 37.96), (49, 34.64), (57, 33.21)]:
    disc(M, (0, 0, z), r, 5.57, 0.72, 24, Z, 0.39)
    for j in range(8):
        n = V((cos(j * pi / 4), sin(j * pi / 4), 0))
        bolt(n * r + Z * z, n, 0.92, 0.64)
disc(W, (0, 0, 60), 31.5, 3.2, Oak, 24, Z, 0.6)
disc(W, (12, 12, 62.39), 4, 2, Dark, 11)
for sx, sy in product([-1, 1], repeat=2):
    box(W, (sx * 34.9, sy * 34.9, 5.3), (8.8, 8.8, 118.4), Dark, 0.67)
    for z in (-43, 53):
        box(M, (sx * 35, sy * 35, z), (9.72, 9.72, 9), 0.55, 0.47)
        bolt((sx * 39.7, sy * 35, z), X, 1.4, 0.73)
for s in (-1, 1):
    for z in (-48, 55):
        box(W, (0, s * 35.57, z), (61, 6.52, 8.85), Oak, 0.49)
        box(W, (s * 35.57, 0, z), (6.52, 61, 8.85), Oak, 0.49)
    beam(W, (s * 37.61, -33, -47), (s * 37.61, 33, 54), 7.85, 3.61, Cedar, 0.54, X)
    for y in (-29, 29):
        tube(
            J,
            [(s * 37.1, y, -55), (s * 37.5, y, 54), (s * 32.5, y, 61.7), (s * 26.7, y, 62.9), (0, y, 62.9)],
            1.48,
            0.76,
            7,
        )
finish()
