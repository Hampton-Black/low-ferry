"""Street kit. Every dimension is in centimetres in the town's coordinate system."""

R.seed(510)
board = "Foolscap"
stone = "Fieldstone"
coal = "Black"
ink = "Letterpress"
porcelain = "Enamel"
steel = "Nickel"
surface(ink, "Timber", (4.92, 5.1, 5.24), 0.88, glow=0.12, d=72, n=0.23)
surface(porcelain, None, (0.87, 0.90, 0.94), 0.33, glow=0.025)
surface(steel, None, (0.53, 0.59, 0.63), 0.31, 0.66, 0.042)
wine = (0.54, 0.106, 0.055)
cream = (0.98, 0.846, 0.598)
canal = (0.154, 0.293, 0.285)
indigo = (0.12, 0.201, 0.265)
pitch = (0.163, 0.102, 0.071)
pine = (0.725, 0.513, 0.303)
amber = (0.985, 0.582, 0.205)
jade = (0.214, 0.373, 0.365)
brass = (1, 0.777, 0.471)
iron = (0.416, 0.387, 0.325)
sides = (-1, 1)
kalam = bpy.data.fonts.load(str(D / "raw/fonts/Kalam-Regular.ttf"))


def boards(lo, hi, step):
    count = max(1, round((hi - lo) / step))
    size = (hi - lo) / count
    for i in range(count):
        yield lo + (i + 0.5) * size, size


def aged(c, dark=0.71, bright=1.05):
    return mul(c, u(dark, bright))


def basis_matrix(x, y, z=Z):
    return Matrix((x, y, z)).transposed()


class Elevation:
    # Run horizontally, then out towards the viewer, then up.
    def __init__(self, at, normal):
        self.at = V(at)
        self.out = normal
        self.right = normal.cross(Z)
        self.angle = basis_matrix(self.right, normal)

    def __call__(self, x, y, z):
        return self.at + x * self.right + y * self.out + z * Z

    def plank(self, x, y, z, width, deep, h, tint, mat=W, edge=0, angle=I):
        box(mat, self(x, y, z), (width, deep, h), tint, edge, self.angle @ angle)

    def word(self, body, x, y, z, width, h, tint=cream, mat=ink, face=font):
        print_line(body, self(x, y, z), width, h, tint, face, mat, self.right, Z)

    def picture(self, x, y, z, width, h, d, strip, tint, mat=W, edge=0.38):
        for s in sides:
            self.plank(x, y, z + s * (h - strip) / 2, width, d, strip, tint, mat, edge)
            self.plank(x + s * (width - strip) / 2, y, z, strip, d, h - 2 * strip, tint, mat, edge)

    def side(self, lo, hi, z0, z1, color, thick, trim, upright):
        w = hi - lo
        h = z1 - z0
        mid = (hi + lo) / 2
        z = (z0 + z1) / 2
        if min(w, h) <= 0.4:
            return
        self.plank(mid, -thick / 2, z, w, thick - 4, h, mul(trim, 0.57))
        # The backing seals daylight between clapboards. The inner face is planed pine.
        if upright:
            for x, step in boards(lo, hi, 20):
                self.plank(x, -0.5, z, step - 0.24, 3.7, h - 0.12, aged(color), P, 0.23)
        else:
            for zh, step in boards(z0, z1, 18):
                self.plank(mid, -0.44, zh, w - 0.06, 3.8, step - 0.12, aged(color), P, 0.14, rot(3.1, "X"))
        for zh, step in boards(z0, z1, 23):
            self.plank(mid, -thick + 1, zh, w - 0.12, 3, step - 0.29, aged(trim, 0.76, 0.96))

    def wall(self, length, h, color, cut=(), trim=pine, thick=25, upright=False):
        a = -length / 2
        for mid, w, lo, hi in sorted(cut):
            x = mid - w / 2
            self.side(a, x, 0, h, color, thick, trim, upright)
            self.side(x, x + w, 0, lo, color, thick, trim, upright)
            self.side(x, x + w, hi, h, color, thick, trim, upright)
            for s in sides:
                self.plank(
                    mid + s * (w / 2 + 1.45), -thick / 2, (lo + hi) / 2, 3, thick + 1, hi - lo, trim, W, 0.19
                )
            self.plank(mid, -thick / 2, hi + 1.9, w, thick + 1, 4, trim)
            if lo:
                self.plank(mid, -thick / 2, lo - 2, w, thick + 1, 4, trim)
            a = x + w
        self.side(a, length / 2, 0, h, color, thick, trim, upright)
        for s in sides:
            self.plank(s * (length / 2 - 5), 2, h / 2, 13, 8, h, trim, W, 0.63)
        self.plank(0, 3, h - 9, length + 11, 12, 17, trim, W, 0.68)
        self.plank(0, 5, h - 19, length + 5, 9, 4, pitch, W, 0.41)

    def surround(self, mid, width, sill, top, trim, deep=25):
        h = top - sill
        for s in sides:
            x = mid + s * (width / 2 + 5)
            self.plank(x, 3.6, sill + h / 2, 10, 9.6, h + 2, trim, W, 0.45)
            self.plank(x + 4 * s, 8.9, sill + h / 2, 2, 2.3, h + 2, Dark, W, 0.26)
            self.plank(x, -deep, sill + h / 2, 11, 6, h, Dark, W, 0.4)
            for z in (sill + 11, top - 9):
                bolt(self(x, 8.45, z), self.out, 0.94, 0.49)
        self.plank(mid, 4, top + 8, width + 26, 11, 14, trim, W, 0.75)
        self.plank(mid, 5, top + 17, width + 34, 20, 5, mul(trim, 0.8), W, 0.45)
        self.plank(mid, -deep, top + 5, width + 22, 6, 10, pine, W, 0.41)
        if sill:
            self.plank(mid, 1, sill - 4, width + 37, 28, 8, trim, W, 0.79)
            self.plank(mid, 4, sill - 11, width + 12, 10, 7, Dark, W, 0.36)


def floorboards(w, d, h, c=pine):
    box(W, (0, 0, -3.8), (w, d, 8), pitch)
    for x, step in boards(-w / 2 + 18, w / 2 - 18, 22):
        split = u(-0.33, 0.33) * d
        for lo, hi in ((-d / 2 + 18, split), (split, d / 2 - 18)):
            box(W, (x, (lo + hi) / 2, -0.91), (step - 0.18, hi - lo - 0.18, 3.7), aged(c), 0.14)
    box(W, (0, 0, h - 1), (w - 38, d - 38, 4), Dark)
    for x, _ in boards(-w / 2 + 25, w / 2 - 25, 116):
        box(W, (x, 0, h - 10), (13, d - 41, 15), pitch, 0.5)


def deckwalk(face, lo, hi, depth, out=0):
    # Flush to the world plane at doorways, with a broken outer edge.
    for x, step in boards(lo, hi, 19):
        length = depth + u(-3, 3)
        face.plank(
            x,
            out + length / 2,
            -1.87 + u(-0.125, 0.125),
            step - u(0.24, 0.61),
            length,
            6.0,
            aged(Cedar, 0.42, 0.82),
            W,
            0.29,
            rot(u(-0.6, 0.6)),
        )
        if R.random() > 0.48:
            disc(Fe, face(x, out + length - 8, 1.22), 0.71, 0.21, 0.52, 6)


def roof(w, d, h, rise, trim, sheet=iron):
    # Standing-seam tin with open eaves, ridge along the length of the street.
    run = d / 2 + 34
    slope = math.degrees(atan2(rise, run))
    length = math.hypot(run, rise)
    for s in sides:
        orient = rot(-s * slope, "X")
        mid = V((0, s * run / 2, h + rise / 2))
        box(W, mid, (w + 65, length + 2, 10), pitch, 0, orient)
        for x, step in boards(-w / 2 - 33, w / 2 + 33, 57):
            box(M, mid + orient @ V((x, 0, 6)), (step - 0.07, length + 1, 2.7), aged(sheet), 0.35, orient)
            box(
                M,
                mid + orient @ V((x - step / 2, 0, 8.34)),
                (2.1, length + 1, 4.55),
                aged(sheet),
                0.43,
                orient,
            )
        box(W, (0, run * s, h - 5), (w + 70, 10, 19), trim, 0.61)
        for t in sides:
            box(W, mid + X * (w / 2 + 33) * t, (10, length + 8, 20), trim, 0.66, orient)
        wall = Elevation(X * s * w / 2, X * s)
        for y, step in boards(-d / 2, d / 2, 18):
            extent = rise * (1 - abs(y) / run)
            wall.plank(y, -3, h + extent / 2 - 2, step - 0.13, 7, extent + 2, aged(trim), W, 0.18)
        wall.plank(0, 4, h - 4, d + 35, 14, 15, Dark, W, 0.51)
        wall.plank(0, 4, h + rise / 2, 14, 14, rise, Dark, W, 0.51)
    disc(M, (0, 0, h + rise + 6), 8, w + 81, 0.69, 10, X)


def oil_lamp(p, size=1):
    p = V(p)

    def shape(mat, profile, c):
        lathe(mat, p, [(size * h, size * r) for h, r in profile], c, 16)

    shape(Fe, [(-21, 11), (-18, 13), (-14, 12), (-11, 9), (-10, 6)], 0.58)
    shape(L, [(-11, 5), (-7, 9), (1, 8), (10, 5.4), (14, 5.6)], (1, 0.627, 0.262))
    shape(Fe, [(11, 12), (12.1, 13), (16, 7), (20, 6), (21, 3)], 0.58)
    for i in range(4):
        a = i * pi / 2 + 0.5
        v = V((cos(a), sin(a), 0)) * size
        rod(Bz, p + v * 10 - Z * 13 * size, p + v * 9 + Z * 13 * size, 0.64 * size, brass, 5)
    hoop(Fe, p + Z * 24 * size, 4 * size, 0.78 * size, 0.65, Y, 12, 5)


def paneled_leaf(width, height, c, inset, side=1):
    # The face coincides with the local +Y plane of the collision leaf.
    box(W, (width / 2, 0, height / 2), (width - 0.7, 5.7, height - 1), aged(c), 0.35)
    for s in sides:
        f = Elevation((width / 2, 0, 0), s * Y)
        for z, h in ((49, 75), (height / 2 + 43, height - 122)):
            f.picture(0, 3.35, z, width - 19, h, 2.87, 4, c, W, 0.56)
            f.plank(0, 3.11, z, width - 27, 1.85, h - 8, inset, P, 0.41)
        f.plank(0, 3.2, 96, width - 8, 2.5, 12, Dark, W, 0.27)
        x = s * side * (width / 2 - 10)
        f.plank(x, 5.4, 106, 7, 2, 23, brass, Bz, 0.7)
        disc(Bz, f(x, 8, 110), 2.61, 6, 0.9, 10, s * Y)
        lathe(Bz, f(x, 11, 110), [(-2, 2.8), (0, 4), (3, 3.6), (4, 2)], brass, 12, s * Y)
        disc(coal, f(x, 6.65, 101), 1.3, 0.6, 1, 8, s * Y)
    for z in (23, height - 19):
        disc(Fe, (1, 3, z), 1.65, 14, 0.8, 9)
        box(Fe, (12, 4.9, z), (21, 1.1, 5), 0.71, 0.22)
        for x in (6, 18):
            bolt((x, 5.7, z), Y, 0.8)
