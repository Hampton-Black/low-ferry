# Per-deck wear mask. Brown in exposed traffic, heavily oiled at the pawls. The
# second UV set is tied to the 26 by 16 metre footprint and never tiled.
from pathlib import Path
import bpy, numpy as np
from math import cos, sin

ds = Path(__file__).resolve().parents[1]
(ds / "art").mkdir(exist_ok=True)
w, h = 2048, 1024
rng = np.random.default_rng(932)
X = np.linspace(-1300, 1300, w, dtype=np.float32)[None, :]
Y = np.linspace(-800, 800, h, dtype=np.float32)[:, None]


def grid(sw, sh):
    a = rng.random((sh, sw), np.float32)
    ix = np.linspace(0, sw - 1.02, w)
    iy = np.linspace(0, sh - 1.02, h)
    x = ix.astype(int)
    t = (ix - x).astype(np.float32)
    y = iy.astype(int)
    s = (iy - y).astype(np.float32)[:, None]
    q = a[:, x] * (1 - t) + a[:, x + 1] * t
    return q[y, :] * (1 - s) + q[y + 1, :] * s


def fbm(x, y):
    layers = [grid(x * 2**i, y * 2**i) * (0.68**i) for i in range(6)]
    return (sum(layers) / sum(0.68**i for i in range(6)) - 0.5) * 1.8


noise = fbm(14, 10)
furrows = fbm(7, 86)
micro = grid(w, h) - 0.5
grain = 0.75 + noise * 0.34 + furrows * 0.19 + micro * 0.08
edge = np.minimum(800 - np.abs(Y), 1300 - np.abs(X))
shade = 0.95 - 0.31 * np.exp(-edge / 106) - 0.53 * np.exp(-edge / 12)
for cx, cy, dx, dy in [
    (910, 0, 30, 70),
    (1120, 620, 150, 150),
    (-1258, -448, 30, 182),
    (-1280, 436, 6, 178),
] + [
    (a, b * s, dx, dy)
    for s in [-1, 1]
    for a, b, dx, dy in [
        (-720, 316, 30, 60),
        (-720, 595, 30, 60),
        (0, 348, 30, 60),
        (0, 536, 30, 60),
        (780, 380, 40, 40),
        (700, 600, 40, 40),
    ]
]:
    d = np.hypot(np.maximum(0, abs(X - cx) - dx), np.maximum(0, abs(Y - cy) - dy))
    shade *= 1 - 0.54 * np.exp(-d / 8) - 0.27 * np.exp(-d / 37)
# Sand caught in the caulking, oil under machinery and the dragged ends of old hawsers.
spill = np.zeros_like(noise)
for cx, cy, r1, r2 in [
    (-1172, -394, 140, 151),
    (-1186, 446, 102, 202),
    (822, 590, 93, 43),
    (-191, -478, 135, 38),
    (336, -622, 68, 142),
    (-706, 190, 130, 60),
    (1086, -353, 130, 114),
]:
    d = ((X - cx) / r1) ** 2 + ((Y - cy) / r2) ** 2
    spill += np.clip(1.0 - d + noise * 1.3 + furrows * 0.55 + micro * 0.38, 0, 1)
for n in range(38):
    a = rng.uniform(0, 6.28)
    r = rng.uniform(2.2, 23)
    x = rng.uniform(-1270, -975)
    y = rng.uniform(-603, -299)
    spill += np.clip(1.0 - ((X - x) / r) ** 2 - ((Y - y) / (r * 0.81)) ** 2 + micro * 0.7, 0, 1)
wash = 0.21 * np.exp(-(((Y - 120 + noise * 92) / 136) ** 2)) + 0.085 * np.exp(
    -(((Y + 155 + noise * 31) / 104) ** 2)
)
wear = (grain + wash) * shade * np.maximum(0.28, 1.0 - 0.69 * spill)
base = np.ones((h, w, 4), np.float32)
base[:, :, 0] = np.clip(wear * 1.05, 0.03, 1)
base[:, :, 1] = np.clip(wear * 0.979, 0.02, 1)
base[:, :, 2] = np.clip(wear * 0.896, 0.02, 1)
im = bpy.data.images.new("T_Wear", width=w, height=h, float_buffer=True, alpha=False)
im.pixels.foreach_set(base.ravel())
bpy.context.scene.view_settings.view_transform = "Standard"
bpy.context.scene.render.image_settings.file_format = "PNG"
im.save_render(str(ds / "art/T_Wear.png"))
