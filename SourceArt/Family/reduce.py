"""Reduce each bind mesh with UV and normal constraints. Keep every chart seam closed."""

import json
import os
from ctypes import CDLL, byref
from ctypes import c_float as Float
from ctypes import c_size_t as Sz
from ctypes import c_uint as UInt
from ctypes import c_void_p as Ptr
from pathlib import Path

import numpy as np

lib = CDLL(
    os.environ.get("MESHOPT_LIB", "/Applications/Blender.app/Contents/Resources/lib/libmeshoptimizer.dylib")
)
simplifier = lib.meshopt_simplifyWithAttributes
simplifier.argtypes = [Ptr, Ptr, Sz, Ptr, Sz, Sz, Ptr, Sz, Ptr, Sz, Ptr, Sz, Float, UInt, Ptr]
simplifier.restype = Sz


def reduce_geo(idx, pts, uv, nrm, target, uv_mult=1.0, normal_mult=0.04, lock=None):
    # Collapse shared chart edges together, preserve UV and source shading where possible.
    idx = np.ascontiguousarray(idx, dtype=np.uint32).reshape(-1)
    pts = np.ascontiguousarray(pts, np.float32)
    out = np.empty_like(idx)
    err = Float()
    attr = np.ascontiguousarray(np.column_stack([uv, nrm]), np.float32)
    weights = np.array([uv_mult] * 2 + [normal_mult] * 3, dtype=np.float32)
    n = simplifier(
        out.ctypes.data,
        idx.ctypes.data,
        idx.size,
        pts.ctypes.data,
        len(pts),
        12,
        attr.ctypes.data,
        20,
        weights.ctypes.data,
        len(weights),
        lock.ctypes.data if lock is not None else None,
        3 * target,
        1.0,
        0,
        byref(err),
    )
    if n > len(idx) or n % 3:
        raise RuntimeError(n)
    print("Target", target, "got", n // 3, "error metric", err.value)
    return out[:n].reshape(-1, 3)


def uniq(a):
    x, mapping = np.unique(
        np.ascontiguousarray(a).view("V" + str(a.dtype.itemsize * a.shape[1])).reshape(-1),
        return_inverse=True,
    )
    return mapping.ravel()


def uvarea(t, ut):
    a, b, c = ut[t].transpose(1, 0, 2)
    return (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (c[:, 0] - a[:, 0]) * (b[:, 1] - a[:, 1])


def problem(tri):
    v = weld[tri]
    a = pts[tri]
    fn = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0])
    ar = np.linalg.norm(fn, axis=1)
    dp = np.einsum("ij,ij->i", fn, nrm[tri].mean(axis=1)) / np.maximum(ar, 1e-15)
    ed = np.concatenate([v[:, [0, 1]], v[:, [1, 2]], v[:, [2, 0]]], axis=0)
    keys = ed.min(axis=1) * len(pts) + ed.max(axis=1)
    u, counts = np.unique(keys, return_counts=True)
    nok = u[counts != 2]
    bad = np.unique(np.concatenate([nok // len(pts), nok % len(pts), v[ar < 1.0e-13].ravel()]))
    return bad, dp


def fixuv(t):
    base = uv.astype("f8") * 2048
    new = base.copy()
    keep = np.unique(t)
    for i in range(240):
        area = uvarea(t, new)
        if i == 0:
            pt = base[t]
            longest = np.max(np.linalg.norm(pt - np.roll(pt, 1, axis=1), axis=-1), axis=1)
            margin = np.clip(longest * 0.13, 0.65, 5.0)
        if i == 140:
            margin *= 0.5
        crit = area < margin * 0.995
        if not crit.any():
            break
        f = t[crit]
        if i == 0:
            cand = np.unique(f)
            new[cand] += np.random.default_rng(2).normal(size=(len(cand), 2)) * 0.015
        a, b, c = new[f].transpose(1, 0, 2)
        grad = np.stack([b - c, c - a, a - b], axis=1)[:, :, ::-1] * np.array([1.0, -1.0])
        fac = (margin[crit] * 1.10 - area[crit]) / np.maximum((grad**2).sum(axis=(1, 2)), 1e-5)
        d = fac[:, None, None] * grad
        w = np.bincount(f.ravel(), minlength=len(uv))
        np.add.at(new, f, d / np.maximum(1, w[f, None] ** 0.85))
        new[f] = np.clip(new[f], 0.0, 2048.0)
    new = (new / 2048).astype("f4")
    a = uvarea(t, new * 2048)
    diff = np.linalg.norm(new[keep] * 2048 - base[keep], axis=1)
    print(
        "uv corrected:",
        i,
        "passes. minimum double area",
        a.min(),
        "<=0",
        sum(a <= 0),
        "shift px",
        np.quantile(diff, [0.9, 0.99, 0.999, 1]),
        "px>4",
        sum(diff > 4),
    )
    # An occluded fold on Bray’s vest button cannot be flattened in the original
    # chart. Split only its inverted corners and move across the longest edge.
    out = new[t].astype("f8") * 2048
    for i in np.flatnonzero(a < 0.25):
        tri = out[i]
        e = np.roll(tri, -2, axis=0) - np.roll(tri, -1, axis=0)
        k = np.argmax(np.sum(e * e, axis=1))
        edge = e[k]
        shift = (0.46 - a[i]) * np.array([-edge[1], edge[0]]) / (edge @ edge)
        assert np.linalg.norm(shift) < 1.0
        tri[k] += shift
    out = (out / 2048).astype("f4").reshape(-1, 2)
    assert uvarea(np.arange(len(out)).reshape(-1, 3), out * 2048).min() > 0.1
    return out


def generate(name, level, target):
    pin = np.zeros(weld.max() + 1, np.uint8)
    pin[weld[[pts[:, 2].argmin(), pts[:, 2].argmax()]]] = 1
    face = (pts[:, 2] > 0.155) & (pts[:, 2] < 0.184) & (pts[:, 1] < -0.004) & (np.abs(pts[:, 0]) < 0.013)
    pin[weld[face][:: [5, 12, 36][level]]] = 1
    if level == 0:
        # Dialogue framing resolves the eyelids, nose and lips. Preserve the
        # original surface here and spend fewer triangles on flatter panels.
        chin, brow, width = (0.158, 0.176, 0.008) if name == "Nat" else (0.166, 0.182, 0.007)
        features = face & (pts[:, 2] > chin) & (pts[:, 2] < brow) & (np.abs(pts[:, 0]) < width)
        pin[weld[features]] = 1
    for step in range(9):
        t = reduce_geo(idx, pts, uv, nrm, target, 1.25, 0.014, pin[weld])
        bad, dp = problem(t)
        ua = uvarea(t, uv * 2048)
        if not len(bad) and step and np.min(ua) > -22:
            break
        print(
            name,
            level,
            step,
            "boundary endpoints",
            len(bad),
            "min area",
            round(ua.min()),
            "flips vs norm",
            sum(dp < 0),
            flush=True,
        )
        if step <= 1:
            pin[weld[t[(ua < -9) | (dp < -0.43)]]] = 1
        if len(bad):
            mask = np.zeros(len(pin), bool)
            mask[bad] = True
            near = mask[weld[idx]].any(axis=1)
            pin[weld[idx[near]]] = 1
            if step > 1:
                pin[weld[t[mask[weld[t]].any(axis=1)]]] = 1
        if not len(bad) and step > 1:
            break
    if len(bad):
        raise ValueError(f"{name} level {level}: {len(bad)} unmatched edge endpoints")
    valid = fixuv(t)
    ids, inv = np.unique(weld[t], return_inverse=True)
    xyz = np.zeros((len(pin), 3), np.float32)
    xyz[weld] = pts * 1000
    np.savez(base / (name + str(level) + ".npz"), verts=xyz[ids], faces=inv.reshape(-1, 3), tex=valid)
    print("RESULT", name, level, len(t), "bad", len(bad), flush=True)


if __name__ == "__main__":
    base = Path(__file__).resolve().parent
    group = os.environ.get("LF_CAST", "bar")
    actors = json.loads((base / "cast.json").read_text())[group]
    for who in actors:
        data = np.load(base / (who + ".npz"))
        idx, pts, uv, nrm = [data[n] for n in ("idx", "pts", "uv", "nrm")]
        pts = pts * 0.001
        weld = uniq(pts)
        for i, count in enumerate((76000, 32000, 13500)):
            generate(who, i, count)
