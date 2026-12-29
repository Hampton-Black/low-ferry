"""Low Ferry | dry timber, five rounds. Renders only local non-musical effects using CC0 foley."""

from pathlib import Path
import numpy as np
from scipy import signal
import soundfile as sf

D = Path(__file__).resolve().parent
OUT = D / "render"
OUT.mkdir(exist_ok=True)
R = np.random.default_rng(14025)
u = R.uniform
fs = 48000


def length(t):
    return int(round(t * fs))


def time(t):
    return np.arange(length(t)) / fs


def norm(y, level=1):
    return y * (level / max(np.max(np.abs(y)), 1.0e-8))


def filt(y, lo, hi, poles=3):
    return signal.sosfilt(signal.butter(poles, [lo, hi], btype="bandpass", fs=fs, output="sos"), y, axis=0)


def noise(t, lo, hi, poles=3):
    return norm(filt(R.standard_normal(length(t)), lo, hi, poles))


def tap(cue, s, at, amt):
    k = length(at)
    n = min(len(cue) - k, len(s))
    if n > 0:
        cue[k : k + n] += s[:n] * amt


def bend(f0, f1, decay, t):
    return np.sin(2 * np.pi * (f1 * t + (f0 - f1) * (1 - np.exp(-t / decay)) * decay))


def store(name, y, peak=0.80, loop=False, samples=48000):
    y = filt(y, 26, 16950, 2)
    if loop:
        # Equal-power splice in the middle of a long, diffuse tail.
        m = length(1.5)
        w = np.linspace(0, np.pi * 0.5, m)
        if y.ndim > 1:
            w = w[:, None]
        y[-m:] = y[-m:] * np.cos(w) + y[:m] * np.sin(w)
        y = y[m:]
    else:
        last = min(length(0.046), len(y) // 5)
        y[-last:] *= np.linspace(1, 0, last) ** 2
        y[:11] *= np.linspace(0, 1, 11)
    if samples != fs:
        y = signal.resample_poly(y, samples, fs, axis=0)
    y = norm(y, peak)
    sf.write(OUT / ("S_" + name + ".wav"), y, samples, subtype="PCM_16")
    print(
        name,
        round(len(y) / samples, 2),
        "seconds, RMS",
        round(20 * np.log10((y**2).mean() ** 0.5), 1),
        flush=True,
    )


samples = {}


def get(name, pitch=1, lo=60, hi=16000):
    if name not in samples:
        y, rate = sf.read(D / (name + ".ogg"), always_2d=True)
        y = y.mean(axis=1)
        begin = np.flatnonzero(abs(y) > 0.011 * np.max(abs(y)))[0]
        samples[name] = (y[max(0, begin - int(0.003 * rate)) :], rate)
    y, rate = samples[name]
    v = signal.resample(y, round(len(y) * fs / (pitch * rate)))
    v = norm(filt(v, lo, hi))
    v[:8] *= np.linspace(0, 1, 8)
    return v


def field(name, rate=1, start=None, duration=None, lo=60, hi=16000):
    # A short section of the Sandau ferry mechanism, a ship bell and a thrown chain.
    y, hz = sf.read(D / (name + ".mp3"), always_2d=True)
    y = y.mean(axis=1)
    i = (
        int(start * hz)
        if start is not None
        else max(0, np.flatnonzero(abs(y) > 0.025 * np.max(abs(y)))[0] - int(hz * 0.002))
    )
    y = y[i : i + int(hz * duration)] if duration else y[i:]
    return norm(filt(signal.resample(y, int(len(y) * fs / (hz * rate))), lo, hi))


def foley(key, n=0, *args):
    return get("impact" + key + "_%03d" % n, *args)


def space(y, amt, dec=0.15, late=0.022):
    t = time(dec * 5.0)
    ir = noise(dec * 5.0, 74, 6200) * np.exp(-t / dec)
    ir[: length(late)] = 0
    ir /= np.linalg.norm(ir)
    tail = signal.fftconvolve(y, ir)
    return y + amt * tail[: len(y)]


def blow(t, lo, hi, f, smooth=0.3):
    axis = np.arange(0, len(t) / fs + f, f)
    gain = np.interp(t, axis, R.random(len(axis)))
    return noise(len(t) / fs, lo, hi) * (smooth + gain) ** 2


# Air moving across a dry open basin. Three nearly independent layers and an occasional
# fitting tapping the hull, leaving a long space before the sound repeats. No tonal score.
sec = 33.5
t = time(sec)
bed = blow(t, 63, 291, 2.9, 0.82) * 0.27 + blow(t, 195, 570, 3.3, 0.49) * 0.19
bed += blow(t, 627, 2410, 1.18, 0.36) * 0.068 + blow(t, 2920, 9350, 2.5, 0.68) * 0.025
bed += noise(sec, 292, 316) * 0.075 * (1 - np.cos(0.69 * t)) * 0.5
air = np.column_stack([bed, bed])
for ch in range(2):
    a = air[:, ch]
    a += 0.16 * blow(t, 123, 436, 1.3, 0.11) + 0.042 * blow(t, 500, 3300, 1.13, 0.44)
    a += 0.048 * blow(t, 695, 736, 1.62, 0.17)
    a += 0.03 * blow(t, 1204, 1421, 1.1, 0.26)
    # A handful of distant dry insect clicks, set into the noise.
    for j in range(13):
        pos = u(1.6, 30)
        for k in range(R.integers(2, 6)):
            p = pos + 0.073 * k
            tap(a, noise(0.038, 4130, 5160) * np.hanning(length(0.038)), p, 0.021)
    for when, snd, p, g, pan in [
        (2.21, "creak1", 0.46, 0.25, 0.55),
        (3.19, "impactPlank_medium_001", 0.49, 0.19, 0.48),
        (8.69, "creak2", 0.36, 0.315, -0.7),
        (10.92, "impactMetal_light_000", 0.62, 0.168, -0.41),
        (11.17, "impactMetal_light_001", 0.48, 0.063, -0.33),
        (16.73, "creak1", 0.64, 0.125, 0.64),
        (17.48, "impactWood_heavy_000", 0.58, 0.16, 0.74),
        (17.64, "impactWood_heavy_001", 0.62, 0.08, 0.63),
        (23.71, "creak3", 0.31, 0.27, -0.39),
        (29.19, "metalClick", 0.42, 0.075, 0.74),
        (29.73, "impactMetal_light_001", 0.49, 0.163, 0.69),
        (29.87, "impactMetal_light_000", 0.51, 0.063, 0.68),
    ]:
        delay = 0.00049 * (ch - 0.5) * pan
        tap(a, get(snd, p, 92, 3720), when + delay, g * (1.0 + pan * (ch - 0.5)))
    air[:, ch] = space(a, 0.14)
store("Air", air, 0.37, True, 32000)
del air, bed, t
# On a held breath the wind falls away. Distant wood stretches; only his pulse stays close.
sec = 10.5
t = time(sec)
hold = 0.089 * blow(t, 48, 145, 1.81, 0.4)
tap(hold, get("creak2", 0.156, 42, 710), 2.49, 0.14)
tap(hold, get("creak1", 0.238, 47, 868), 7.11, 0.11)
for j in range(14):
    beat = 0.34 + (j - 1) * 0.75 + 0.014 * np.sin(2 * j * np.pi / 12)
    if beat < 0:
        continue
    for offset, level, base in ((0, 0.84, 57), (0.169, 0.46, 78)):
        a = time(0.255)
        piece = (
            (bend(base + 56, base, 0.024, a) + 0.5 * noise(0.255, 33, 188))
            * np.exp(-a / 0.056)
            * (1 - np.exp(-a / 0.014))
        )
        tap(hold, piece, beat + offset, level)
store("Pulse", space(hold, 0.118), 0.37, True, 24000)
t = time(1.12)
inh = (
    0.11 * noise(1.12, 485, 3337)
    + 0.18 * noise(1.12, 408, 844)
    + 0.21 * noise(1.12, 941, 1409)
    + 0.05 * noise(1.12, 2900, 7680)
) * np.sin(t * np.pi / 1.12) ** 1.37
tap(inh, get("handleSmallLeather", 0.82), 0.035, 0.24)
tap(inh, get("cloth2", 0.75), 0.116, 0.148)
tap(inh, get("metalLatch", 0.79), 0.184, 0.21)
store("Breath", space(inh, 0.121), 0.48)
# Gait-aligned heel, toe, boot leather, then the weight of the plank underneath.
for j in range(4):
    t = time(0.61)
    step = 0.185 * noise(0.61, 75, 183) * np.exp(-t / 0.066)
    step += 0.157 * bend(159, 82 + u(-4, 6), 0.061, t) * np.exp(-t / 0.041)
    tap(step, get("footstep_wood_%03d" % j, 0.78 + 0.053 * j), 0, 0.69)
    tap(step, foley("Plank_medium", j % 2, u(0.64, 0.81), 69, 1750), 0.009, 0.31)
    tap(step, foley("Wood_heavy", j % 2, u(0.9, 1.1), 53, 2200), u(0.042, 0.064), 0.216)
    tap(step, get("handleSmallLeather", u(0.69, 1.08), 150, 7900), 0.031, 0.094)
    if j == 1:
        tap(step, get("creak3", 0.7), 0.03, 0.061)
    if j in [1, 3]:
        tap(step, get("metalClick", 0.92, 200, 6100), 0.061, 0.057)
    store("Boot" + str(j), space(step, 0.2, 0.06, 0.013), 0.69)
for name, stack in {
    "Draw": [
        ("handleSmallLeather", 0, 0.74, 0.53),
        ("clothBelt", 0.016, 0.87, 0.25),
        ("metalClick", 0.156, 0.78, 0.65),
        ("metalLatch", 0.252, 0.84, 0.62),
    ],
    "Hammer": [("metalClick", 0, 1.1, 0.66), ("metalLatch", 0.05, 1.22, 0.84)],
    "Drop": [
        ("impactMetal_heavy_000", 0, 0.87, 0.73),
        ("impactWood_heavy_001", 0.005, 0.68, 0.88),
        ("metalLatch", 0.094, 0.71, 0.44),
        ("impactMetal_light_001", 0.147, 0.75, 0.22),
        ("impactPlank_medium_000", 0.157, 0.98, 0.35),
        ("metalClick", 0.23, 0.89, 0.23),
    ],
    "Wood": [
        ("impactPlank_medium_000", 0, 0.72, 0.93),
        ("impactWood_heavy_001", 0.011, 0.81, 0.81),
        ("impactPlank_medium_001", 0.031, 1.26, 0.46),
    ],
}.items():
    y = np.zeros(length(1.1))
    for snd, at, q, g in stack:
        tap(y, get(snd, q), at, g)
    store(name, space(y, 0.21, 0.087), 0.79)

# The hollow bronze shell and its clapper. Inharmonic modes, slight beating and two returns.
t = time(4.12)
bell = np.zeros_like(t)
for freq, g, decay in [
    (194, 0.34, 1.15),
    (380, 0.63, 1.14),
    (447, 0.34, 0.93),
    (554, 0.16, 0.82),
    (778, 0.405, 1.62),
    (1176, 0.39, 0.87),
    (1583, 0.215, 0.58),
    (1979, 0.24, 0.46),
    (2325, 0.154, 0.62),
    (3170, 0.194, 0.36),
    (4192, 0.103, 0.19),
    (6855, 0.066, 0.084),
]:
    env = np.exp(-t / decay) * (1.0 - np.exp(-t / 0.004)) ** 2
    bell += g * env * (np.sin(2 * np.pi * freq * t) + 0.29 * np.sin(2 * np.pi * (freq + u(0.7, 2.8)) * t))
tap(bell, foley("Metal_heavy", 1, 1.28), 0, 1.53)
tap(bell, foley("Plate_medium", 0, 0.66), 0.012, 0.56)
tap(bell, bell.copy(), 0.296, 0.168)
tap(bell, bell.copy(), 0.602, 0.054)
bell = norm(bell, 0.29)
tap(bell, field("bell", 0.54), 0, 0.88)
tap(bell, field("bell", 0.41, hi=4900), 0.004, 0.62)
tap(bell, foley("Metal_heavy", 0, 0.72, 72, 1222), 0, 0.28)
store("Bell", space(bell, 0.37, 0.219), 0.758)
t = time(1.71)
y = foley("Glass_medium", 0, 1.12)
glass = np.zeros_like(t)
tap(glass, y, 0, 0.8)
tap(glass, foley("Plate_medium", 0, 1.36), 0.009, 0.65)
tap(glass, foley("Glass_medium", 1, 0.87), 0.038, 0.48)
tap(glass, foley("Soft_heavy", 0, 1.03), 0.054, 0.36)
for n in range(35):
    p = u(0.1, 0.36) if n < 7 else 0.54 + R.beta(3, 4) * 0.94
    amt = u(0.025, 0.159) * (1.0 - 0.42 * p)
    freq = u(2180, 6710)
    a = time(0.247)
    shard = sum(
        g * np.sin(2 * np.pi * f * a) * np.exp(-a / d)
        for g, f, d in [(1, freq, 0.023), (0.35, freq * 1.697, 0.036), (0.37, freq * 0.71, 0.064)]
    )
    tap(glass, shard + noise(0.247, 2250, 11100) * np.exp(-a / 0.013), p, amt)
    tap(glass, foley("Glass_medium", n % 2, u(1.3, 2.27)), p, amt)
store("Glass", space(glass, 0.26, 0.15), 0.728)
for name, n, hit in [("Chain", 10, 0), ("Winch", 4, 1), ("Release", 25, 1)]:
    y = np.zeros(length(2.08 if name == "Release" else 1.53))
    tap(y, foley("Metal_heavy", hit, 0.69 if hit else 0.96), 0, 0.95)
    tap(y, foley("Plate_medium", 1, 0.64 if hit else 0.93), 0.014, 0.47)
    if name == "Release":
        tap(y, get("creak1", 0.61), 0.057, 0.44)
        tap(y, foley("Metal_heavy", 0, 0.62), 1.292, 0.73)
        tap(y, foley("Wood_heavy", 0, 0.55), 1.317, 0.56)
    for k in range(n):
        if name == "Release":
            q = k / n
            at = 0.039 + 1.21 * (q * 0.60 + q * q * 0.40) + u(0, 0.019)
            pitch = 1.33 - q * 0.71
            vol = 0.22 + (0.17 * np.sin(q * 4.5))
        else:
            at = 0.01 + 0.053 * k + u(0.01, 0.04)
            pitch = 0.68 if hit else 1.12
            vol = 0.51 * np.exp(-k * 0.26)
        tap(y, foley("Metal_light" if k % 3 else "Metal_heavy", k % 2, pitch * u(0.76, 1.46)), at, vol)
        if k % 2 == 1:
            tap(y, get("metalClick", pitch * u(0.73, 1.15)), at + 0.018, vol * 0.41)
    a = time(0.44)
    tap(y, bend(3170, 1210, 0.119, a) * np.exp(-a / 0.092) * (1 - np.exp(-a / 0.042)), 0, 0.216)
    if name == "Release":
        # The brake lets go, the drum sheds speed, then the last links hit the boards.
        y *= 0.025
        t = time(1.46)
        curve = np.cumsum(1.07 - 0.31 * (t / t[-1]) ** 1.44) / fs
        m = field("sandau", 0.82, 6.85, 2.1, 44, 7607)
        mech = np.interp(curve, np.arange(len(m)) / fs, m)
        mech *= np.interp(t, [0, 0.015, 0.42, 1.14, 1.342, 1.46], [0.02, 1.0, 0.93, 0.67, 0.49, 0])
        tap(y, mech, 0.024, 1.47)
        tap(y, field("chain", 0.64, hi=7260), 0.018, 0.45)
        tap(y, foley("Metal_heavy", 1, 0.54, 52, 2600), 0.0, 0.66)
        tap(y, foley("Wood_heavy", 0, 0.56), 1.312, 0.49)
        tap(y, field("chain", 0.94, hi=10400), 1.08, 0.53)
    elif name == "Chain":
        y *= 0.33
        tap(y, field("chain", 0.64), 0, 0.74)
        tap(y, field("chain", 0.84), 0.056, 0.41)
        tap(y, field("sandau", 0.79, 8.0, 0.26) * np.hanning(int(fs * 0.26 / 0.79)), 0.0, 0.45)
    else:
        y *= 0.58
        tap(y, foley("Metal_heavy", 1, 0.54, 52, 2300), 0, 0.77)
        tap(y, foley("Plank_medium", 0, 0.57, 49, 1480), 0.019, 0.43)
    store(name, space(y, 0.26, 0.11), 0.77)

# A distant reflected report, a closer one for the revolver and a rush of air on a bend.
t = time(2.54)
direct = (
    0.85 * noise(2.54, 115, 2260) * np.exp(-t / 0.066)
    + 0.36 * noise(2.54, 3440, 14400) * np.exp(-t / 0.032)
    + 0.9 * noise(2.54, 71, 362) * np.exp(-t / 0.102)
    + 0.339 * bend(271, 68, 0.028, t) * np.exp(-t / 0.081)
)
direct += 0.24 * noise(2.54, 55, 2350) * np.exp(-t / 0.23) + 0.32 * noise(2.54, 76, 198) * np.exp(-t / 0.21)
tap(direct, foley("Wood_heavy", 0, 1.48), 0, 0.52)
tap(direct, foley("Soft_heavy", 1, 0.71), 0.001, 0.32)
tap(direct, foley("Metal_heavy", 1, 0.91), 0.002, 0.16)
direct = np.tanh(direct * 2.4)
wall = filt(direct, 66, 2620)
shot = direct.copy()
for at, level in [
    (0.019, 0.36),
    (0.047, 0.24),
    (0.128, 0.155),
    (0.276, 0.14),
    (0.317, 0.069),
    (0.424, 0.058),
    (0.77, 0.04),
    (0.894, 0.027),
]:
    tap(shot, wall, at, level)
shot = space(shot, 0.43, 0.27, 0.046)
shot = np.tanh(shot * 1.86)
tap(shot, get("metalLatch", 0.82), 0.35, 0.21)
tap(shot, get("metalClick", 0.95), 0.434, 0.18)
store("Shot", shot, 0.91)
store("Reply", space(filt(wall, 116, 3565), 0.89, 0.341, 0.012), 0.83)
t = time(0.513)
y = 0.27 * bend(962, 230, 0.271, t) + 0.58 * noise(0.513, 346, 997) + 0.34 * noise(0.513, 1400, 4890)
y *= np.sin(t * np.pi / 0.513) ** 1.84
store("Bend", space(y, 0.36, 0.1), 0.46)

# Two independent contacts so the key can be held down, or left alone mid-sentence.
R = np.random.default_rng(519)
for down in [True, False]:
    t = time(0.155)
    y = np.zeros_like(t)
    tap(y, get("metalClick", 1.47 if down else 1.74, 560, 10500), 0, 0.48 if down else 0.69)
    tap(y, foley("Plank_medium", 0, 1.87, 214, 3460), 0.001, 0.74 if down else 0.28)
    tap(y, foley("Metal_light", 1, 1.22, 740, 9600), 0.005, 0.21)
    y *= np.exp(-t / (0.024 if down else 0.016))
    store("KeyDown" if down else "KeyUp", space(y, 0.12, 0.04, 0.011), 0.61 if down else 0.43)

# Well. Use dry creaks and leather, short contacts and locally synthesized water.
R = np.random.default_rng(93217)
u = R.uniform
t = time(1.83)
y = np.zeros_like(t)
tap(y, get("creak2", 0.68, 72, 4200), 0.025, 0.36)
tap(y, get("handleSmallLeather", 0.72, 90, 5800), 0.04, 0.39)
tap(y, foley("Metal_light", 0, 0.71, 108, 3800), 0.016, 0.19)
tap(y, get("creak3", 0.68, 93, 5200), 0.63, 0.37)
tap(y, get("creak1", 0.79, 133, 3700), 1.09, 0.21)
for i in range(12):
    # The ratchet teeth crowd together in the middle of the turn.
    at = 0.08 + 1.44 * (np.arccos(1 - 2 * i / 12) / np.pi)
    tap(
        y,
        foley("Wood_heavy", 1, u(1.04, 1.22), 76, 1800)[: length(0.094)] * np.exp(-time(0.094) / 0.025),
        at,
        u(0.084, 0.14),
    )
store("WellCreak", space(y, 0.21, 0.138, 0.017), 0.63)


def bubble(hz, tail):
    t = time(0.076)
    wet = bend(hz, hz * u(1.14, 1.96), 0.0098, t)
    return (wet + 0.44 * noise(0.076, 1000, 9000)) * (1 - np.exp(-t / 0.00047)) * np.exp(-t / tail)


t = time(0.98)
y = np.zeros_like(t)
for at, hz, amp in [
    (0, 1280, 0.33),
    (0.011, 563, 0.73),
    (0.035, 2120, 0.29),
    (0.283, 1391, 0.16),
    (0.294, 981, 0.28),
]:
    tap(y, bubble(hz, 0.011), at, amp)
for at, gain in [(0.007, 0.36), (0.281, 0.18)]:
    tap(y, noise(0.28, 170, 413) * np.exp(-time(0.28) / 0.081), at, gain)
store("WellDrip", space(y, 0.43, 0.185, 0.027), 0.58)

# First a splash on the timber. A half-second later a narrow fall hits the pail.
t = time(2.79)
f = np.interp(
    t,
    [0, 0.072, 0.52, 0.665, 1.26, 1.72, 2.04, 2.31, 2.58, 2.79],
    [0, 0.34, 0.48, 0.89, 0.99, 0.77, 0.48, 0.12, 0, 0],
)
y = noise(2.79, 238, 3900) * 0.48 + noise(2.79, 85, 333) * 0.44 + noise(2.79, 6300, 11200) * 0.17
for i in range(1030):
    at = u(0.001, 2.44)
    tap(y, bubble(np.exp(u(np.log(271), np.log(4280))), u(0.0013, 0.011)), at, u(0.029, 0.27))
y *= f * (0.82 + 0.30 * np.interp(t, np.arange(0, 2.9, 0.028), R.random(len(np.arange(0, 2.9, 0.028)))))
tap(y, foley("Plank_medium", 0, 0.71, 77, 2514), 0.01, 0.37)
for at in (2.22, 2.39, 2.49):
    tap(y, bubble(u(797, 1471), 0.009), at, u(0.059, 0.14))
store("WellPour", space(y, 0.28, 0.095, 0.018), 0.74)

# The open sash. Glass moves on its brass seat. A rustle at the brim, then
# a cap landing on folded cloth or a chair taking someone's weight.
y = np.zeros(length(0.63))
tap(y, get("handleSmallLeather", 0.71, 470, 5100), 0, 0.17)
tap(y, get("metalClick", 0.82, 370, 9100), 0.036, 0.081)
tap(y, foley("Glass_medium", 0, 1.79, 780, 9400), 0.081, 0.064)
store("PikeWick", space(y, 0.19, 0.12, 0.012), 0.45)


def brush(tail, level):
    # A short, uneven draw across wool, softened at both ends.
    t = time(tail)
    envelope = np.sin(np.pi * t / tail) ** 1.5
    return level * envelope * (blow(t, 245, 3300, 0.032) + 0.075 * noise(tail, 2750, 9600))


y = np.zeros(length(0.54))
tap(y, brush(0.29, 0.17), 0, 1)
tap(y, get("handleSmallLeather", 0.94, 340, 6900), 0.035, 0.27)
store("PikeBrim", space(y, 0.14, 0.10, 0.018), 0.51)

y = np.zeros(length(0.87))
tap(y, brush(0.35, 0.12), 0, 1)
tap(y, get("cloth2", 1.29, 380, 7100), 0.108, 0.21)
tap(y, foley("Soft_heavy", 1, 1.71, 97, 1750), 0.166, 0.35)
tap(y, foley("Wood_heavy", 0, 1.33, 106, 1280), 0.169, 0.09)
tap(y, brush(0.29, 0.067), 0.287, 1)
store("PikeCap", space(y, 0.19, 0.109, 0.014), 0.56)

y = np.zeros(length(1.16))
tap(y, brush(0.39, 0.085), 0, 1)
tap(y, foley("Soft_heavy", 0, 1.17, 69, 1800), 0.195, 0.36)
tap(y, get("creak3", 0.32, 86, 970), 0.172, 0.073)
tap(y, foley("Wood_heavy", 1, 0.89, 94, 2000), 0.211, 0.37)
tap(y, foley("Plank_medium", 0, 0.79, 84, 1470), 0.337, 0.136)
store("PikeSeat", space(y, 0.22, 0.148, 0.011), 0.60)
