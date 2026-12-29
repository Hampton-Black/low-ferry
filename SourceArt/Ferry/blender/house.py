# False front and cabin. Only the leaves are closed for a fight.
enamel = (0.315, 0.464, 0.439)
cream = (0.985, 0.887, 0.661)
lampTint = (1, 0.512, 0.18)


def sash(x, y, z, w, h, col, glow, light=Vt):
    # Recessed sash with heavier lower light, dust-darkened edges and a projecting sill.
    box(W, (x, y, z), (8, w + 19, h + 19), Dark, 1.2)
    for s in [-1, 1]:
        box(W, (x - 5, y + s * (w * 0.5 + 4), z), (8, 9, h + 13), cream, 0.61)
        box(W, (x - 6, y, z + s * (h * 0.5 + 5)), (13, w + 24, 9), cream, 0.81)
    box(W, (x - 4.3, y, z), (1, w, h), (0.135, 0.123, 0.113))
    box(
        light,
        (x - 5.11, y, z),
        (1.2, w - 7, h - 7),
        lambda p: mul(glow, clamp(1.4 - abs(p.z - z) / h * 1.38) * clamp(1.38 - abs(p.y - y) / w * 1.12)),
    )
    # Soft amber and dark panes suggest an interior without competing with the breakable lamp.
    for i in range(4):
        bw = (w - 9) / 4
        k = y + (i - 1.5) * bw
        for j in range(2):
            bh = (h - 10) / 2
            shade = mul(glow, u(0.61, 1.18) * (1 if j == 0 else 0.86))
            box(
                light,
                (x - 5.84, k, z + (j - 0.5) * bh),
                (0.35, bw - 2, bh - 1),
                lambda p: mul(shade, clamp(1 - abs(p.z - z) / h * 0.96)),
            )
    for sy in [-1, 0, 1]:
        box(W, (x - 7, y + sy * (w - 10) / 4, z), (4, 3 if sy else 5, h), col, 0.3)
    box(W, (x - 7.1, y, z), (4, w, 5), col, 0.3)
    for d in [-1, 1]:
        box(W, (x - 6.5, y + d * (w * 0.5 - 2), z), (4, 4, h), col, 0.4)
    box(W, (x - 9, y, z - h * 0.5 - 8), (24, w + 32, 7), col, 0.72)
    box(P, (x - 9, y, z + h * 0.5 + 12), (23, w + 43, 9), col, 0.71)
    for i in range(4):
        box(W, (x - 9, y, z + h * 0.5 - 6 - i * 7), (4.5, w, 2.4), Oak, 0.25)


def wall_light(y):
    box(Fe, (-15, y, 187), (7, 15, 39), 0.5, 1.0)
    rod(M, (-15, y, 205), (-43, y, 205), 2, 0.61)
    rod(M, (-40, y, 205), (-40, y, 192), 2, 0.62)
    lathe(Fe, (-40, y, 189), [(-1, 16), (1, 16), (10, 6), (11, 3)], 0.69, 16)
    lathe(L, (-40, y, 169), [(-6, 6), (0, 9), (20, 8)], lampTint, 12)
    for j in range(4):
        a = pi * j / 2 + 0.785
        rod(
            Fe,
            (-40 + cos(a) * 9, y + sin(a) * 9, 163),
            (-40 + cos(a) * 10, y + sin(a) * 10, 191),
            0.85,
            0.48,
            5,
        )
    disc(Fe, (-40, y, 162), 10, 5, 0.58, 12)


start("Parlour", (5600, 0, 100), "05   Saloon")
# Board cladding on wall and jamb. It never crosses the 160 by 230 cm opening.
for s in [-1, 1]:
    box("Black", (20, 440 * s, 199), (34, 719, 398), 0.54)
    for k in range(20):
        z = 10 + 20 * k
        for l in range(2):
            col = mul(enamel if k > 4 else Dark, u(0.8, 1.12))
            if k == 5:
                col = Red
            box(P if k % 4 == 3 else W, (0.2, s * (260 + 360 * l), z), (5.1, 359.8, 19.66), col, 0.42)
    for y in [90, 425, 788]:
        box(W, (-3, s * y, 187), (16, 17, 373), mul(Oak, 0.96), 1.32)
        for z in (20, 109, 285):
            box(M, (-3, s * y, z), (18.5, 18.72, 12), 0.79, 0.8)
            bolt((-12.1, s * y, z), X, 2.1, Bone)
        for dx in [0, 1]:
            box(W, (-10 - dx * 1.72, s * y, 210), (4.2, 9 - dx * 3, 142), cream, 0.4)
        for z in [298, 312, 326]:
            box(W, (-10, s * y, z), (8, 23 + (z - 298) * 0.6, 13), Cedar, 0.61)
    for z in [17, 104, 330, 363]:
        box(W, (-6, s * 440, z), (9, 716, 13 if z == 17 else 7), cream if z != 17 else Dark, 0.74)
    sash(-4, 277 * s, 184, 154, 149, Oak, (0.83, 0.453, 0.171))
    wall_light(s * 136)
    # Recessed jamb and a cross-cut trestle bracket below the eaves.
    box(W, (17, 88 * s, 115), (55, 16, 230), Cedar, 0.82)
    box(W, (-9, 89 * s, 115), (12, 16, 230), Oak, 0.71)
    box(W, (-17, 94 * s, 119), (7, 14, 225), mul(Red, 0.8), 0.81)
    box(M, (-19, 94 * s, 29), (9, 15, 49), 0.71, 0.6)
    for z in (183, 62):
        bolt((-21, s * 94, z), X, 1.98, 0.68)
    for y in [253, 426, 773]:
        beam(W, (-4, y * s, 287), (-88, y * s, 373), 14, 13, Oak, 1.0)
        box(W, (-38, s * y, 378), (143, 15, 19), Cedar, 1.12)
        for z in [305, 347]:
            bolt((271 - z, s * y - 7, z), Y, 2.47)
    # Butt the inside rails against the casing. Its inside face and the first two
    # rails used to be coplanar for a full 16 cm on both sides of the opening.
    for z in (25, 90, 254, 339):
        edge = 96.12 if z < 230 else 93.5
        box(W, (39, s * (800 + edge) / 2, z), (10, 800 - edge, 16), Dark, 0.71)
    for k in range(24):
        box(W, (38, 106 * s + 29 * s * k, 194), (5.2, 28.6, 388), mul(Oak, u(0.8, 1.14)), 0.45)
sash(-4, -604, 184, 159, 149, Oak, (0.328, 0.213, 0.107))
# The bow of the wheelhouse overlaps the east end of this wall.
box(W, (20, 0, 315), (40, 160, 170), Dark, 1.5)
box(W, (18, 0, 235), (64, 203, 11), Oak, 0.76)
for k in range(7):
    box(W, (41, 0, 244 + 22 * k), (5, 184, 21.65), mul(Oak, u(0.74, 1)), 0.72)
# Painted sign in a dark red double frame. Stars are cast ornaments, no text actors.
box(W, (-18, 0, 308), (18, 460, 114), Dark, 2)
for i in range(6):
    box(W, (-28.2, 0, 261 + 18.7 * i), (7, 452, 18.52), mul((0.477, 0.104, 0.048), u(0.81, 1.06)), 0.22)
for s in (-1, 1):
    box(W, (-30, s * 228, 308), (16, 12, 120), Oak, 0.8)
    box(W, (-30, 0, 308 + s * 57), (16, 475, 9), Cedar, 0.7)
    box(K, (-32.2, 0, 308 + s * 47), (0.68, 438, 2.8), cream)
    box(K, (-32.2, 216 * s, 308), (0.72, 2.4, 95), cream)
    star((-32.42, s * 187, 309), 21, cream)
    for dy in [-1, 1]:
        bolt((-38.2, 228 * s, 308 + dy * 43), X, 2.7, 0.75, Bz)
letters("SALOON", (-32.7, 0, 311), 319, 57, cream)
# Staggered cedar shiplap outside the existing room, with open side windows.
for s in (-1, 1):
    for k in range(20):
        z = 10 + k * 20
        for a, b in [(39, 440), (600, 1040)] if 100 <= z <= 210 else [(39, 490), (490, 1040)]:
            box(W, ((a + b) * 0.5, s * 800, z), (b - a - 0.32, 6, 19.78), mul(enamel, u(0.7, 1.17)), 0.42)
    for y in [775, 804]:
        for z in (95, 214):
            box(W, (520, s * y, z), (194, 10, 10), Cedar, 0.73)
        for dx in [-1, 1]:
            box(W, (520 + 84 * dx, s * y, 155), (8, 9, 117), Cedar, 0.58)
    for z in [26, 86, 248, 350]:
        box(W, (527, 772 * s, z), (971, 11, 15), Dark, 0.8)
    for k in range(6):
        box(W, (72 + 180 * k, s * 789, 193), (24, 42, 386), Oak, 1.25)
    for k in range(40):
        z = k * 10 + 5
        box(W, (1014, s * 389, z), (6, 777.9, 9.84), mul(Oak, u(0.76, 1.21)), 0.21)
    for y in (50, 290, 555, 756):
        box(W, (1002, s * y, 186), (26, 20, 372), Dark, 1.0)
    for z in (25, 223, 351):
        box(W, (1005, s * 392, z), (18, 776, 22), Dark, 1.0)
    for k in range(4):
        y = s * (91 + k * 202)
        for x in range(140, 995, 192):
            beam(W, (x, y - 78, 387), (x, y + 80, 387), 13, 16, Oak, 0.4)
for i in range(75):
    y = (i - 37) * (1598 / 75.0)
    for j in range(2):
        split = 428 + (i % 3) * 91
        a, b = (0, split) if not j else (split, 1040)
        box(W, ((a + b) * 0.5, y, -2.38), (b - a - 0.4, 1598 / 75.0 - 0.29, 4.96), mul(Oak, u(0.85, 1.28)), 0.2)
# Caulk behind the shiplap, leaving both of the side openings clear.
box("Black", (1027, 0, 199), (21, 1600, 399), 0.85, 0.45)
box(W, (1009, 0, 191), (19, 23, 385), Cedar, 0.82)
for s in (-1, 1):
    for x, dx in [(238, 402), (821, 444)]:
        box(W, (x, s * 787, 199), (dx, 23, 399), Dark, 0.66)
    for z, dz in [(50, 100), (305, 190)]:
        box(W, (520, s * 787, z), (164, 23, dz), Dark, 0.59)
    for x in range(64, 995, 29):
        for z0, z1 in [(0, 97), (215, 390)] if 420 < x < 615 else [(0, 390)]:
            box(W, (x, s * 777, 0.5 * (z0 + z1)), (28.69, 5, z1 - z0 - 0.34), mul(enamel, u(0.47, 0.82)), 0.31)
# Tall room, clay-red roof, upper observation deck and ventilated clerestory.
box(W, (480, 0, 406), (1192, 1692, 22), Dark, 2)
for i in range(16):
    box(W, (-84 + i * 73, 0, 390), (12, 1655, 17), Oak, 0.84)
for x in [-116, 1076]:
    for z, sz, color in [(392, 18, Red), (408, 14, cream), (417, 6, Dark)]:
        box(W, (x, 0, z), (18, 1725, sz), color, 1.35)
for s in [-1, 1]:
    box(W, (482, 849 * s, 398), (1204, 13, 24), Red, 1.42)
    box(M, (482, 846 * s, 416), (1215, 18, 12), 0.61, 1.0)
    for k in range(16):
        box(M, (-109 + 74 * k, s * 426, 417), (73.3, 851, 4), mul(Rust, u(0.65, 0.99)))
        box(M, (-72 + 74 * k, s * 426, 420), (2, 851, 6), 0.71)
    for y in [720, 368]:
        box(W, (478, y * s, 422), (1170, 21, 7), Oak, 0.6)
# Upper guardrail. Narrow dark iron against the sky frames the timber mass.
for a, b, q in [
    ((-77, -783, 421), (-77, 783, 421), 20),
    ((-77, -783, 421), (1047, -783, 421), 14),
    ((-77, 783, 421), (1047, 783, 421), 14),
    ((1047, -783, 421), (1047, 783, 421), 20),
]:
    for z in (38, 79):
        rod(M, V(a) + Z * z, V(b) + Z * z, 2.52, 0.49, 7)
    for i in range(q):
        p = V(a).lerp(V(b), i / q)
        rod(M, p, p + Z * 80, 3, 0.64, 7)
        disc(M, p + Z * 77, 4.5, 6, 0.94, 8)
box(W, (476, 0, 498), (675, 645, 155), Teal, 2.0)
for y in (-320, 320):
    for i in range(7):
        x = 192 + 95 * i
        box(W, (x, y, 510), (86, 9, 101), Dark, 0.9)
        box(Vt, (x, y * 1.02, 510), (72, 5, 83), mul(lampTint, u(0.2, 0.63)))
        box(W, (x, y * 1.035, 522), (78, 6, 6), Oak)
for i in range(8):
    y = (i - 3.5) * 78
    box(Fe, (135, y, 507), (10, 71, 107), 0.54, 1.0)
    box(Vt, (129, y, 510), (3, 62, 88), mul(lampTint, u(0.46, 0.9)))
    box(W, (125, y, 510), (7, 3, 93), Dark)
    box(W, (125, y, 530), (7, 65, 4), Dark)
for z in [435, 563, 580]:
    box(W, (479, 0, z), (716, 716, 12), cream if z == 563 else Oak, 1)
box(M, (479, 0, 592), (771, 765, 13), mul(Rust, 0.83), 1.2)
for y in [-374, 374]:
    box(W, (479, y, 581), (782, 13, 18), Red, 1.0)
box(W, (94, 0, 606), (26, 628, 95), Dark, 1.0)
for i in [-1, 1]:
    box(W, (78, 0, 606 + 41 * i), (14, 642, 8), Cedar, 0.8)
    box(W, (77, 308 * i, 606), (16, 10, 92), Cedar, 0.8)
    star((79, 265 * i, 604), 29, cream)
letters("LOW FERRY", (79, 0, 605), 439, 63, cream)
for y in [-373, 373]:
    rod(M, (180, y, 589), (180, y, 686), 2, 0.95, 8)
    lathe(Fe, (180, y, 661), [(0, 5), (13, 8), (21, 10), (24, 7)], 0.61, 10)
    disc(Vt, (180, y, 690), 7, 12, lampTint, 10)
# Tall fluted twin funnels, stayed to the roof. The collision cylinders remain at their feet.
for s in [-1, 1]:
    y = 150 * s
    lathe(
        M,
        (1150, y, -2),
        [
            (0, 41),
            (40, 39),
            (558, 36),
            (616, 35),
            (619, 48),
            (639, 48),
            (642, 43),
            (895, 43),
            (907, 57),
            (931, 57),
            (934, 52),
            (933, 41),
            (845, 39),
        ],
        (0.41, 0.42, 0.446),
        24,
        cap=False,
    )
    for z in (90, 178, 267, 356, 445, 534, 665, 825, 886):
        disc(Fe, (1150, y, z), 45.8 if z > 606 else 41, 7, 0.56, 20)
    disc(M, (1150, y, 793), 43.7, 53, Red, 24)
    for j in range(12):
        a = j * pi / 6
        p = V((1150 + cos(a) * 49, y + sin(a) * 49, 934))
        beam(M, p, p + Z * 31, 9, 7, 0.52)
    for x in [68, 926]:
        sag(M, (1150, y, 872), (x, 721 * s, 422), 13, 1.12, 0.48)
    sag(M, (1150, y, 742), (1150, 765 * s, 19), 15, 1.03, 0.54)
finish()
start("Doors", (5620, 0, 215), "06   Moving pieces")
for s in [-1, 1]:
    box(W, (0, 40 * s, 0), (35, 79.68, 229), Oak, 1.1)
    for i in range(6):
        box(W, (-17.8, s * (6.75 + i * 13.25), 0), (4.4, 13.14, 227), mul(Teal, u(0.71, 1.05)), 0.53)
    for y in (6, 73):
        box(W, (-21, s * y, 0), (3.8, 12, 227), Cedar, 0.53)
    for z in [-104, -15, 89, 107]:
        box(W, (-22, s * 40, z), (4.2, 55, 11.36), Cedar, 0.52)
    box("Black", (-21, s * 40, 37), (4, 55, 83), 0.53, 0.7)
    box(Vt, (-23.33, s * 40, 37), (1.4, 45, 71), mul(lampTint, 0.47))
    for z in [20, 54]:
        box(W, (-25, s * 40, z), (2.2, 53, 3.66), Oak)
    box(W, (-25, s * 40, 37), (2.2, 3.82, 79), Oak)
    disc(Fe, (-24, s * 12, -8), 6, 5, 0.61, 12, X)
    disc(Bz, (-28, s * 12, -8), 4, 6, 0.83, 12, X)
    for z in [78, -90]:
        box(Fe, (-23, s * 63, z), (4, 30, 9), 0.69, 0.71)
        for v in [56, 70]:
            bolt((-25, s * v, z), X, 1.49)
finish()
start("PilotHouse", (5420, 620, 250), "05   Saloon")
box("Black", O, (291, 291, 297), 0.76)
for i in range(15):
    k = mul(Teal if i > 3 else Dark, u(0.7, 1.1))
    for s in [-1, 1]:
        box(W, (0, 147 * s, i * 20 - 140), (294, 6, 19.6), k, 0.58)
        box(P if i in (1, 3, 9) else W, (147 * s, 0, i * 20 - 140), (6, 299, 19.6), k, 0.55)
for a in (-1, 1):
    for b in (-1, 1):
        box(W, (146 * a, 146 * b, 0), (11, 11, 301), cream, 0.68)
sash(-151, 0, 50, 209, 106, Dark, (0.33, 0.269, 0.171))
for i in [-1, 0, 1]:
    x = i * 89
    box(W, (x, -152, 48), (81, 9, 110), Oak, 0.8)
    box(Vt, (x, -157, 48), (69, 3, 99), (0.253, 0.227, 0.151))
    box(W, (x, -160, 58), (72, 4, 6), Dark)
    box(W, (x, -160, 47), (4, 4, 98), Dark)
    if i == 0:
        hoop(W, (x, -165, 15), 45, 3.63, Dark, axis=Y, n=24)
        for k in range(8):
            a = k * pi / 4
            rod(W, (x, -165, 15), (x + cos(a) * 55, -165, 15 + sin(a) * 55), 2.3, Dark, 7)
        disc(Bz, (x, -167, 15), 10, 9, 0.67, 12, Y)
for z in [-125, -30, 127]:
    box(W, (0, -151, z), (299, 13, 12), Cedar, 0.84)
    box(W, (-152, 0, z), (11, 301, 12), Cedar, 0.81)
box(W, (-153, 0, -72), (12, 232, 42), Dark, 0.8)
letters("PILOT", (-160, 0, -71), 144, 25, Bone)
for j in [-1, 1]:
    star((-160, j * 89, -71), 11.1)
box(W, (0, 0, 147), (340, 338, 12), Oak, 1.08)
box(M, (0, 0, 155), (352, 347, 9), Rust, 0.89)
for i in range(10):
    box(Fe, (-164 + 36 * i, 0, 160), (2, 343, 4), 0.48)
lathe(Fe, (0, 70, 158), [(0, 36), (6, 36), (8, 18), (24, 18), (26, 37), (30, 39), (40, 11)], 0.68)
finish()
