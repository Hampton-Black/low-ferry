"""The first door and the last. A one-person ticket office and the town board."""

R.seed(511)
hut = V((-4400, 600, 0))
sign = V((-3600, 430, 0))
ticket = "01   Passage"
marker = "02   Head count"
start("StreetTickets", hut, ticket)
gate = Elevation(-150 * Y, -Y)
lake = Elevation(-150 * X, -X)
floorboards(300, 300, 280)
gate.wall(300, 280, wine, [(0, 110, 0, 220)], cream, 20, True)
lake.wall(300, 280, wine, [(0, 80, 100, 180)], cream, 20, True)
for axis in (X, Y):
    Elevation(150 * axis, axis).wall(300, 280, wine, trim=cream, thick=20, upright=True)
for axis in (X, Y, -X, -Y):
    house = Elevation(axis * 150, axis)
    for z, width, depth, c in [
        (9, 17, 9, Dark),
        (88, 11, 7, cream),
        (214, 6, 6, Dark),
        (268, 12, 11, pitch),
        (280, 9, 18, cream),
    ]:
        if axis == -Y and z <= 220:
            for s in sides:
                house.plank(104 * s, 5, z, 91, depth, width, c, W, 0.4)
        else:
            house.plank(0, 5, z, 303, depth, width, c, W, 0.4)
    for s in sides:
        house.plank(s * 138, 7, 141, 12, 9, 265, cream, W, 0.65)
        for z in (45, 149, 203):
            bolt(house(s * 138, 12, z), axis, 1.35)
        # Carved corbels carry a four-sided roof with a broad shadow line.
        house.plank(124 * s, 25, 274, 11, 74, 10, pine, W, 0.64)
        beam(W, house(124 * s, 8, 224), house(124 * s, 56, 272), 7, 9, cream, 0.57)
        house.plank(124 * s, 10, 242, 12, 11, 54, pine, W, 0.58)
    house.plank(0, 47, 278, 407, 9, 14, Dark, W, 0.27)
    house.plank(0, 48, 287, 411, 11, 6, cream, W, 0.39)
    house.plank(0, 51, 292, 415, 7, 6, iron, M, 0.36)
    for t in range(10):
        p = (t / 10 - 0.5) * 404
        a = house(p, 52, 294)
        b = house(p + 40.4, 52, 294)
        end = house(0, -150, 383)
        part.add([a, b, end], [(0, 2, 1)], M, aged((0.45, 0.48, 0.47)))
        rod(M, a, end, 1.56, 0.61, 6)
box(W, (0, 0, 282), (399, 399, 7), Dark)
lathe(Bz, (0, 0, 381), [(-5, 16), (3, 16), (7, 9), (9, 4), (15, 7), (19, 5), (24, 1.8)], brass, 12)
disc(Fe, (0, 0, 426), 1.52, 65, 0.61, 8)
for z, r in [(438, 4), (443, 3.6), (458, 2)]:
    disc(Bz, (0, 0, z), r, 3, brass, 10)
# A directional vane with the cut-out profile of a sidewheeler.
rod(Fe, (0, -65, 426), (0, 65, 426), 1.21, 0.84, 7)
for side in sides:
    part.add(
        [V((side * 0.55, -86, 426)), V((side * 0.55, -52, 417)), V((side * 0.55, -52, 435))],
        [(0, 1, 2) if side > 0 else (0, 2, 1)],
        Bz,
        brass,
    )
box(Bz, (0, 36, 431), (2, 54, 8), brass, 0.42)
box(Bz, (0, 37, 441), (2, 32, 12), brass, 0.42)
box(Bz, (0, 29, 451), (2, 4, 13), brass, 0.3)
hoop(Fe, (0, 44, 430), 8, 1.52, 0.9, X, 16, 4)

gate.surround(0, 110, 0, 220, cream, 20)
gate.plank(0, 11, 251, 221, 10, 37, canal, W, 0.54)
gate.picture(0, 16.5, 251, 220, 37, 2, 2.6, cream)
gate.word("TICKETS", 0, 17.88, 251, 166, 22)
for s in sides:
    disc(Bz, gate(s * 96, 18, 251), 4, 1, brass, 8, -Y)
    gate.plank(s * 68, 11, 110, 12, 4, 21, 0.66, M, 0.51)
    hoop(Fe, gate(s * 68, 18, 110), 5.76, 1.48, iron, X, 13, 5)
    for z in (103, 117):
        bolt(gate(s * 68, 14, z), -Y, 1.18)
deckwalk(gate, -136, 136, 91, -13)

# Ticket grille, brass cage with a scallop in the bars for passing change.
lake.surround(0, 80, 100, 180, cream, 20)
lake.plank(0, 0, 99, 139, 68, 7, pine, W, 0.85)
for s in sides:
    beam(Fe, lake(52 * s, 6, 67), lake(52 * s, 27, 96), 4, 4, 0.77, 0.32)
    lake.plank(s * 77, 7, 141, 42, 7, 80, canal, P, 0.56)
    lake.picture(77 * s, 11, 141, 42, 80, 3.7, 5, Dark)
    for z in range(111, 174, 8):
        lake.plank(s * 77, 12, z, 30, 3, 6.4, jade, W, 0.41, rot(24, "X"))
for i in range(-5, 6):
    z = 104 if abs(i) > 1 else 124
    rod(Bz, lake(7 * i, -4, z), lake(7 * i, -4, 180), 1.01, brass, 7)
for z in (125, 169):
    rod(Bz, lake(-40, -4, z), lake(40, -4, z), 1.22, brass, 7)
for i in range(-4, 5):
    hoop(Bz, lake(i * 8, -4, 149), 3.5, 0.69, brass, -X, 10, 5, 3.4)
lake.plank(0, 9, 231, 209, 7, 56, canal, P, 0.43)
lake.picture(0, 13, 231, 208, 55, 3, 3, cream)
lake.word("LOW FERRY", 0, 15.3, 239, 169, 20)
lake.word("CROSSING", 0, 15.4, 218.5, 106, 11, amber)
lake.plank(0, 20, 81, 81, 3, 15, cream, W, 0.22)
lake.word("FARE   5¢", 0, 22, 81, 60, 8, pitch, board)
for i in range(5):
    lake.plank(-26 + i * 0.51, 8, 103 + i * 0.34, 16, 8, 0.21, cream, board, 0, rot(u(-11, 11)))
disc(Bz, lake(21, 11, 103), 8, 0.84, 0.87, 16)
lathe(Bz, lake(21, 11, 103), [(0, 2), (2, 5), (5, 5), (6, 2), (8, 1)], brass, 14)
lake.plank(0, -41, 98, 246, 68, 7, Oak, W, 0.32)
for i in range(7):
    lake.plank(0, -94, 122 + i * 12, 141, 22, 2.7, pine, W, 0.2)
for i in range(9):
    lake.plank(-69 + 17.3 * i, -95, 158, 2, 23, 74, Dark)
for i in range(17):
    lake.plank(17.3 * R.randrange(-4, 4) + 8.5, -93, 125 + R.randrange(6) * 12, 13, 16, 3, aged(cream), board)
oil_lamp(lake(0, 40, 188), 0.56)
rod(Fe, lake(0, 40, 201), lake(0, 40, 279), 0.91, 0.7, 6)
finish()

# The swinging door has the same local origin as its collision leaf.
start("StreetLeaf", hut + V((55, -144, 0)), ticket)
paneled_leaf(110, 220, Dark, (0.177, 0.30, 0.248))
finish()
start("StreetLock", hut, ticket)
for s in sides:
    # Each half hangs under the weight of the padlock in the middle.
    chain(gate(69 * s, 19, 111), gate(35 * s, 21, 100), 5, 6.65, Fe, 0.82, 10, 5, Y)
    chain(gate(35 * s, 21, 100), gate(1 * s, 21, 96), 5, 6.65, Fe, 0.76, 10, 5, Y)
hoop(Bz, gate(2, 24, 93), 6.4, 1.72, brass, Y, 16, 6, 1.18)
gate.plank(2, 24, 82, 17, 9, 17, brass, Bz, 1.26)
gate.plank(2, 28.61, 82, 12, 1, 13, 0.61, M, 0.47)
disc(coal, gate(2, 29.23, 83.1), 1.88, 0.44, 1, 9, -Y)
gate.plank(2, 29.51, 80.7, 1.77, 0.29, 4, 0.86, coal)
for s in sides:
    bolt(gate(2 + s * 6.53, 29, 82), -Y, 0.9)
finish()
start("StreetDusk", hut, ticket)
# Warm light beyond the open leaf, even when the real sky has gone blue.
for i in range(9):
    low, high = 220 * i / 9, 220 * (i + 1) / 9

    def glow(pt):
        t = clamp((pt.z - 28) / 190)
        return (1 - 0.53 * t, 0.31 + 0.39 * sin(t * pi), 0.074 + 0.48 * t)

    quad(F, [(-54, -114, low), (54, -114, low), (54, -114, high), (-54, -114, high)], glow)
finish()


start("StreetSign", sign, marker)
front = Elevation(O, -X)
board_green = (0.061, 0.197, 0.185)
front.plank(0, 0, 250, 360, 10, 170, pitch)
for z, step in boards(166, 334, 22):
    front.plank(0, 5.1, z, 360, 3.14, step - 0.19, aged(board_green, 0.83, 1.15), W, 0.18)
front.picture(0, 6, 250, 372, 181, 12, 10, Dark, W, 0.63)
front.picture(0, 7.17, 250, 338, 145, 1, 1.8, cream, ink, 0.18)
front.plank(0, 1, 344, 387, 31, 6, pine, W, 0.72)
front.plank(0, 1, 348, 393, 36, 3, 0.72, M, 0.39)
front.word("LOW FERRY", 0, 7.65, 276, 304, 54)
for s in sides:
    front.plank(104 * s, 7.45, 217, 64, 1.26, 2.34, amber, ink, 0.31)
    for j in (-1, 1):
        front.plank(135 * s, 7.49, 217 + j * 4.5, 14, 1.27, 2.61, amber, ink, 0.29, rot(38 * j * s, "Y"))
    front.plank(170 * s, -12, 171, 15, 16, 346, aged(Oak), W, 0.61)
    front.plank(170 * s, -12, 21, 19, 20, 41, 0.82, M, 1)
    beam(W, front(169 * s, -13, 128), front(100 * s, -12, 172), 8, 11, pine, 0.28, up=X)
    for z in (36, 128, 171, 248, 321):
        disc(Fe, front(s * 170, 13, z) if z > 165 else front(s * 170, -3, z), 1.41, 2, 0.86, 8, X)
    front.plank(170 * s, -12, 354, 9, 10, 71, Dark, W, 0.7)
    front.plank(170 * s, 53, 384, 9, 147, 9, Oak, W, 0.69)
    beam(Fe, front(170 * s, -4, 354), front(170 * s, 63, 380), 4, 5, iron, 0.3)
    tube(Fe, [front(170 * s, -14, 136), front(170 * s, -104, 0)], 2.14, 0.64, 6)
    rod(Fe, front(170 * s, 117, 356), front(170 * s, 117, 381), 1.31, 0.7, 7)
    oil_lamp(front(170 * s, 117, 332), 0.83)
for z in (192, 294):
    front.plank(0, -9, z, 342, 8, 14, Oak, W, 0.51)
finish()
# Both lines are painted in the same face. Only the second line changes after a choice.
for count in range(5, 11):
    start("StreetPop" + str(count), sign, marker)
    front.word("POP. " + str(count), 0, 7.65, 217, 123 if count == 10 else 106, 28)
    finish()
