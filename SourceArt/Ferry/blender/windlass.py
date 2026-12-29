"""Salvaged ferry timbers, the locked and dropped chain, and the axle that actually winds the line."""

R.seed(4121)
drum_z = 142
scrubbed = (0.729, 0.548, 0.368)
ironblue = (0.55, 0.637, 0.706)
pin = (0.893, 0.683, 0.392)
pearl = (0.886, 0.878, 0.824)
pitch = (0.146, 0.092, 0.062)
shank = (0.19, 0.22, 0.23)
housing = "03   The public well"


def studs(p, normal, r=1.22):
    p = V(p)
    disc(Fe, p, r * 1.5, 0.48, 0.48, 10, normal)
    bolt(p + normal * 0.45, normal, r, 0.67, G)


def lantern(p):
    # Old hurricane lamps. The perforations and guard wires make the light source visible from the street.
    p = V(p)
    lathe(M, p, [(-16, 5), (-15, 8), (-12, 8), (-9, 6), (-8, 7), (-6, 6)], 0.75, 18)
    lathe(Fe, p, [(8, 9.7), (9, 10), (12, 6), (14, 6), (15, 5.6), (17, 6.3), (18, 4.5)], 0.84, 20)
    lathe(L, p, [(-6, 4), (-5, 6), (-1, 6.34), (6, 4.92), (8, 4.6)], (1, 0.45, 0.123), 20)
    lathe(F, p, [(-5.4, 4.9), (-4, 6.18), (-1, 6.45), (4, 5.4), (6, 4.91)], (1, 0.495, 0.187), 20)
    hoop(Bz, p - Z * 9, 7, 0.67, pin)
    for s in (-1, 1):
        tube(
            Fe,
            [p + X * 6 * s - Z * 11, p + X * s * 9 - Z * 8, p + X * s * 9 + Z * 6, p + X * s * 5 + Z * 13],
            1.08,
            0.54,
            7,
        )
        tube(
            Fe,
            [p + X * s * 7 - Z * 9, p + Y * s * 6.6 - Z, p - X * s * 6 + Y * s * 3 + Z * 10],
            0.36,
            0.58,
            5,
        )
        for j in range(4):
            a = pi * (j - 1.5) / 5
            disc(
                "Black",
                p + Z * 13 + (Y * cos(a) + X * sin(a)) * 6 * s,
                0.86,
                0.25,
                0.37,
                7,
                V((sin(a), cos(a), 0)),
            )
    hoop(Fe, p + Z * 19, 2.7, 0.57, 0.68, Y, 12)
    tube(
        Fe,
        [
            p + Y * 31 + Z * 21,
            p + Y * 31 + Z * 29,
            p - Y * 1 + Z * 29,
            p - Y * 1 + Z * 19,
            p + Y * 1.9 + Z * 19,
        ],
        1.15,
        0.58,
        7,
    )
    beam(Fe, p + Y * 29 + Z * 18, p + Y * 12 + Z * 29, 1, 2, 0.56)
    box(M, p + Y * 30 + Z * 23, (5.8, 3.4, 16), 0.6, 0.6)


start("WellFrame", site, housing)
for s in (-1, 1):
    x = 122 * s
    box(W, (x, 0, 122), (16.6, 19, 249), mul(Oak, 1.08), 1.04)
    box(P, (x, -9.48, 127), (12.2, 1.1, 197), old_paint, 0.29)
    # Rust at the feet and sloping, square-pegged knees.
    for z in (6, 18, 101, 203):
        box(M, (x, 0, z), (17.58, 19.88, 4.48), 0.62, 0.34)
        studs((x, -10, z), -Y)
    for z in (48, 85, 113, 185):
        bolt((x, -10, z), -Y, 1.22, 0.74)
    beam(W, (x, 0, 185), (x - 51 * s, 0, 232), 11, 10, Oak, 0.72)
    for t in (-1, 1):
        beam(W, (x, t * 2, 197), (x, t * 68, 235), 9, 8.4, scrubbed, 0.61)
        studs((x + s * 5, t * 53, 226), X * s)
    box(W, (x, 0, 235), (12, 196, 14), scrubbed, 0.82)
    box(Fe, (x, -10.3, drum_z), (13.1, 2, 34), 0.69, 0.5)
    for z in (-12, 12):
        studs((x, -11.2, z + drum_z), -Y, 1.52)
    disc(M, (x, 0, drum_z), 12.8, 18, 0.82, 16, X, 1)
    for q in (-1, 1):
        disc(Bz, (x + q * 9, 0, drum_z), 9.9, 2.34, 0.6, 16, X, 0.49)
    for t in (-1, 1):
        box(Fe, (x, t * 85, 234.5), (13.1, 5, 14.31), shank, 0.32)
    for off in (-2, 2):
        # A few iron streaks showing through the old coat of paint.
        beam(W, (x + off, -10.12, 30), (x + off + 0.38, -10.12, u(48, 67)), 0.54, 0.32, honey)

# Cross head and a pitched roof with exposed rafter tails, capped seams and a broken tooth at one eave.
box(W, (0, 0, 231), (287, 14, 13), Dark, 1)
slope = 34 / 109
angle = math.degrees(math.atan(slope))
for s in (-1, 1):
    for x in (-147, -122, -61, 0, 61, 122, 147):
        beam(W, (x, 0, 273), (x, 109 * s, 239), 8.3, 10, Oak, 0.58)
    for i in range(6):
        y = s * (9.5 + 18.9 * i)
        box(
            W,
            (0, y, 281 - abs(y) * slope),
            (333, 19.5, 3.7),
            mul(scrubbed, u(0.64, 1.04)),
            0.55,
            rot(-angle * s, "X"),
        )
    for i in range(12):
        x = -154 + 28 * i
        top = 286 + u(-0.26, 0.26)
        # Sheet tin with upstanding seams and a turned drip edge.
        color = mul(R.choice([slate, ironblue, (0.618, 0.485, 0.395)]), u(0.66, 1))
        box(M, (x, s * 58, top - 58 * slope), (27.88, 121, 0.95), color, 0.27, rot(-angle * s, "X"))
        beam(
            Fe, (x - 13.9, s * 1, top + 1), (x - 13.9, s * 116, top - 116 * slope + 1), 1.14, 2.22, 0.52, 0.34
        )
        box(M, (x, 115 * s, top - 115 * slope - 2), (27.8, 0.84, 5.1), color, 0.27)
        if i == 9 and s == -1:
            continue
        w = 6.6 if i in (0, 11) else 10
        box(P, (x, 109 * s, 242), (27.97, 6.8, w), old_paint, 0.32)
        bolt((x, 112.6 * s, 243), Y * s, 0.93)
    box(W, (0, s * 89, 232), (332, 9, 7), Dark, 0.48)
    for k in (-1, 1):
        beam(P, (164 * k, 0, 280), (164 * k, s * 111, 245), 5.9, 11.5, old_paint, 0.53)
rod(M, (-171, 0, 286), (171, 0, 286), 4.2, 0.63, 10, 0.56)
# Sunlight catches a single gilded rule on the enamelled fascia.
box(W, (0, -94, 223), (265, 6, 28), Dark, 0.92)
box(P, (0, -97.25, 223), (259, 2.5, 26.43), (0.104, 0.279, 0.299), 0.58)
for z in (212.4, 233.6):
    box(K, (0, -98.61, z), (251, 0.22, 0.86), honey)
print_line("PUBLIC  WELL", (0, -98.66, 223), 193, 16, linen, mat=K)
for s in (-1, 1):
    box(K, (s * 111, -98.79, 223), (6.8, 0.38, 6.8), honey, 0.17, rot(45, "Y"))
    for h in (-8, 8):
        bolt((s * 123, -98.74, 223 + h), -Y, 0.78)
lantern((-122, -40, 157))
lantern((122, -40, 177))
finish()

start("WellAxle", site + Z * drum_z, "04   In motion")
rod(W, (-115, 0, 0), (115, 0, 0), 9.1, Oak, 24, 1)
for i in range(8):
    a = pi * i / 4
    box(
        W,
        (0, 8.58 * cos(a), 8.58 * sin(a)),
        (210, 1.35, 6.95),
        mul(scrubbed, u(0.57, 1)),
        0.34,
        rot(math.degrees(a), "X"),
    )
for s in (-1, 1):
    hoop(Fe, (78 * s, -11, 0), 5.14, 1.42, 0.73, Z, 14, 6, 1.05)
    disc(Fe, (s * 99, 0, 0), 10.35, 7, 0.73, 24, X, 0.65)
    disc(Fe, (s * 126, 0, 0), 6, 34, 0.6, 16, X, 0.47)
    for a in (0, pi / 2, pi, 3 * pi / 2):
        bolt((s * 99, 10.23 * cos(a), 10.23 * sin(a)), V((0, cos(a), sin(a))), 1, 0.69)
    disc(W, (s * 20, 0, 0), 15, 4, Dark, 24, X, 1.2)
    hoop(Fe, (s * 20, 0, 0), 14.57, 0.78, 0.83, X)
for j in range(12):
    hoop(J, (-16.3 + 2.94 * j, 0, 0), 10.79, 1.53, mul(Cedar, u(0.81, 1.0)), X, 26, 6)
    hoop(J, (-16.22 + 2.94 * j, 0, 0), 12.04, 0.29, 0.718, X, 24, 4)
# Jubal rests his palm on a turned wooden grip at radius 17.
box(Fe, (140, 0, -8.5), (5.5, 6.5, 21.5), ironblue, 0.92)
disc(Fe, (140, 0, 0), 7.85, 5.44, 0.71, 18, X, 0.84)
studs((143.3, 0, 0), X, 3.62)
rod(Fe, (136, 0, -17), (170, 0, -17), 1.56, 0.6, 10)
lathe(
    W,
    (144, 0, -17),
    [(0, 2.9), (1, 3.5), (3, 2.55), (12, 2.32), (20, 2.8), (22, 3.45), (24, 2.89)],
    honey,
    18,
    X,
)
for x in (147, 164, 169):
    disc(Bz, (x, 0, -17), 2.95, 1.3, pin, 14, X, 0.33)
bolt((170, 0, -17), X, 2, 1, G)
finish()


def padlock(p, down):
    # Loop and crown, brass keyhole with an iron escutcheon. Same lock in both positions.
    p = V(p)
    basis = rot(-89, "X") if down else I
    x, y, z = basis @ X, basis @ Y, basis @ Z
    body = p - z * 13
    box(Fe, body, (13.6, 6.7, 14.6), 0.42, 1.3, basis)
    box(Bz, body - y * 3.4, (11.7, 1.2, 12.5), pin, 1.1, basis)
    for s in (-1, 1):
        for t in (-1, 1):
            bolt(body + x * 4.13 * s + z * 4.44 * t - y * 4.1, -y, 0.51, 0.83)
    disc("Black", body - y * 4.12 + z, 1.37, 0.36, 0.49, 13, y)
    box("Black", body - y * 4.13 - z * 1.23, (1.49, 0.32, 3.5), 0.4, 0, basis)
    bend = [p + x * 4.8 * cos(i * pi / 10) + z * 4.8 * sin(i * pi / 10) for i in range(11)]
    tube(G, [p + x * 4.8 - z * 9] + bend + [p - x * 4.8 - z * (2 if down else 9)], 1.37, ironblue, 9)


start("WellLocked", site, "05   Teague's chain")
for s in (-1, 1):
    # Through the staples on the spindle, down across the well and through one common lock.
    chain((78 * s, -14, 142), (42 * s, -64, 98), 8, 8.1, Fe, 0.82, 14, 6)
    chain((42 * s, -64, 98), (4.5 * s, -106, 79.5), 6, 8.1, Fe, 0.82, 14, 6)
    chain((4.5 * s, -106, 79.5), (2.9 * s, -117, 63.3), 2, 8.1, Fe, 0.8)
padlock((0, -117, 63), False)
# A rate board hung by two scraps of cord. No names survive in the lettering.
p = V((41, -78, 111))
for x in (20, 62):
    sag(J, (x, -76, 119), (x, -71 if x == 20 else -38, 101 if x == 20 else 120), 1, 0.53, 0.52)
box(W, p, (60, 3.6, 21.5), Dark, 0.82)
box(P, p - Y * 1.8, (59, 1.14, 20.32), wine, 0.43)
for y, z in ((-80.4, 103), (-80.4, 119)):
    box(K, (41, y, z), (56, 0.32, 0.51), linen)
print_line("BY THE CUP", p - Y * 2.51, 51.1, 9.4, linen, mat=K)
for s in (-1, 1):
    bolt(p + X * s * 27.4 - Y * 2.69, -Y, 0.77)
finish()

start("WellLoose", site, "06   After the job")
kinks = [
    (7, -121, 4.6),
    (62, -130, 4.3),
    (87, -116, 4.48),
    (102, -93, 4.4),
    (117, -117, 4.4),
    (62, -150, 4.45),
    (29, -139, 4.3),
    (51, -122, 11),
    (126, -139, 4.4),
    (101, -159, 4.4),
    (74, -139, 11),
    (34, -153, 4.3),
]
for a, b in zip(kinks, kinks[1:]):
    chain(a, b, max(2, round((V(b) - V(a)).length / 9.32)), 8.1, Fe, 0.73, 12, 5, Z)
padlock((31, -152, 4), True)
finish()
