# The last crossing. Coordinates in the bar frame, +Y along the counter.
R.seed(44273)
start("Backbar", (6280, 0, 100), "05   Saloon")
walnut = (0.40, 0.215, 0.152)
lacquer = (0.284, 0.105, 0.075)
green = (0.115, 0.279, 0.217)
gold = (0.91, 0.68, 0.41)
paper = (0.88, 0.78, 0.61)
tin = (0.647, 0.61, 0.54)
# A turned gallery with a pair of ventilated cupboards, capped with brass finials.
for i in range(24):
    y = -334.6 + 29.1 * i
    box(W, (105, y, 225), (5, 28.9, 84), mul(walnut, u(0.68, 1.31)), 0.52)
for z, depth, h, shade in [
    (190, 25, 9, Dark),
    (196, 26, 3, Cedar),
    (259, 24, 6, Cedar),
    (266, 30, 8, Dark),
    (271, 34, 4, walnut),
]:
    box(W, (96, 0, z), (depth, 714, h), shade, 0.89)
for y in [-344, -204, -100, 100, 204, 344]:
    lathe(
        W,
        (88, y, 193),
        [(0, 8), (6, 8), (8, 6), (11, 5), (15, 5.6), (52, 4), (54, 7), (56, 5), (60, 7.4), (65, 7.7)],
        walnut,
        12,
    )
    for z in [202, 244, 253]:
        disc(Bz, (88, y, z), 6.3, 1.1, 0.64, 12)
    lathe(W, (92, y, 273), [(0, 6), (4, 6), (6, 3), (10, 4.9), (14, 3), (17, 0.53)], Cedar, 12)
for side in [-1, 1]:
    for k in range(2):
        y = side * (241 + k * 66)
        box(W, (96, y, 227), (5, 63, 58), Dark, 0.7)
        for j in range(8):
            box(P, (92, y, 205 + j * 6.1), (6, 52, 5.52), mul(green, u(0.67, 1.1)), 0.6, rot(21, "Y"))
        for q in [-1, 1]:
            box(W, (91.8, y + 28 * q, 227), (7, 5.8, 58), walnut, 0.5)
        disc(Bz, (86, y + side * (23 if k == 0 else -23), 225), 2.5, 4, 0.74, 12, X)
    for k in range(3):
        x = 95
        y = side * (122 + k * 25)
        h = u(31, 44)
        lathe(C, (x, y, 198), [(0, 7.8), (2, 9.8), (h - 8, 9.2), (h - 3, 5), (h, 5)], mul(Bone, 0.81), 10)
        disc(Fe, (x, y, 199 + h), 5.3, 2.7, 0.544, 10)
        disc(Fe, (x, y, 206), 10, 3.8, green, 10)
    for x, y in [(88, 340 * side), (89, 203 * side), (89, 68 * side)]:
        for z in [95, 185]:
            box(Bz, (x, y, z), (6, 10, 6), 0.63, 0.45)
# Painted maker's mark and river insignia.
box(W, (95, 0, 226), (11, 192, 62), Dark, 1.2)
box(P, (88, 0, 226), (5, 185, 55), green, 0.8)
for s in [-1, 1]:
    box(K, (85.18, 0, 226 + s * 23.27), (0.46, 178, 1.35), gold)
    box(K, (85.18, s * 88, 226), (0.46, 1.43, 45), gold)
    star((84.8, 76 * s, 225), 6.3, gold)
letters("LOW FERRY", (84.76, 0, 227), 127, 20, gold)
# Gilded trim and the worn rail along the customers' side.
for z in (12, 87, 100):
    rod(Bz, (-36.25, -349, z), (-36.25, 349, z), 0.72, 0.48, 6)
for j in range(9):
    y = (j - 4) * 85
    for z in (24, 76):
        disc(Bz, (-36.1, y, z), 2.95, 1.6, 0.64, 9, X)
    for dy in [-2.25, 0, 2.25]:
        box(W, (-35.9, y + dy, 50), (0.96, 1.18, 41), walnut, 0.38)
# Cabinet for the Captain's photograph. The paper is a separate, truly 3:2 surface.
box(W, (98.2, 380, 150), (5, 67, 47), Dark, 0.84)
box(G, (95.5, 380, 150), (1.99, 60, 41), tin, 0.41)
for s in [-1, 1]:
    for x, w, h, thick, mat, tint in [
        (94, 58.9, 40.5, 3.5, G, tin),
        (92.9, 54, 36.86, 1.6, Bz, 0.83),
        (93.1, 52.2, 35.1, 0.7, Fe, 0.66),
    ]:
        box(mat, (x, 380 + s * w / 2, 150), (1.67, thick, h + thick), tint, 0.22)
        box(mat, (x, 380, 150 + s * h / 2), (1.67, w - thick, thick), tint, 0.22)
    for v in [-1, 1]:
        bolt((92.1, 380 + s * 29.4, 150 + v * 20), X, 1.32, 0.62, Bz)
    box(Bz, (92.1, 380 + s * 32, 150), (1.6, 1.32, 45), 0.55, 0.25)
    rod(Fe, (99, 380, 182), (97, 380 + s * 24, 172), 0.58, 0.42, 6)
bolt((98, 380, 182), X, 1.52, 0.71, G)


# Oil lantern at the far end of the counter, a slate and a tin cup for the boy.
def wick(x, y, z):
    lathe(Bz, (x, y, z), [(0, 6.2), (1, 7.3), (3, 5), (6, 7), (10, 5), (12, 3.5)], 0.62, 16)
    lathe(
        L,
        (x, y, z + 12),
        [(0, 3.4), (5, 4.6), (10, 4), (14, 2.22), (20, 2.51)],
        (0.71, 0.29, 0.047),
        16,
        cap=False,
    )
    for r, h in [(4.12, 11.8), (2.9, 32.4)]:
        disc(Fe, (x, y, z + h), r, 1.1, 0.82, 12)
    lathe(F, (x, y, z + 12.8), [(0, 1.5), (3, 2), (8, 0.5)], lampTint, 7)
    for q in [-1, 1]:
        tube(
            Fe,
            [
                (x, y + 5 * q, z + 6),
                (x, y + 6.3 * q, z + 10),
                (x, y + 6.3 * q, z + 27),
                (x, y + 3 * q, z + 32),
            ],
            0.47,
            0.83,
            6,
        )


wick(7, 308, 108.22)
wick(6, -228, 108.22)
box(W, (-5, -319, 108.92), (21, 29.6, 1.36), Cedar, 0.37, rot(-5))
box("Black", (-5, -319, 109.61), (17.2, 26, 0.19), 0.84, 0.05, rot(-5))
rod(C, (-10, -321, 110.27), (-11.6, -312, 110.27), 0.57, Bone, 7)
for x, y in [(16, -342), (-11, 267)]:
    lathe(
        G,
        (x, y, 108.23),
        [(0, 3.75), (1, 4), (9.7, 4.3), (10, 4.5), (10.3, 4.3), (10, 3.96), (1, 3.6)],
        0.78,
        13,
    )
    hoop(Fe, (x, y, 118.46), 4.31, 0.27, 0.92, n=16)
    hoop(Fe, (x + 5, y, 113.4), 2.77, 0.52, 0.81, axis=Y, n=12)
# Key hooks and paper tags. No name is permanently baked onto the book.
for i in range(7):
    y = -257 + i * 14
    box(W, (85, y, 158), (7, 13.89, 36), walnut, 0.58)
    bolt((80.6, y, 168), X, 1.7, 0.76, Bz)
    if i in (0, 2, 3, 6):
        hoop(Bz, (80.3, y, 165), 3.37, 0.47, 0.66, axis=X, n=11)
        rod(Bz, (80.3, y, 162), (80.3, y + 0.92, 151), 0.71, 0.62, 7)
        box(Bz, (80.3, y + 1.87, 153), (1.72, 3.7, 2.42), 0.82)
        box(C, (79.46, y - 2, 156), (1.39, 4.6, 9), paper, 0.25)
# Hand bound ledger with ruled paper and a writing ribbon.
for side in [-1, 1]:
    for j in range(5):
        box(
            "Foolscap",
            (0, 170 + 9.61 * side, 109.61 + j * 0.49),
            (26.33 - j * 0.12, 18.92 - j * 0.11, 0.48),
            mul(paper, 0.7 + j * 0.074),
            0.18,
        )
    for i in range(11):
        box(
            "Foolscap",
            (8.4 - i * 1.72, 170 + side * 9.6, 111.836),
            (0.037, 16.7, 0.042),
            (0.27, 0.303, 0.343),
        )
    box("Foolscap", (0, 170 + side * 2.52, 111.85), (22.7, 0.052, 0.04), (0.41, 0.13, 0.12))
    box("Foolscap", (9.85, 170 + side * 9.6, 111.85), (0.12, 16.7, 0.04), (0.28, 0.16, 0.13))
box(C, (-2.51, 170, 111.57), (30.79, 1.02, 0.76), Red, 0.13)
# Small lettering becomes real geometry. Each line can disappear with its mesh.
script = bpy.data.fonts.load(str(D / "raw/fonts/Kalam-Regular.ttf"))


def write(words, x, y, width, height=0.95, shade=0.58):
    cr = bpy.data.curves.new("Ledger line", "FONT")
    cr.body = words
    cr.font = script
    cr.resolution_u = 2
    o = bpy.data.objects.new("Ink", cr)
    scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    g = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = g.to_mesh()
    x0 = min(v.co.x for v in mesh.vertices)
    sx = width / (max(v.co.x for v in mesh.vertices) - x0)
    sy = height / (max(v.co.y for v in mesh.vertices) - min(v.co.y for v in mesh.vertices))
    pts = [
        V((x + v.co.y * sy + 0.061 * sin(v.co.x * 2.1), y + (v.co.x - x0) * sx, 111.926))
        for v in mesh.vertices
    ]
    fs = [tuple(t.vertices)[::-1] for t in mesh.loop_triangles if t.area > 1.0e-11]
    part.add(pts, fs, "Black", shade)
    g.to_mesh_clear()
    bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.curves.remove(cr)


write("Evening watch", 10.53, 173.1, 8.5, 1.18)
write("Town short of water.", 5.21, 173.04, 9.17, 1.04)
write("Stores on board", 10.52, 152.61, 9.23, 1.12, 0.9)
for i, item, w, count in [
    (0, "Lamp oil", 4.3, "2 tins"),
    (1, "Wicks", 3.4, "1 roll"),
    (2, "Tea", 1.7, "3 chests"),
    (4, "Hemp line", 5.71, "1 coil"),
    (5, "Canvas", 4.72, "2 bolts"),
    (6, "Soap", 2.93, "1 bar"),
]:
    write(item, 8.55 - i * 1.72, 153.13, w, 0.94, 1.0)
    write(count, 8.56 - i * 1.72, 162, len(count) * 0.52, 0.85, 1.0)
write("Received", -7.1, 160.2, 6.42, 1.27, 0.91)

# The shelf is a free-standing cabinet. Close both ends and the service side,
# including the lower bay behind the portrait. Keep the other props' grain.
grain_state = R.getstate()
box(W, (118.6, 40, 94.7), (26.2, 774, 187.6), Dark, 0.43)
for n in range(26):
    y = -335 + n * 30
    box(W, (132.7, y, 95), (3, 29.81, 179), mul(walnut, u(0.78, 1.21)), 0.32)
for z, h, depth, tint in [(5, 10, 30.8, Dark), (181, 6, 30.2, walnut), (188.7, 5, 32.1, Oak)]:
    box(W, (120.77, 40, z), (depth, 783, h), tint, 0.51)
for y in [-347.8, 427.8]:
    side = -1 if y < 0 else 1
    box(W, (119, y, 95), (31.3, 5.6, 185), walnut, 0.56)
    box(W, (119, y + side * 2.9, 94), (21, 1.3, 156), mul(Oak, 0.73), 0.46)
    for x in [106.4, 131.6]:
        box(W, (x, y + side * 3.2, 94), (4.4, 2.6, 169), Dark, 0.32)
        for z in [15, 89, 173]:
            bolt((x, y + side * 4.58, z), Y, 0.81, 0.65, Bz)
    for z in [13, 92, 175]:
        box(W, (119, y + side * 3.42, z), (21, 2.61, 6), walnut, 0.42)
for y in [-341, -190, -38, 114, 266, 421]:
    box(W, (134.3, y, 94), (3.5, 7.2, 168), Dark, 0.6)
    for z in [17, 170]:
        bolt((136.17, y, z), X, 1.14, 0.49)
for y in [-347, 347]:
    box(W, (97, y, 227), (21.5, 7.8, 63), walnut, 0.69)

# A row of drawers and paired cupboard doors inside the existing counter ends.
box(W, (0, 0, 52.6), (42, 699, 104.4), Dark, 0.5)
for z, h in [(6, 11), (76, 5), (101.6, 5.6)]:
    box(W, (23, 0, z), (6, 703, h), walnut, 0.51)
for k in range(8):
    y = (k - 3.5) * 87
    box(W, (22.8, y, 88.6), (4, 85.4, 19.6), mul(Oak, u(0.64, 0.93)), 0.68)
    for side in [-1, 1]:
        box(W, (22.9, y + side * 21.6, 42.5), (4.1, 42.4, 61.5), mul(walnut, u(0.87, 1.2)), 0.59)
        disc(Bz, (25.8, y + side * 4.8, 65), 1.85, 2.94, 0.54, 9, X)
        disc(Bz, (26.6, y + side * 7, 89.2), 1.25, 4.57, 0.54, 8, X)
    rod(Bz, (28.6, y - 7, 89.2), (28.6, y + 7, 89.2), 1.02, 0.73, 8)
R.setstate(grain_state)
finish()
start("Entry", (6280, 0, 100), "05   Saloon")
write("Teague has put a chain on the well.", 6.92, 173.1, 14.79, 1.07)
finish()
start("Print", (6372.9, 380, 250), "05   Saloon")
quad(
    K,
    [(0, -25.8, -17.2), (0, -25.8, 17.2), (0, 25.8, 17.2), (0, 25.8, -17.2)],
    Bone,
    uv=[(0, 0), (0, 1), (1, 1), (1, 0)],
)
finish()
# The full glass is present only after the cartridge brings him back.
start("Bourbon", (6272, -290, 208.27), "05   Saloon")
lathe(G, O, [(0, 3.75), (0.93, 3.9), (1.4, 3.82)], (0.49, 0.46, 0.41), 16)
lathe(Fe, O, [(1.35, 3.71), (6.3, 4.12), (6.73, 4.05), (1.5, 3.42)], (0.52, 0.24, 0.08), 16, cap=False)
lathe(
    G, O, [(6.32, 4.12), (8.8, 4.28), (9.1, 4.18), (8.9, 3.9), (6.3, 3.75)], (0.54, 0.49, 0.44), 16, cap=False
)
disc(Bz, (0, 0, 3.5), 3.96, 4.89, (0.72, 0.21, 0.05), 16)
disc("Foolscap", (0, 0, 6.43), 3.87, 0.17, (0.36, 0.083, 0.009), 16)
hoop(G, (0, 0, 9.02), 4.13, 0.15, 0.7, n=16)
finish()
start("Cloth", (6286, 23, 208.26), "05   Saloon")
for i in range(4):
    box(
        C,
        (i * 0.36, 0.81 * i, 0.42 * i + 0.26),
        (16 - i * 0.23, 25 - i * 0.57, 0.61),
        (0.56, 0.57, 0.5),
        0.19,
        rot(6 - i * 2),
    )
for dy in [-8, 9]:
    box(C, (1.15, dy + 2.14, 1.992), (15.2, 1.4, 0.13), Red)
finish()
