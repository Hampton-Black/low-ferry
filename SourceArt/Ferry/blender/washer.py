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
