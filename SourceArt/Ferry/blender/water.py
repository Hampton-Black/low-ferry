"""Three drinking pails, the bail, flume and spill. The cooper's repair also identifies the load in the drum."""

R.seed(918)
water_group = "07   The row of pails"
act = "04   In motion"
steel = (0.64, 0.708, 0.721)
reflection = (0.134, 0.19, 0.22)
runoff = "Trickle"


def pail(p, s=1, wet=True, wood=True, metal=True, mark=False, handle=True, angle=0):
    p = V(p)
    pose = rot(angle)

    def local(x, y, z):
        return p + pose @ V((x, y, z)) * s

    n = 15
    if wood:
        # Tapered staves, chamfered across the lip. The dry bottoms carry collected dust.
        for i in range(n):
            a0 = (i - 0.5) * 2 * pi / n - pi / 2 + 0.005
            a1 = (i + 0.5) * 2 * pi / n - pi / 2 - 0.005
            tint = mul(R.choice([scrubbed, Oak, Cedar, (0.871, 0.637, 0.398)]), u(0.72, 1.05))
            h = u(33.7, 34.4)
            profile = [
                (12.8, 0.1),
                (13.9, 12),
                (15.93, h - 0.5),
                (15.61, h),
                (14.66, h),
                (14.33, h - 0.43),
                (11.38, 1),
            ]
            pts = []
            colors = []
            faces = []
            for k, (r, z) in enumerate(profile):
                for a in (a0, a1):
                    pts.append(local(cos(a) * r, sin(a) * r, z))
                    shade = (
                        [0.21, 0.42, 0.86, 1, 0.91, 0.43, 0.09][k]
                        if wet
                        else [0.69, 0.91, 0.96, 1, 1, 0.77, 0.57][k]
                    )
                    colors.append(mul(tint if wet else linen, shade * u(0.88, 1.03)))
                j = k * 2
                nxt = (j + 2) % (2 * len(profile))
                faces.append((j, j + 1, nxt + 1, nxt))
            faces += [tuple(range(0, 14, 2)), tuple(range(13, 0, -2))]
            # Give each strip of wood grain along the stave, even where the boards turn into the rim.
            off = u(0, 1)
            grain = [[(off + (j % 2) * 0.061, off + pts[j].z / 134.0) for j in face] for face in faces[:-2]]
            grain.extend(
                [
                    [(off + profile[j // 2][0] * 0.017, off + pts[j].z / 134.0) for j in face]
                    for face in faces[-2:]
                ]
            )
            part.add(pts, faces, W, colors, grain)
        disc(W, p + Z * 2.45 * s, 11.97 * s, 2 * s, pitch if wet else linen, 16)
        if not wet:
            for i in range(14):
                x, y = u(-6.3, 6.3), u(-6.3, 6.3)
                flake(local(x, y, 3.5), u(0.25, 1.4) * s, u(0.17, 0.6) * s, Cedar, 4)
    if not metal:
        return

    def band(z, h, r, mat, c):
        lathe(
            mat,
            p,
            [
                (s * (z - h / 2), r * s),
                (s * (z + h / 2), s * (r + h * 0.092)),
                (s * (z + h / 2), s * (r - 0.5)),
                (s * (z - h / 2), s * (r - 0.64)),
            ],
            c,
            24,
            closed=True,
        )

    for z, h, r in [(3.4, 2.1, 13.23), (11, 1.34, 13.89), (29.7, 2.24, 15.59)]:
        band(z, h, r, Fe, 0.81)
        for a in [-2.19, -1.94, -0.35, 2.63]:
            p0 = local((r + 0.1) * cos(a), (r + 0.1) * sin(a), z)
            bolt(p0, pose @ V((cos(a), sin(a), 0)), 0.47 * s, 0.8, G)
    # Two worn blue bands are readable at a distance.
    band(25, 2.07, 15.31, P, old_paint)
    band(22.7, 0.61, 15.12, K, linen)
    for side in (-1, 1):
        d = pose @ X * side
        box(M, local(15.53 * side, 0, 29.49), (0.86 * s, 5 * s, 8 * s), 0.73, 0.22, pose)
        disc(G, local(side * 16.03, 0, 31.76), 1.63 * s, 2.24 * s, 0.76, 12, d)
    if mark:
        # The front stave split. Somebody made it good with copper and three mismatched nails.
        box(
            Bz,
            local(0, -14.75, 17),
            (6.4 * s, 0.61 * s, 7.39 * s),
            (0.94, 0.568, 0.337),
            0.2,
            pose @ rot(6, "X") @ rot(39, "Y"),
        )
        for x, z in [(0, 14.2), (-2.2, 17.2), (1.8, 18.7)]:
            bolt(local(x, -15.34 - (z - 17) * 0.088, z), pose @ -Y, 0.53 * s, 0.42)
    if handle:
        t = 71 if mark else 93
        arc = pose @ rot(t, "X")
        o = p + Z * 31.8 * s
        tube(
            Fe,
            [o + arc @ V((17 * cos(i * pi / 16), 0, 17.1 * sin(i * pi / 16))) * s for i in range(17)],
            0.52 * s,
            0.64,
            6,
        )
        disc(W, o + arc @ Z * (16.6 * s), 1.25 * s, 10.5 * s, honey, 10, pose @ X, 0.32 * s)


for key, wet in (("Damp", True), ("Dry", False)):
    start("Well" + key, site, water_group)
    for i, p in enumerate(pails):
        pail(p, wet=wet, metal=False, angle=(0, 26, -25)[i])
    finish()
start("WellHoops", site, water_group)
for i, p in enumerate(pails):
    pail(p, wood=False, mark=i == 0, angle=(0, 26, -25)[i])
finish()


def pool(p, r):
    # Concentric meniscus and sky on the last inch.
    p = V(p)
    profile = [
        (0, r),
        (0.36, r),
        (0.28, r * 0.941),
        (0.22, r * 0.87),
        (0.245, r * 0.69),
        (0.29, r * 0.43),
        (0.23, r * 0.1),
    ]

    def reflected(v):
        offset = v - p
        fade = 1 - 0.65 * (offset.length / r) ** 4
        sky = 0.74 + 0.34 * sin(v.x * 0.23 + v.y * 0.07)
        glint = max(0, cos(v.x * 0.49 - v.y * 0.22 + 0.12 * sin(v.x))) ** 9
        return tuple((k * sky + h * glint) * fade for k, h in zip(reflection, (0.23, 0.15, 0.07)))

    lathe(aqua, p, profile, reflected, 36)
    hoop(aqua, p + Z * 0.35, r * 0.96, 0.075, reflection, Z, 36, 4)
    for i in (1, 2):
        path = []
        for j in range(9):
            a = 1.1 + 1.78 * i + j * 0.132
            path.append(p + V((cos(a), sin(a), 0)) * r * (0.93 - 0.09 * i) + Z * 0.322)
        tube(aqua, path, 0.067, mul(steel, 0.55), 4)


start("WellWater", site, water_group)
for i, p in enumerate(pails):
    pool(p + Z * 28.6, 14.04)
finish()
start("WellFull", site, water_group)
for i, p in enumerate(pails):
    pool(p + Z * (33.51 + 0.07 * i), 14.51)
finish()


def stain(p, r, aspect, tint, level=0.29):
    # Match the UVs on the basin and soften the boundary with a feathered ring.
    p = V(p)
    n = R.randint(9, 17) if r < 11 else 37
    lengths = [u(0.60, 1.35) for _ in range(n)]
    xy = []
    for i, radius in enumerate(lengths):
        angle = i * 2 * pi / n
        rounded = 0.52 * radius + 0.24 * (lengths[i - 1] + lengths[(i + 1) % n])
        xy.append(V((cos(angle), aspect * sin(angle), 0)) * (r * rounded))
    # Splash marks within the wet patch fade to damp clay instead of a light ring.
    edge = (0.143, 0.168, 0.15) if level >= 0.61 else (0.566, 0.449, 0.348)
    pts = [p + Z * level] + [p + v * f + Z * (level - 0.034 * f) for f in (0.72, 1.0) for v in xy]
    colors = (
        [tint] + [mul(tint, u(0.79, 1.13)) for i in range(n)] + [mul(edge, u(0.81, 1.02)) for i in range(n)]
    )
    fs = []
    for j in range(n):
        a = 1 + j
        b = 1 + (j + 1) % n
        fs.extend([(0, a, b), (a, a + n, b + n, b)])
    part.add(pts, fs, "Damp", colors, lambda j, i: ((pts[i] + site).x / 452, (pts[i] + site).y / 452), True)


start("WellTrail", site, water_group)
for i, p in enumerate(pails):
    stain(p, 24, 1.13, (0.181, 0.197, 0.168), 0.32 + 0.018 * i)
    for _ in range(9):
        stain(p + V((u(-20, 20), u(-35, -12), 0)), u(0.85, 4.9), 1.03, (0.193, 0.211, 0.198), u(0.32, 0.37))
for i in range(29):
    # Two loaded hands, left and right of the footstones. One faltering run of drops toward the houses.
    p = V((-143 + i * 4.2 + (-1) ** i * 41 + u(-13, 13), -92 - i * 31 + u(-12, 12), 0))
    stain(p, u(2, 6.4), u(0.98, 1.65), (0.147, 0.17, 0.151), 0.34)
    for j in range(R.randint(1, 4)):
        stain(p + V((u(-6, 6), u(-18, 4), 0)), u(0.6, 2.1), 1.2, (0.179, 0.186, 0.162), 0.38 + 0.03 * j)
finish()

start("WellOverflow", site, "08   A returned man")
for i, p in enumerate(pails):
    # A single wet bank avoids seams where three overlapping puddles meet.
    if i == 1:
        stain(p + V((0, -20, 0)), 84, 0.547, (0.139, 0.149, 0.121), 0.57)
    # A thin runnel goes over the lowest stave. Break it into drops close to the ground.
    for a in ((-1.2, -2.26), (-1.42,), (-1.79, -2.77, -0.42))[i]:
        d = V((cos(a), sin(a), 0))
        path = [
            p + d * 13.6 + Z * 33.78,
            p + d * 15.2 + Z * 34.41,
            p + d * 15.96 + Z * 34.18,
            p + d * 16.38 + Z * 32.7,
            p + d * 16.57 + Z * 29,
            p + d * 16.71 + Z * 22,
            p + d * 16.74 + Z * 16,
            p + d * 16.91 + Z * u(5, 12),
        ]
        strength = u(0.61, 1.13)
        tube(
            runoff,
            path,
            [size * strength for size in (0.4, 0.58, 0.68, 0.51, 0.47, 0.36, 0.27, 0.09)],
            mul(steel, 0.84),
            7,
        )
        for h in (1.1, 2.3, 4.3):
            a0 = p + d * 17 + Z * h
            rod(runoff, a0, a0 + Z * u(0.23, 1.1), u(0.14, 0.36), steel, 5)
        stain(p + d * 17, u(6, 10), u(0.91, 1.52), (0.078, 0.107, 0.11), 0.63)
        for _ in range(8):
            stain(p + d * u(19, 30) + X * u(-4, 4), u(0.5, 2.1), 1.05, (0.067, 0.087, 0.08), u(0.64, 0.79))
finish()
# Facing the room in the fourth drum. Turn the same repaired stave toward the glass.
start("WellLoad", O, "09   The fourth drum")
part_start = len(part.vertices)
pail((0, 0, 0), 0.74, True, True, True, True, True)
for i in range(part_start, len(part.vertices)):
    x, y, z = part.vertices[i]
    a = rot(-25) @ rot(-76, "X") @ V((x, -y, z - 12.5))
    part.vertices[i] = B((a.x, a.y, a.z - 15.5))
finish()


# The rope comes off a 12 cm winding barrel. One full turn lifts the bail through 2 pi r.
# The bucket tilts about the two ears, leaving the bail vertical and the rope taut.
drop_x = 0
drop_y = -12
bottom = 6.4
weight = 0.705
sling = bottom + 31.76 * weight
at = site + V((drop_x, drop_y, sling))
start("WellLift", at, act)
pail((0, 0, -31.76 * weight), weight, wet=True, handle=False)
box(M, (0, 6, -18), (5, 16, 2), 0.58, 0.4)
disc(Bz, (0, 14, -18), 1.74, 5.4, 0.49, 12, X)
finish()
start("WellBail", at, act)
tube(Fe, [V((12.45 * cos(i * pi / 16), 0, 14.05 * sin(i * pi / 16))) for i in range(17)], 0.65, 0.81, 7)
hoop(Fe, (0, 0, 16.16), 2.42, 0.76, 0.86, Y, 12, 6)
for z in (18, 19.4, 20.8):
    disc(J, (0, 0, z), 1.76, 0.94, Dark, 10)
finish()

start("WellRope", site + V((0, -12, 142)), act)
# Model the full loose fall so winding the rope does not stretch the cross section.
fall = drum_z - sling - 20.8
rod(J, (0, 0, -fall), (0, 0, 0), 1.13, 0.71, 10)
for k in range(2):
    tube(
        J,
        [
            V((0.81 * cos(k * pi + 0.66 * i), 0.81 * sin(k * pi + 0.66 * i), -fall * i / 125))
            for i in range(126)
        ],
        0.38,
        mul(Cedar, 0.76),
        4,
    )
finish()

start("WellFlume", site, act)
# A pivoting bail tips the pail against an iron trip. A narrow wooden race delivers water to the row.
box(Fe, (14, 16, 83), (3.6, 5, 56), 0.54, 0.51)
beam(Fe, (14, 16, 103), (14, -1, 110), 3.4, 3.2, 0.62, 0.5)
disc(Bz, (9.3, 0, 109), 2.81, 13.5, 0.71, 10, X)
beam(W, (14, 8, 74), (14, 104, 74), 8, 8, Dark, 0.64)
for x in (-101, -67, 17):
    box(W, (x, -42, 75), (8, 28, 6), Oak, 0.51)
source = V((18, -40, 85))
end = V((-144, -59.1, 74.5))
forward = (end - source).normalized()
right = Z.cross(forward).normalized()
beam(W, source, end, 22, 3, Dark, 0.53)
for s in (-1, 1):
    d = right * s * 10.75 + Z * 4.48
    beam(W, source + d, end + d, 2.25, 9.3, Oak, 0.42)
    beam(Fe, source + d + Z * 4.58, end + d + Z * 4.58, 2.91, 0.73, 0.68, 0.16)
    for t in (0.08, 0.39, 0.93):
        a = source.lerp(end, t) + d
        studs(a + right * (1.26 * s), right * s, 0.86)
box(W, source + Z * 4.35, (2.9, 22, 9.5), Dark, 0.39, rot(6.5))
# The end is supported by two small feet at the edge of the well.
for x in (-93, -63):
    p = source.lerp(end, (18 - x) / 162)
    box(W, (p.x, p.y, 73.5), (6.5, 18, max(2, (p.z - 74.98) * 2)), Dark, 0.39, rot(6.5))
finish()

start("WellPour", site + V((0, -17.6, 93.5)), act)
for x in (-2.3, 0.37, 2.84):
    vs = []
    radii = []
    for i in range(12):
        t = i / 11
        vs.append(V((x * (1 + t * 0.2), 0.6 - t * 22.4, 0.21 + t * 1.8 - 10.8 * t * t)))
        radii.append(u(1, 1.57) * (1 + 0.25 * t))
    tube(runoff, vs, radii, steel, 7)
finish()
start("WellRace", site + source, act)
beam(aqua, Z * 2.09, end - source + Z * 1.92, 19, 1.04, reflection, 0.37)
for i in range(19):
    pos = (end - source) * u(0.12, 0.96) + right * u(-9.3, 9.3) + Z * 2.65
    beam(aqua, pos, pos + forward * u(0.83, 5.8), u(0.09, 0.45), 0.12, steel)
finish()

start("WellStream", site + end + Z * 2.2, act)
# A broken sheet at the lip, separating as it falls into the first pail.
for k in range(6):
    path = []
    for i in range(23):
        t = i / 22
        path.append(
            V(
                (
                    -t * (11 + 1.83 * cos(k * 6.84)) - 0.42 + 0.21 * sin(t * 12 + k),
                    (k - 2.5) * 2.71 * (1 - t * 0.52) + u(-0.29, 0.29),
                    -47.89 * t * t,
                )
            )
        )
    tube(
        runoff,
        path,
        [u(1.05, 1.48) * (1.18 - 0.83 * i / 22) for i in range(23)],
        mul(steel, u(0.64, 1.07)),
        7,
    )
finish()

start("WellSpray", site + first_pail + Z * 29, act)
for j in range(29):
    a = u(-pi, pi)
    p0 = V((cos(a), sin(a), 0)) * u(1.96, 10) + Z * u(0.22, 6.5)
    rod(runoff, p0, p0 + Z * u(0.32, 1.67), u(0.14, 0.32), linen if j % 5 == 0 else steel, 5)
for r in (5, 9, 12):
    hoop(runoff, (0, 0, 0.37), r, 0.116, steel, Z, 29, 5, 0.73)
finish()

# The keeper's ash crook has a palm-polished grip and a worn iron shoe.
start("WellCrook", site + V((329, -62, 0)), "03   The public well")
lathe(W, O, [(0.1, 1.45), (12, 1.29), (38, 1.51), (71, 1.32), (84, 1.86), (89, 1.99)], Oak, 12)
disc(Fe, (0, 0, 3.6), 1.65, 7.2, 0.62, 12)
for j in range(6):
    hoop(J, (0, 0, 75 + j * 1.48), 1.61, 0.69, Dark, Z, 10, 5)
tube(
    W,
    [
        (0, 0, 88),
        (0, -0.8, 91),
        (0, -2.3, 92.2),
        (0, -4.1, 92.8),
        (0, -8, 92.8),
        (0, -10.6, 90.3),
        (0, -10.8, 87.2),
    ],
    2.05,
    honey,
    10,
)
disc(Bz, (0, 0, 85.84), 2.13, 2.4, pin, 12)
finish()


# The original machine is a closed box with a flat black disc. The pail needs actual depth.
# Keep the existing front, width, control strip and collision, with a round cut through to a tub.
# Axle space has X up and Z toward the laundromat. Only the pail and paddle turn.
start("WellDrum", O, "09   The fourth drum")
n = 48
angles = [2 * pi * i / n for i in range(n)]
rim = [V((cos(a), sin(a), 0)) for a in angles]
vs = [v * 23 for v in rim] + [v * (42.5 / max(abs(v.x), abs(v.y))) for v in rim]
fs = [(i, i + n, n + (i + 1) % n, (i + 1) % n) for i in range(n)]
part.add(vs, fs, "Foolscap", 1)
for x, h in [(-54.25, 23.5), (43.25, 1.5)]:
    box("Foolscap", (x, 0, -40), (h, 85, 80), 1)
for s in (-1, 1):
    box("Foolscap", (0, s * 42.1, -40.2), (85, 0.8, 79.6), 1)
box("Foolscap", (0, 0, -79.5), (85, 84, 1), 1)
lathe("Black", O, [(-44, 23.6), (-44, 22), (-2, 22), (1, 21.85), (2, 23.6)], 0.63, 48, closed=True)
disc("Black", (0, 0, -42), 22.9, 2, 0.72, 48)
for depth in (-33, -16, -6):
    hoop(Fe, (0, 0, depth), 21.88, 0.53, 0.24, Z, 48, 6)
lathe(
    "Foolscap",
    O,
    [(-1, 26.6), (0.78, 27), (3, 27), (4, 26.6), (4, 22), (2, 21.86), (-1, 23.7)],
    1,
    48,
    closed=True,
)
finish()
