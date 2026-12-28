"""Bake two equirectangular sky materials from public-domain radiance in Blender."""

from pathlib import Path
import numpy as np, bpy

D = Path(__file__).resolve().parents[1]
for target in [D / "ref", D / "art"]:
    target.mkdir(exist_ok=True)
W, H = 4096, 1024


def light(name):
    f = next((D / "raw").glob(name + "*.hdr"))
    im = bpy.data.images.load(str(f))
    w, h = im.size
    assert w == W and h == H * 2
    p = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(p)
    bpy.data.images.remove(im)
    return p.reshape(h, w, 4)[H:, :, :3].copy()


def out(name, col):
    im = bpy.data.images.new(name, width=W, height=H, float_buffer=True, alpha=False)
    pixels = np.ones((H, W, 4), np.float32)
    pixels[:, :, :3] = np.clip(col, 0, 1)
    im.pixels.foreach_set(pixels.ravel())
    bpy.context.scene.view_settings.view_transform = "Standard"
    bpy.context.scene.render.image_settings.file_format = "PNG"
    im.save_render(str(D / "art" / (name + ".png")))
    im.scale(1400, 350)
    im.save_render(str(D / "ref" / (name + ".png")))


def smooth(x):
    x = x.clip(0, 1)
    return x * x * (3 - 2 * x)


def band(c):
    return np.array(c, np.float32)[None, None, :]


p = light("the_sky")
q = light("wasteland")
# Angular measurements in degrees. The look along -X sees the last light off Haldane's right.
az = np.linspace(0, 360, W, endpoint=False, dtype=np.float32)[None, :, None]
el = np.linspace(0, 90, H, endpoint=False, dtype=np.float32)[:, None, None]
ang = np.abs((az - 208 + 180) % 360 - 180)
# Keep only open sky. Fade out to the second, sky-only capture low on the reverse horizon.
u = (az - 208 + 244) % 360
fade = smooth((u - 176) / 32) * smooth((306 - u) / 40)
a = smooth((el - 2.6) / 5) * fade * (1 - smooth((el - 32) / 38))
rgb = np.roll(p, round(W * (208 - 244) / 360), 1) * a + np.roll(q, round(W * (208 - 216) / 360), 1).clip(
    0, 2.2
) * (1 - a)
Y = np.mean(rgb, 2, keepdims=True)
# Lift the dusty edge of the basin and preserve the fine structure of the backlit clouds.
ash = (np.maximum(0, rgb * 0.64 + Y * 0.36)) ** 1.85
ash = ash / (1 + ash * 0.115)
hot = np.exp(-((ang / 51) ** 2) - (el / 19) ** 2)
last = np.exp(-((ang / 32) ** 2) - ((el - 5) / 12) ** 2)
f = 1 - smooth(el / 45)
dusk = ash * (band([0.27, 0.292, 0.32]) + f * band([0.19, 0.09, 0.005]) + hot * band([0.23, 0.079, 0.018]))
dusk += last * band([0.22, 0.076, 0.020])
night = (
    ash
    * (band([0.031, 0.072, 0.091]) + f**3 * band([0.023, 0.021, 0.024]) + last * band([0.033, 0.009, 0.0015]))
    * (0.35 + 0.65 * (1 - smooth(el / 36)))
)
night += np.exp(-((ang / 58) ** 2) - (el / 12.5) ** 2) * band([0.065, 0.022, 0.013])
# A few high stars are visible through gaps on the cold side of the sky.
rng = np.random.default_rng(18)
for i in range(3300):
    j, k = rng.integers(130, 995), rng.integers(2, W - 2)
    if Y[j, k, 0] > 0.96 or rng.random() > np.cos(j / H * 1.57):
        continue
    r = rng.uniform(0.045, 0.32) * (1 - hot[j, k, 0]) * (0.4 + 0.6 * j / H)
    night[j, k, :] += r * band([0.85, 0.9, 1])[0, 0, :]
    night[j - 1 : j + 2, k - 1 : k + 2, :] += r * 0.07
for x, name in [(dusk, "T_Afterglow"), (night, "T_BlueHour")]:
    out(name, x)
