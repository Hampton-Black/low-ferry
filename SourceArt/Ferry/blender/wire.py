# The board and the key use independent pivots for the only things that change.
R.seed(18033)
board = V((-250, 263, 161))
start("OfficeBoard", shop + board, "05   Spring correspondence")
box(W, (0, 4.4, 0), (225, 8.8, 121), walnut, 0.57)
for i in range(13):
    box(W, (-96 + i * 16, 0.48, 0), (15.77, 2.44, 101), mul((0.44, 0.275, 0.157), u(0.78, 1.06)), 0.17)
box(C, (0, -0.98, 0), (204, 0.83, 96), (0.185, 0.26, 0.169), 0.37)
frame((0, -0.45, 0), 223, 117, 7, 8.9, saddle, W, 0.65)
frame((0, -2.54, 0), 212, 106, 4.12, 4, walnut, W, 0.38)
frame((0, -3, 0), 205, 99, 1.78, 3.14, brass, Bz, 0.34)
box(W, (0, -0.62, 60.63), (232, 16, 5.1), walnut, 0.64)
box(W, (0, -3.72, -59.1), (229, 24, 5.32), walnut, 0.56)
box(W, (0, -14.7, -56.63), (229, 3.6, 3.2), Oak, 0.37)
for s in [-1, 1]:
    for q in [-1, 1]:
        bolt((107.4 * s, -5.07, 54.8 * q), -Y, 1.54, 0.68, Bz)
    for i in range(2):
        line(60 * s, -1.49, 37 + 2 * i, 50 - 0.55 * i, 0.42, brass, K)
    flash((91 * s, -1.52, 38), 11, brass, K)
print_line("DISPATCHES", (0, -1.76, 38), 59, 8.25, ivory, mat=K)
# A stick of red sealing wax, spare tacks, punctures left by previous notices.
for i in range(44):
    x, z = u(-99, 99), u(-45, 28)
    disc(Fe, (x, -1.503, z), u(0.17, 0.41), 0.13, 0.16, 6, -Y)
for i in range(7):
    x = u(-88, 91)
    disc(Bz, (x, -9, -56.03), 0.91, 0.42, brass, 9, Z)
    disc(Fe, (x, -9, -55.28), 0.16, 1.16, 0.47, 6, Z)
rod(P, (-91, -11, -55.33), (-73, -10, -55.33), 1.42, oxblood)
red_ink = (0.481, 0.119, 0.075)
rule = (0.486, 0.391, 0.252)
hand = (0.043, 0.064, 0.080)
folds = []


def sheet(x, z, w, h, angle, tint, middle=False):
    right = rot(angle, "Y") @ -X
    up = rot(angle, "Y") @ Z
    pos = V((x, -2.17, z))

    def pt(a, b, d=0):
        return pos + right * a + up * b - d * Y

    # The page is pinned, bowed at its lower corners and folded along two creases.
    xs = [-0.5 * w, -0.44 * w, -0.21 * w, 0.28 * w, 0.44 * w, 0.5 * w]
    ys = [-0.5 * h, -0.435 * h, -0.318 * h, -0.298 * h, 0.226 * h, 0.24 * h, 0.431 * h, 0.5 * h]
    fan = u(0.4, 1)
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):

            def corner(a, b):
                curl = (0.11 if b in (2, 5) else 0) + (1.1 if a in (0, 5) else 0.1) * (1.3 if b == 0 else 0.1)
                return pt(xs[a], ys[b], curl * fan)

            quad(
                silk,
                [corner(i, j), corner(i, j + 1), corner(i + 1, j + 1), corner(i + 1, j)],
                mul(tint, [1, 0.979, 0.858, 1, 0.913, 0.989, 0.954][j]),
            )

    # Light ochre stock, two hairlines and preprinted company mark. These stay on the blank.
    def bar(a, b, width, height, colour, d=0.242):
        quad(
            silk,
            [
                pt(a - width / 2, b - height / 2, d),
                pt(a - width / 2, b + height / 2, d),
                pt(a + width / 2, b + height / 2, d),
                pt(a + width / 2, b - height / 2, d),
            ],
            colour,
        )

    for sy in [-1, 1]:
        bar(0, sy * h * 0.431, 0.901 * w, 0.28, red_ink)
        bar(sy * w * 0.45, 0, 0.24, 0.86 * h, red_ink)
    for r in [0.297, 0.261, 0.188, 0.033, -0.103, -0.242, -0.294]:
        bar(0, r * h, w * 0.821, 0.116 if r < 0.29 else 0.29, rule if r < 0.29 else red_ink)
    for ix in [-0.24, 0.17, 0.25]:
        bar(w * ix, h * 0.233, 0.11, h * 0.083, rule)
    if middle:
        print_line("LOW FERRY", pt(0, 0.364 * h, 0.32), w * 0.51, 2.56, red_ink, font, silk, right, up)
        print_line("TELEGRAPH", pt(0, 0.279 * h, 0.32), w * 0.337, 1.23, red_ink, font, silk, right, up)
        for s in [-1, 1]:
            flash(pt(0.351 * w * s, 0.36 * h, 0.32), 3.8, red_ink, silk)
        for i in range(4):
            bar(-w * 0.349, 0.235 * h + i * 0.33, w * 0.089 - i * 0.44, 0.146, rule)
        # Save this frame for the ink mesh. No hidden duplicate of the message in the board.
        folds.append((pt, right, up))
    else:
        print_line("LOW FERRY", pt(0, 0.36 * h, 0.3), w * 0.51, 2.11, red_ink, font, silk, right, up)
        for s in (-1, 1):
            bar(s * 0.34 * w, 0.363 * h, 0.11 * w, 0.26, red_ink)
        # Ordinary traffic alongside the one wire that can disappear.
        dispatch = {
            80: ("Coach held", "until Friday.", "Keep bed.", "Glen"),
            43: ("Send lamp oil", "by first cart.", "Six tins.", "Depot"),
            -42: ("Well gone dry.", "Bring barrels", "when you come.", "Mother"),
            -79: ("Send no more", "freight south.", "Track washed out.", "Yard"),
        }[x]
        for row, (words, y) in enumerate(zip(dispatch, [0.096, -0.045, -0.18, -0.356])):
            width = min(w * 0.756, 1.55 * len(words))
            left = 0.38 * w - width if row == 3 else -0.37 * w + u(-0.4, 0.4)
            print_line(
                words,
                pt(left + width / 2, y * h, 0.324),
                width,
                u(2.66, 3.05),
                mul(hand, 2.42),
                script,
                silk,
                right,
                up,
            )
        # A worn cancellation ring.
        p = pt(-w * 0.302, -0.34 * h, 0.38)
        hoop(silk, p, 2.65, 0.17, red_ink, -Y, 18, 4)
        hoop(silk, p, 2.12, 0.105, red_ink, -Y, 18, 4)
        bar(-w * 0.302, -0.34 * h, 4.5, 0.64, red_ink, 0.34)
    pin = pt(u(-1.01, 1.1), h * 0.455, 0.4)
    lathe(Bz, pin, [(0, 0.52), (0.55, 1.27), (1.07, 1.29), (1.45, 0.81)], brass, 12, -Y)
    disc(P, pin - 1.55 * Y, 0.72, 0.31, oxblood if middle else Dark, 10, -Y)


sheet(80, 3, 34, 43, 4.7, (0.78, 0.68, 0.45))
sheet(43, -10, 33, 43, -3.95, (0.85, 0.765, 0.578))
sheet(0, -1, 45, 54, -0.95, (1, 0.958, 0.796), True)
sheet(-42, -7, 32, 41, 2.84, (0.777, 0.694, 0.483))
sheet(-79, 2, 34, 45, -6.41, (0.934, 0.815, 0.583))
finish()


start("OfficeInk", shop + board, "05   Spring correspondence")
pt, right, up = folds[0]
# Eleven words. She knows whose gun it is. The wire alone doesn't say.
for words, x, z, w, h in [
    ("Carrying his gun.", -2.18, 4.83, 30.8, 4.19),
    ("Still haven't fired it.", 0.22, -2.32, 34.43, 4.13),
    ("Did you get rain?", -2.34, -9.91, 29.9, 4.24),
    ("Wick Marrow", 6.06, -19.37, 21.35, 3.47),
]:
    print_line(words, pt(x, z, 0.385), w, h, hand, script, silk, right, up)
# The clerk's date and paid stamp are ink too. Even these leave no trace.
print_line("APR 18", pt(2.43, 12.27, 0.34), 9.52, 1.87, hand, script, silk, right, up)
p = pt(-12.34, -19.48, 0.3)
for r in (2.68, 3.21):
    hoop(silk, p, r, 0.134, red_ink, -Y, 22, 4)
print_line("PAID", p - 0.12 * Y, 4.3, 1.32, red_ink, script, silk, right, up)
finish()


# Loose sheets, distinct from the bound stacks in the closet.
def form_stack(pos, w, h, thick, tied=False, fresh=False):
    p = V(pos)
    c = (0.933, 0.822, 0.596)
    for k in range(4):
        box(
            silk,
            p + Z * ((k + 0.5) * thick / 4),
            (w + u(-0.41, 0.28), h + u(-0.37, 0.31), thick / 4),
            mul(c, u(0.82, 1)),
            min(0.08, thick / 19),
            rot(u(-2, 2)),
        )
    if tied:
        for s in [-1, 1]:
            box(J, p + Z * thick * 0.5 + X * w * 0.24 * s, (1.08, h + 0.41, thick + 0.39), saddle, 0.15)
        box(J, p + Z * thick * 0.5, (w + 0.43, 1.08, thick + 0.412), saddle, 0.15)
    if fresh:
        a = p + Z * (thick + 0.047)
        for i in range(7):
            box(silk, a + Y * h * (0.29 - 0.104 * i), (w * 0.836, 0.103, 0.029), red_ink if i == 0 else rule)
        for s in [-1, 1]:
            box(silk, a + X * w * 0.45 * s, (0.1, h * 0.88, 0.049), red_ink)
        print_line("LOW FERRY", a + 0.365 * h * Y, w * 0.58, h * 0.079, red_ink, font, silk, -X, Y)


start("OfficeForms", shop + V((-14, 17, 108.32)), "06   The key")
form_stack((0, 0, 0), 23, 31, 3.32, fresh=True)
finish()

# Fresh stationery appears at Wick's elbow only when he's back from the other side.
start("OfficeDraft", shop + V((119, 17, 108.05)), "06   The key")
form_stack((0, 0, 0), 24, 30, 0.21, fresh=True)
rod(W, (15.5, -10, 0.49), (13.9, 6, 0.49), 0.42, oxblood, 7)
rod(Bz, (13.9, 6, 0.49), (13.6, 9, 0.49), 0.45, brass, 7)
finish()

start("OfficeStock", shop, "04   The cupboard")
for z in (65, 118, 174):
    box(W, (270, 411, z - 2), (109, 45, 4), saddle, 0.41)
    for s in [-1, 1]:
        box(W, (270 + s * 51, 413, z - 6.5), (6, 40, 5), Dark, 0.44)
        beam(W, (270 + s * 49, 398, z - 7), (270 + s * 49, 434, z - 24), 3.4, 4.22, Oak, 0.25)
for x, y, z, n in [
    (242, 412, 65, 3),
    (278, 409, 65, 2),
    (297, 409, 118, 2),
    (246, 412, 174, 2),
    (287, 412, 174, 1),
]:
    for j in range(n):
        form_stack((x + u(-2, 2), y + u(-2, 2), z + j * 12.44), 31, 30, 12.13, True)
# A tin of lamp oil with a folded handle and a screw cap.
box(G, (242, 410, 132), (27, 24, 28), (0.79, 0.75, 0.59), 1.72)
for z in [119, 145.5]:
    box(Fe, (242, 410, z), (27.6, 24.65, 1.46), 0.65, 0.55)
disc(Bz, (234, 410, 147.33), 3.52, 4, brass, 14)
disc(Fe, (234, 410, 149.49), 3.86, 1.72, 0.51, 12)
tube(
    Fe,
    [(243, 402, 146), (243, 402, 151), (243, 405, 154), (243, 415, 154), (243, 418, 151), (243, 418, 146)],
    1,
    0.76,
    8,
)
box(silk, (242, 397.97, 132), (21, 0.21, 17.1), ivory, 0.07)
for z in [125, 139]:
    line(242, 397.84, z, 19, 0.51, red_ink)
print_line("LAMP", (242, 397.7, 134.62), 15.82, 3.6, red_ink)
print_line("OIL", (242, 397.7, 129.03), 11, 4.12, red_ink)
finish()


start("OfficeBeyond", shop, "04   The cupboard")
# The first two seams run into light at the very back, clear of the travel trigger.
for s in [-1, 1]:
    box(L, (270 + 54 * s, 367, 111), (3, 138, 220), (0.78, 0.891, 1))
    for y in (320, 357, 394):
        box(Vt, (270 + 52.32 * s, y, 111), (0.92, 1.6, 221), (0.46, 0.678, 0.74))
box(F, (270, 431, 110), (109, 4, 220), (0.85, 0.932, 1))
box(L, (270, 365, 218), (110, 137, 4), (0.78, 0.91, 1))
box(L, (270, 365, 0.45), (110, 135, 1.1), (0.69, 0.8, 0.83))
finish()

# The sender and receiver are screwed to a common board. This is read at hand distance.
start("OfficeKey", shop, "06   The key")
box(W, (32, 17, 109.24), (49, 34, 1.79), walnut, 0.54)
box(W, (32, 17, 110.19), (46.8, 32.47, 1.2), saddle, 0.36)
for x in (11, 53):
    for y in (3.43, 30.6):
        disc(Bz, (x, y, 110.95), 0.9, 0.43, 0.9, 9)
        box(Fe, (x, y, 111.196), (1.1, 0.21, 0.12), 0.4, 0, rot(u(-130, 27)))
# Key base, yoke, return spring, contacts and hand-adjustable stop screws.
box(Fe, (32, 18, 111.31), (12, 26, 1.28), 0.49, 0.41)
for s in [-1, 1]:
    x = 32 + 4.64 * s
    box(Bz, (x, 20.55, 113.86), (1.26, 4.5, 4.82), brass, 0.35)
    disc(Bz, (x, 20.55, 115.41), 2.19, 1.68, brass, 14, X)
    disc(Fe, (x + 1.04 * s, 20.55, 115.41), 1.07, 1.4, 0.73, 8, X)
    disc(Bz, (32 + 3.97 * s, 9, 114.76), 0.77, 6, brass, 9)
    disc(Bz, (32 + 3.97 * s, 9, 117.65), 1.16, 1.18, brass, 10)
box(Bz, (32, 9, 117.34), (9.3, 1.84, 1.23), brass, 0.26)
lathe(Bz, (32, 9, 116), [(0, 0.62), (2.9, 0.62), (3, 1.71), (4.04, 1.71)], brass, 12)
disc(G, (32, 26, 112.88), 1, 2.1, 0.91, 9)
tube(
    Bz,
    [(32 + 1.32 * sin(t * 0.67), 15 + 1.32 * cos(t * 0.67), 111.95 + t * 0.078) for t in range(38)],
    0.18,
    brass,
    5,
)
# The paired coils, armature, binding posts and a ceramic insulator on the sounder.
box(Fe, (18.6, 15, 111.41), (11.61, 20, 1.26), 0.47, 0.41)
for j in [10, 17]:
    disc(Bz, (18.6, j, 116), 3.36, 8.54, 0.82, 12)
    disc(Fe, (18.6, j, 116), 3.47, 7.24, 0.46, 12)
    for k in range(4):
        disc(M, (18.6, j, 113.41 + 1.68 * k), 3.56, 0.52, Rust, 12)
    disc(G, (18.6, j, 120.72), 1.72, 1.6, 1, 10)
for x in [14.8, 22.4]:
    box(Bz, (x, 22.58, 117.1), (1.64, 2.6, 11.78), brass, 0.27)
disc(Fe, (18.6, 22.58, 122), 0.84, 11, 0.69, 9, X)
box(Bz, (18.6, 14.86, 122), (2.22, 21.63, 1.16), brass, 0.22)
for x in [42, 49]:
    lathe(Bz, (x, 12, 110.81), [(0, 2.2), (1, 2.2), (2, 1.3), (5, 1.3), (5.5, 2.31), (7, 2.31)], brass, 12)
    disc(silk, (x, 12, 114.6), 1.67, 1.5, buff, 10)
    tube(
        Fe,
        [
            (x, 12, 114),
            (x + 4, 10, 114),
            (x + 5, 4, 111),
            (x + 4, 1, 109),
            (x, -4, 108.64),
            (x - 6, -3, 109),
            (x - 7, 4, 110.4),
            (x - 8, 9, 112.38),
        ],
        0.3,
        0.27,
        6,
    )
finish()

start("OfficeLever", shop + V((32, 20.55, 115.41)), "06   The key")
disc(Fe, (0, 0, 0), 1.24, 8.53, 0.87, 12, X)
box(Bz, (0, -0.16, 0), (2.61, 22.67, 1.18), brass, 0.18)
disc(G, (0, 5.45, -1.1), 0.81, 1.38, 0.8, 10)
lathe(
    "Black",
    (0, 10, 0.14),
    [(0, 1.55), (0.66, 3.57), (1.18, 3.52), (1.65, 2.3), (2.6, 2.55), (3.37, 3.7), (4.19, 3.68), (4.6, 2.83)],
    0.57,
    20,
)
finish()

# Secondary work, concentrated around the ends so the silhouettes at the key stay clear.
start("OfficePost", shop, "03   Station fittings")
# A sloped writing rest, ledger, date stamp, pen and inkwell.
box(W, (-149, 9, 109.7), (69, 40, 3.41), walnut, 0.49)
box(C, (-149, 9, 111.64), (62, 35, 0.98), (0.39, 0.195, 0.109), 0.27)
for x in (-159, -138):
    box(silk, (x, 10, 113.1), (20.6, 31, 2.79), buff, 0.3)
    for j in range(12):
        box(silk, (x, -2 + j * 2.17, 114.58), (18.25, 0.119, 0.15), rule)
    for k in range(2):
        box(silk, (x + 6 * k - 5, 10, 114.73), (0.19, 28, 0.14), red_ink)
box(W, (-148.4, 10, 113.7), (0.59, 31, 2.22), saddle, 0.16)
rod(W, (-161, 1, 115.38), (-153, 14, 115.38), 0.54, oxblood, 8)
rod(Bz, (-153, 14, 115.38), (-151, 17, 115.38), 0.57, brass, 8)
for x, y in [(-108, 5), (-76, 21)]:
    lathe(Fe, (x, y, 108), [(0, 5.2), (5.6, 5.2), (7.9, 3.67), (10.3, 3.57)], 0.39, 8)
    disc(Bz, (x, y, 118), 3.98, 1.87, brass, 10)
    disc("Black", (x, y, 119), 3.06, 0.48, 0.32, 12)
    for j in [1, -1]:
        rod(W, (x, y, 118.4), (x + 5 * j, y + u(-6, 2), u(131, 137)), 0.57, saddle, 7)
box(Fe, (-85, 9, 109.2), (11, 7, 2.3), 0.42, 0.21)
lathe(W, (-85, 9, 110), [(0, 3.07), (1.9, 2.9), (7.11, 1.42), (10, 3.22), (12, 3), (13, 1.92)], saddle, 14)
# Scales for parcel post, with pans and a graduated dial.
box(W, (-287, 11, 109.21), (56, 33, 2.33), walnut, 0.45)
lathe(Fe, (-287, 11, 110.18), [(0, 13), (4, 12), (5, 9), (7, 7), (19, 6), (22, 10)], 0.36, 16)
disc(Fe, (-287, 3, 131), 14, 8, 0.47, 28, -Y, 0.56)
disc(Bz, (-287, -1, 131), 13, 2, brass, 28, -Y)
disc(silk, (-287, -2, 131), 11.6, 1, ivory, 28, -Y)
for j in range(25):
    m = rot(j * 12 - 144, "Y")
    box(Fe, V((-287, -2.54, 131)) + m @ Z * 9.89, (0.51, 0.23, 2.1 if j % 3 == 0 else 1), 0.26, 0, m)
box(Fe, (-287, -2.8, 134), (0.87, 0.8, 11.15), 0.19, 0.18, rot(5, "Y"))
disc(Bz, (-287, -3.1, 131), 1.53, 1.94, 0.86, 12, -Y)
disc(Bz, (-287, 11, 141), 2.27, 10, brass)
lathe(Bz, (-287, 11, 145), [(0, 4), (1, 11), (5, 19), (6, 19), (6, 18.5), (2, 11.34), (1, 4)], brass, 24)
for x in [-329, -321]:
    lathe(Fe, (x, 21, 108), [(0, 3.56), (6, 3.56), (7.3, 1.54), (9, 1.54), (10, 2.28)], 0.56, 10)
for j in range(3):
    form_stack((-202 + 1.28 * j, 10 + 2 * j, 108 + j * 5.4), 24, 31, 5, True)
# On the wall opposite the board, a few posted notices with a rack of blank envelopes.
for s in (-1, 1):
    p = V((368, -122, 167))
    box(W, p + Z * s * 61, (8, 147, 7.6), walnut, 0.38)
    box(W, p + Y * s * 69, (8, 9, 116), walnut, 0.39)
box(P, p + 2 * X, (4, 131, 118), malachite, 0.49)
print_line("OUTGOING", p - 3.12 * X + Z * 39, 94, 12, ivory, font, K, Y, Z)
for j in range(4):
    for s in [-1, 1]:
        pos = p + Y * s * 30 + Z * (16 - j * 17)
        box(W, pos - 6 * X, (14, 54, 14), saddle, 0.54)
        box(Bz, pos - 13 * X, (1.37, 19, 8.27), brass, 0.26)
        box(silk, pos - 13.72 * X, (0.19, 15, 5), buff)
        if j % 3 or s == 1:
            box(silk, pos - 3 * X + Z * 9.55, (1, 32, 7.7), ivory, 0.14, rot(u(-4, 4), "X"))
finish()

# Rolled gun belt in the third drum. Local X points up the machine, +Z out of the glass.
start("OfficeBelt", (0, 0, 0), "08   In the drum")
leather = (0.385, 0.151, 0.066)
hide = (0.22, 0.074, 0.044)


# A slack outer loop recedes behind the front strap. No gun and no spare brass.
def strap(t, across=0, lift=0):
    a = radians(t)
    return V(
        (
            (12 + lift) * cos(a) + across * 0.44 - 1,
            (15 + lift) * sin(a),
            9.45 + across * 0.9 - 0.75 * cos(a * 2.0),
        )
    )


for t in range(0, 360, 9):
    for side in (1, -1):
        quad(
            W,
            [
                strap(t, -3.12, 0.36 * side),
                strap(t + 9, -3.12, 0.36 * side),
                strap(t + 9, 3.12, 0.36 * side),
                strap(t, 3.12, 0.36 * side),
            ],
            leather,
            side < 0,
        )
        quad(
            W,
            [
                strap(t, 3.12 * side, -0.36),
                strap(t, 3.12 * side, 0.36),
                strap(t + 9, 3.12 * side, 0.36),
                strap(t + 9, 3.12 * side, -0.36),
            ],
            hide,
            side > 0,
        )
    for side in [-1, 1]:
        rod(J, strap(t, 2.69 * side, 0.39), strap(t + 6.5, 2.69 * side, 0.39), 0.102, Cedar, 4)
# Folded tongue, keeper, buckle and brass eyelets. Leave daylight through the loops.
for k in range(2):
    box(W, (-6.8, 0.7, 12.54 + k * 0.49), (6.2, 25.5 - k * 2, 0.83), leather, 0.3)
for i in range(8):
    for s in [-1, 1]:
        box(J, (-6.8 + s * 2.68, -10.4 + 3.11 * i, 13.509), (0.12, 2.14, 0.11), Cedar)
for y in (-9, -6, -3, 0):
    disc(Fe, (-6.75, y, 13.58), 0.41, 0.22, 0.129, 9)
    hoop(Bz, (-6.75, y, 13.67), 0.45, 0.12, 0.71, Z, 9, 4)
tube(
    Bz,
    [
        (-11, 3.8, 13.8),
        (-11, 8.6, 13.8),
        (-10, 9.6, 13.8),
        (-3.7, 9.6, 13.8),
        (-2.6, 8.6, 13.8),
        (-2.6, 2.2, 13.8),
        (-3.7, 1.2, 13.8),
        (-9.98, 1.2, 13.8),
        (-11, 2.3, 13.8),
    ],
    0.69,
    brass,
    8,
    True,
)
rod(Bz, (-6.75, 9.8, 13.7), (-6.75, 0.77, 14.59), 0.37, brass, 8)
box(W, (-6.8, -1.41, 13.7), (6.65, 1.65, 1.14), hide, 0.28)
for i in range(7):
    y = -7.1 + 2.47 * i
    box(W, (5.6, y, 11.8), (6.7, 2.43, 1), leather, 0.11)
    # Rolled and stitched leather tabs, open at both ends.
    lathe(W, (4.13, y, 13.14), [(0, 1.15), (3.87, 1.12), (3.87, 0.78), (0, 0.79)], saddle, 9, X, True, False)
    disc(Bz, (3.04, y, 12.46), 0.38, 0.25, brass, 8)
box(W, (1.9, -0.32, 11.44), (3.25, 22, 1.43), leather, 0.22)
finish()
