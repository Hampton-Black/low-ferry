"""Fitted brow arcs, shared by the Blender studies and Unreal vertex deformation."""

# Portrait pixels above each pupil, then the half-width and half-height.
GUIDE = {
    "Wick":    (52, 53, 132, 65),
    "Odell":   (50, 52, 137, 67),
    "Bray":    (72, 71, 142, 78),
    "Nat":     (83, 89, 121, 63),
    "Ines":    (89, 92, 143, 81),
    "Teague":  (48, 48, 139, 64),
    "Tobiah":  (74, 67, 137, 68),
    "Jubal":   (76, 71, 144, 75),
    "Hester":  (73, 79, 142, 76),
    "Haldane": (47, 45, 138, 61),
}


def arcs(name, fit, centres):
    right, left, width, height = GUIDE[name]
    scale = fit.span/1254.
    dx, dy = [v*1254./1024. for v in fit.eye_shift]
    result = {"ArcScale": (1./(width*scale), 1./(height*scale), fit.depth[0])}
    for side, (x, y, _), rise, shift in zip(("R","L"), centres, (right,left), (9.,-9.)):
        z = fit.height - (y - dy - 627.) * scale
        result["Arc"+side] = ((x - dx - 627. + shift)*scale, z + rise*scale, z + 25.*scale)
    return result

def deltas(base, mask):
    """Displacement per centimetre in Blender's native axes. See brows.hlsl."""
    import numpy as np
    def smooth(a, b, x):
        t = np.clip((x-a)/(b-a), 0., 1.)
        return t*t*(3.-2.*t)

    x, y, z = base.T
    sx, sz, start = mask["ArcScale"]
    skin = smooth(start, start+1.85, -y) * (1.-smooth(14.5, 15.6, -y))
    for side, sign in (("R",-1.), ("L",1.)):
        cx, cz, pin = mask["Arc"+side]
        u = (x-cx)*sx
        v = (z-cz)*sz - sign*u*.29
        influence = skin * (1.-smooth(.07, 1., u*u+v*v)) * smooth(pin, cz, z)
        yield side, influence[:,None] * np.array((sign*.29, 0., 1.), dtype=np.float32)
