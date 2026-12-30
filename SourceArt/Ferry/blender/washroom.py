"""Through a pine door into a fluorescent room. The four drums share one faceplate."""

R.seed(517)
laundry = V((0, 30000, 0))
tub = "06   After midnight"
mint = (0.30, 0.611, 0.581)
sea = (0.064, 0.274, 0.302)
pool = (0.092, 0.431, 0.452)
white = (0.922, 0.954, 0.942)
tangerine = (0.969, 0.26, 0.055)
jet = (0.043, 0.062, 0.075)
ash = (0.646, 0.692, 0.696)
enamel = porcelain
plain = bpy.data.fonts.get("Bfont Regular") or bpy.data.fonts.get("Bfont")
if not plain:
    type_test = bpy.data.curves.new("Typesetter", "FONT")
    plain = type_test.font
    bpy.data.curves.remove(type_test)


def label(f, body, x, y, z, w, h, c=sea, material=enamel):
    f.word(body, x, y, z, w, h, c, material, plain)


start("StreetLaundry", laundry, tub)
north = Elevation(450 * X, -X)
south = Elevation(-450 * X, X)
west = Elevation(-350 * Y, Y)
east = Elevation(350 * Y, -Y)
# Slender grout lines, worn seafoam squares and a tiled band. The one wooden
# door from Low Ferry has the same proportions as the supply closet.
box(board, (0, 0, -6), (900, 700, 12), 0.44)
for i in range(30):
    for j in range(23):
        x = -435 + 30 * i
        y = -330 + 30 * j
        band = i in (2, 27) or j in (2, 20)
        c = (
            (0.26, 0.437, 0.407)
            if band
            else ((0.698, 0.765, 0.699) if (i + j) % 2 else (0.584, 0.688, 0.635))
        )
        if j == 2 or j == 20:
            c = (0.344, 0.502, 0.46)
        dx = 14.923
        dy = 14.923 + 2.5 * (j in (0, 22))
        y += -2.5 if j == 0 else 2.5 if j == 22 else 0
        quad(
            enamel,
            [(x - dx, y - dy, 0.42), (x + dx, y - dy, 0.42), (x + dx, y + dy, 0.42), (x - dx, y + dy, 0.42)],
            aged(c, 0.943, 1.018),
        )
for f, span in ((north, 700), (south, 700), (west, 900), (east, 900)):
    f.plank(0, -6, 150, span, 12, 300, (0.768, 0.827, 0.81), board)
    f.plank(0, 1, 5, span, 4, 10, jet, enamel, 0.61)
    for x, step in boards(-span / 2, span / 2, 21):
        for j in range(6):
            h = 10 + j * 16
            w = step / 2 - 0.105
            tint = mint if j != 5 else sea
            quad(
                enamel,
                [f(x - w, 0.76, h), f(x - w, 0.76, h + 15.81), f(x + w, 0.76, h + 15.81), f(x + w, 0.76, h)],
                aged(tint, 0.94, 1.055),
            )
    for z, h, col in [(108, 4, white), (112, 4, sea), (116, 4, pool), (241, 15, pool), (252, 5, mint)]:
        f.plank(0, 1.52, z, span, 1.39, h, col, enamel, 0.12)
    f.plank(0, 2, 120, span, 4, 3.1, white, enamel, 0.36)
    f.plank(0, 3, 287, span, 8, 23, ash, enamel, 0.57)
    f.plank(0, 7, 274, span, 8, 3, jet, steel, 0.36)
box(board, (0, 0, 306), (915, 715, 12), 0.77)
for x in range(-420, 421, 60):
    for y, w in boards(-350, 350, 60):
        box(board, (x, y, 299), (59.5, w - 0.43, 1.65), aged(white, 0.89, 0.98))
# Fluorescent pair and diffuser in each suspended channel.
for i, j in product(sides, repeat=2):
    p = V((225 * i, 175 * j, 0))
    for t in sides:
        rod(steel, p + V((0, 54 * t, 288)), p + V((0, 54 * t, 299)), 0.98, 0.64, 6)
        box(enamel, p + V((0, 62 * t, 284)), (29, 4, 11), ash, 0.43)
    box(steel, p + Z * 289, (30, 131, 4), 0.95, 0.67)
    for t in (-8, 0, 8):
        disc(F, p + V((t, 0, 282)), 2.1, 123, (0.782, 0.934, 1), 9, Y)
    for t in sides:
        box(enamel, p + V((14 * t, 0, 284)), (2, 126, 8), ash, 0.54)
for x, y in [(-307, 25), (114, 256), (364, -89)]:
    box(steel, (x, y, 296), (42, 42, 3), 0.67, 0.26)
    for z in range(5):
        box(
            enamel, (x, y, 294 - z * 0.81), (38 - z * 6, 38 - z * 6, 0.94), white if z % 2 == 0 else jet, 0.27
        )

# The building has no windows. Its painted bands stop at the same old door.
west.plank(0, 4, 109, 119, 9, 218, pitch)
for i in range(-3, 4):
    west.plank(i * 13, 8, 105, 12.83, 5, 209, aged(Oak), W, 0.37)
for s in sides:
    west.plank(s * 51, 8, 107, 12, 11, 214, Dark, W, 0.51)
    west.plank(0, 12, 103 + s * 71, 94, 7, 14, pine, W, 0.62)
    for t in sides:
        bolt(west(39 * t, 16, 103 + s * 71), Y, 1.83)
west.plank(0, 9, 216, 124, 15, 17, pine, W, 0.61)
west.plank(-36, 13, 100, 8, 3, 22, brass, Bz, 0.48)
disc(Bz, west(-36, 18, 104), 3.78, 8, brass, 14, Y, 1)
west.plank(0, 4, 243, 68, 13, 24, jet, enamel, 1.23)
west.plank(0, 11, 243, 62, 2, 18, (0.68, 0.796, 0.754), L, 0.59)
label(west, "EXIT", 0, 12.51, 243, 47, 12, (0.68, 0.082, 0.047))
# Channel letters set into an old enamel fascia with turbine badge and twin pinstripes.
north.plank(0, 3.6, 208, 393, 8, 75, white, enamel, 2.3)
north.picture(0, 8.8, 208, 389, 70, 2.68, 3.45, sea, enamel, 0.64)
label(north, "COIN-OP", 34, 10.37, 209, 263, 41, sea)
disc(enamel, north(-133, 11, 207), 24, 2.2, pool, 32, -X)
for dx in (-1, 1):
    hoop(enamel, north(-133, 12.9, 207), 14 + dx * 5, 0.96, white, -X, 32, 4)
disc(enamel, north(-138, 13.3, 214), 6.7, 1.91, white, 16, -X)
# Cold and hot lines, strainers and shutoffs above the four housings.
for z in (134, 145):
    rod(steel, north(-344, 5, z), north(344, 5, z), 2.48, 0.75, 10)
    for i in range(4):
        y = -225 + i * 150 + (8 if z == 134 else -8)
        disc(steel, north(y, 6, z), 4.45, 8, 1, 9, X)
        disc(enamel, north(y, 12, z), 4, 5, sea if z == 134 else wine, 9, X)
        tube(
            steel, [north(y, 6, z), north(y, 16, z - 6), north(y, 21, 113), north(y, 20, 104)], 1.76, 0.75, 8
        )
for y in (-315, -150, 0, 150, 315):
    north.plank(y, 2, 139.5, 6, 5, 28, jet, steel, 0.36)
finish()


start("StreetCall", laundry, tub)
# Payphone on a blue backboard. The handset, its rests and the return tray all
# stand proud. The subscriber sees the cord against pale tile from the door.
south.plank(0, 5, 148, 86, 8, 141, sea, enamel, 1.29)
south.picture(0, 10, 148, 85, 140, 4, 2.8, ash, steel, 0.56)
south.plank(0, 13, 195, 82, 6, 26, white, L, 0.78)
label(south, "TELEPHONE", 0, 16.45, 195, 66, 10, sea)
south.plank(0, 13, 139, 43, 18, 65, jet, enamel, 2.2)
south.plank(0, 23, 148, 39, 4, 40, ash, steel, 0.92)
south.plank(0, 23, 118, 39, 6, 18, jet, enamel, 0.73)
south.plank(0, 26.7, 118, 26, 2, 9, 0.68, steel, 0.5)
south.plank(0, 28.1, 118, 19, 2, 6, 0.65, coal, 0.25)
south.plank(8, 25.62, 163, 20, 2, 6, jet, enamel, 0.26)
south.plank(8, 26.86, 163, 9, 0.71, 1.12, 0.63, steel, 0.17)
south.plank(7, 25.91, 144, 20, 1.5, 26, jet, enamel, 0.56)
for i, char in enumerate("123456789*0#"):
    x = 7 + (i % 3 - 1) * 5.7
    z = 153 - i // 3 * 5.83
    south.plank(x, 27.51, z, 4.75, 2.76, 4.85, white, enamel, 0.55)
    label(south, char, x, 28.98, z, 0.46 if char == "1" else 1.87, 2.48, jet)
for z in (132, 159):
    south.plank(-11, 27, z, 12, 9, 6, jet, steel, 1.45)
    lathe(enamel, south(-11, 30, z), [(-2, 4), (0, 5), (4, 5.34), (6, 4.53), (8, 2.93)], jet, 19, X)
tube(
    enamel,
    [south(-11, y, z) for y, z in [(35, 159), (38, 156), (39, 153), (39, 137), (38, 135), (35, 132)]],
    2.5,
    jet,
    10,
)
tube(
    steel,
    [
        south(-11, 34, 128),
        south(-12, 30, 119),
        south(-15, 26, 107),
        south(-25, 21, 93),
        south(-33, 19, 89),
        south(-38, 18, 90),
        south(-41, 18, 97),
        south(-39, 18, 108),
        south(-31, 19, 117),
        south(-20, 19, 121),
    ],
    1.08,
    jet,
    9,
)
for z in (121, 127):
    disc(steel, south(-11, 34, z), 1.52, 4.31, 0.8, 7)
for x in (-28, 29):
    south.plank(x, 11.51, 145, 12, 2, 29, white, board, 0.23)
    for z in range(10):
        south.plank(x, 12.66, 156 - 2.49 * z, u(5.6, 10), 0.29, 0.57, sea, board)
south.plank(0, 15, 80, 84, 28, 5, ash, steel, 1.18)
for z, c in [(87, ochre), (95, sea)]:
    south.plank(11, 17, z, 34, 20, 7.69, c, board, 0.61)
    south.plank(11, 18, z, 33, 19.6, 6, cream, board, 0.26)
for y, z in ((-167, 197), (189, 187)):
    south.plank(y, 3, z, 62, 5, 64, white, enamel, 1)
    south.picture(y, 6, z, 60, 63, 4, 2.2, ash, steel)
    south.plank(y, 7, z + 20, 55, 1, 16, pool, enamel)
    label(south, "OPEN" if y < 0 else "WASH", y, 7.9, z + 20, 43, 10, white)
    if y < 0:
        label(south, "24", y, 7, z - 8, 30, 26, tangerine)
    else:
        for i in (-17, 0, 17):
            disc(enamel, south(y + i, 7, z - 6), 6, 2, sea if i == 0 else pool, 12, X)
            disc(enamel, south(y + i, 8, z - 6), 3.3, 0.73, white, 12, X)
    label(south, "HOURS" if y < 0 else "COLD   WARM   HOT", y, 7, z - 26, 38, 5, jet)
finish()

start("StreetSeats", laundry, tub)
# A row of moulded shells on a chrome beam. The table has a steel folding frame.
rod(steel, (-281, 325, 32), (-119, 325, 32), 4, 0.71, 10)
for x in (-267, -139):
    rod(steel, (x, 324, 2), (x, 324, 32), 3.28, 0.87, 10)
    box(steel, (x, 324, 2), (12, 45, 4), 0.79, 0.62)
for j in range(3):
    x = -260 + 60 * j
    profile = [
        (301, 40),
        (302, 44),
        (307, 47),
        (322, 45),
        (333, 46),
        (338, 51),
        (340, 62),
        (343, 77),
        (345, 84),
    ]
    for i in range(12):

        def rail(k, y, z):
            t = k / 6 - 1
            return V(
                (
                    x + t * (22 + (0.98 if z < 49 else -0.01 * (z - 52) ** 2 / 4)),
                    y - 3 * t * t,
                    z + 3.6 * t * t,
                )
            )

        for k in range(len(profile) - 1):
            a = rail(i, *profile[k])
            b = rail(i + 1, *profile[k])
            c = rail(i + 1, *profile[k + 1])
            g = rail(i, *profile[k + 1])
            quad(enamel, [a, b, c, g], tangerine, smooth=True)
            offset = V((0, 1.4, -1.82))
            quad(enamel, [a + offset, g + offset, c + offset, b + offset], clay, smooth=True)
            if i == 0:
                quad(enamel, [a, g, g + offset, a + offset], tangerine)
            if i == 11:
                quad(enamel, [b, b + offset, c + offset, c], tangerine)
            if k == 0:
                quad(enamel, [a, a + offset, b + offset, b], tangerine)
            if k == len(profile) - 2:
                quad(enamel, [g, c, c + offset, g + offset], tangerine)
    disc(steel, (x, 324, 37), 5, 13, ash, 10)
box(steel, (60, 170, 71), (70, 150, 5), 0.82, 1.22)
box(enamel, (60, 170, 74), (69.7, 149.7, 2), cream, 0.83)
for s in sides:
    y = 170 + s * 60
    tube(steel, [(35, y, 70), (33, y, 7), (37, y, 3), (84, y, 3), (87, y, 7), (85, y, 70)], 2.37, 0.92, 8)
    for t in sides:
        x = 60 + t * 22
        rod(steel, (x, y, 33), (x, y - 45 * s, 70), 1.5, 0.64, 8)
        disc(enamel, (x, y, 2.1), 3.89, 4, jet, 9)


# Wire laundry basket and a half-finished box of powder.
def basket(r, z):
    return [V((60 + r * cos(i * pi / 12), 202 + 1.35 * r * sin(i * pi / 12), z)) for i in range(24)]


for j in range(4):
    tube(enamel, basket(16 + j, 76 + 9 * j), 0.84, pool, 5, True)
for a, b in zip(basket(16, 76), basket(19, 103)):
    rod(enamel, a, b, 0.63, pool, 5)
disc(enamel, (60, 202, 76), 16, 2, pool, 19)
soap = Elevation((60, 127, 75), -X)
soap.plank(0, 0, 14, 19, 9, 28, tangerine, enamel, 0.5)
soap.plank(0, 5, 16, 19, 1.5, 11, sea, enamel, 0.23)
label(soap, "SUDS", 0, 6.05, 16, 15, 5, white)
# The clock is stuck just short of midnight.
disc(enamel, east(181, 5, 190), 26, 9, jet, 32, Y, 1.47)
disc(enamel, east(181, 10, 190), 23, 2.27, white, 36, Y)
for i in range(12):
    a = i * pi / 6
    v = V((sin(a), 0, cos(a)))
    rod(coal, east(181, 12, 190) + v * 18, east(181, 12, 190) + v * 21, 0.73, 1, 5)
for x, z, c in [(3, 206, jet), (1, 211, wine)]:
    rod(enamel, east(181, 13, 190), east(181 - x, 13, z), 1.12, c, 6)
disc(steel, east(181, 13, 190), 1.95, 3, 1, 10, Y)
finish()


# A fixed control panel and glass around the existing recessed tub. In the
# axle space local X points up and Z points out of the machine.
spin_axis = laundry + V((370, -225, 66))
surface("Chimney", None, (1, 0.94, 0.76), glow=1.25, two=True, unlit=True)
start("StreetDial", spin_axis, tub)
washface = Elevation(O, -X)
washface.plank(0, -38, 44.5, 87, 82, 3.7, white, enamel, 0.58)
washface.plank(0, -38, -62, 86, 81, 7, jet, enamel, 0.58)
washface.plank(0, 1.4, 35.6, 85.33, 4.4, 15.6, sea, enamel, 0.51)
washface.picture(0, 3.51, 35.72, 85.33, 15.8, 1.63, 1.35, ash, steel, 0.15)
washface.plank(0, 1.4, -45, 77, 3, 26, ash, steel, 0.63)
washface.plank(0, 3, -45, 73, 2.2, 23, white, enamel, 0.41)
for s in sides:
    for z in (41, 30, -54, -36):
        disc(steel, washface(s * (40 if z > 0 else 34), 4.57, z), 0.73, 0.65, white, 7, X)
    washface.plank(s * 40.95, 0.47, -1, 3, 1.52, 55, ash, steel, 0.19)
disc(steel, washface(-30, 5, 35.5), 6, 3.6, white, 19, -X, 0.6)
disc(enamel, washface(-30, 7, 35.5), 4.86, 2.6, jet, 19, -X, 0.48)
rod(enamel, washface(-30, 8.45, 35.5), washface(-27, 8.45, 38.3), 0.49, white, 6)
washface.plank(-5, 4.5, 35.5, 29, 2.3, 9.35, white, enamel, 0.43)
label(washface, "RINSE", -5, 5.87, 35.7, 21.5, 4.3, sea)
for i in range(3):
    disc(steel, washface(15 + 5 * i, 5, 35), 1.92, 2, 0.86, 9, X)
    disc(
        L,
        washface(15 + 5 * i, 6.14, 35),
        1.28,
        1.17,
        [tangerine, (0.72, 0.92, 0.62), (0.22, 0.45, 0.67)][i],
        9,
        X,
    )
washface.plank(33, 6, 35.61, 10, 6, 9, white, steel, 0.43)
washface.plank(33, 9.15, 35.8, 6, 1, 1.54, 0.93, coal)
lathe(steel, O, [(0.08, 29), (1.5, 29), (4.7, 27.1), (5.5, 24.6), (4.68, 22), (1, 22.7)], white, 48, -X, True)
hoop(enamel, -4.8 * X, 22, 0.97, jet, X, 44, 6)
hoop(steel, -5.71 * X, 25, 0.46, 1, X, 44, 6)
lathe("Chimney", O, [(4.4, 21.8), (6, 20.5), (8, 14.2), (8.59, 0.06)], (0.36, 0.53, 0.65), 40, -X, cap=False)
washface.plank(-27, 5, 0, 6, 6, 17, ash, steel, 1.22)
disc(steel, washface(-28, 9, 0), 2.23, 15, 1, 12, Z, 0.64)
tube(
    enamel,
    [washface(27, 4, -7), washface(31, 10, -6), washface(31, 11, 5), washface(27, 4, 7)],
    2.39,
    jet,
    10,
)
finish()
start("StreetPaddle", spin_axis, tub)
for j in range(3):
    v = rot(120 * j)
    box(steel, v @ V((20.62, 0, -17)), (2.3, 4.6, 32), ash, 0.83, v)
    for depth in range(-32, 0, 6):
        disc(enamel, v @ V((19.4, 0, depth)), 0.69, 0.3, jet, 7, v @ X)
for j in range(24):
    p = rot(15 * j) @ V((17, 0, -40))
    disc(steel, p, 1.19, 1.43, ash, 8, Z)
finish()
start("StreetCoat", spin_axis, tub)
# Folded lapels and the two rows of buttons on Teague's red coat.
redcoat = (0.476, 0.064, 0.028)
box(C, (0, 0, -15), (24, 25, 13), mul(redcoat, 0.55), 4.91)
for s in sides:
    box(C, (-1, 6.1 * s, -8.32), (23, 12.7, 4.71), redcoat, 1.31, rot(-2 * s))
    tube(
        C,
        [
            (10, s * 7, -13),
            (7, s * 12, -10),
            (0, s * 13, -9),
            (-4, s * 13, -8),
            (-10, s * 9, -6),
            (-12, s * 3, -5),
        ],
        3.91,
        mul(redcoat, 0.81),
        9,
    )
    p = [
        V((x, s * y, z))
        for x, y, z in [(12, 1, -5.6), (10, 8, -5), (7, 6, -4.1), (6, 9, -4.6), (-2, 0.32, -4.8)]
    ]
    part.add(p, [(0, 1, 2), (2, 3, 4), (4, 0, 2)], C, (0.301, 0.028, 0.013))
    tube(J, [p[0], p[1], p[2], p[3], p[4]], 0.23, (0.719, 0.48, 0.168), 4)
    for x in (-6, -1.8, 2.5):
        disc(Bz, (x, s * 3, -5.71), 0.86, 1.24, brass, 9, Z, 0.19)
tube(C, [(10, -7, -6), (13, -5, -7), (14, 0, -8), (13, 5, -7), (10, 7, -6)], 2.17, redcoat, 9)
finish()
