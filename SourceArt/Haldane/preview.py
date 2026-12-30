"""Create a packed Blender material preview. Only the clean rig goes through FBX."""

import sys
from pathlib import Path

import bpy
import numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "Family"))
from portraits import FITS

art = here / "art"
fit = FITS["Haldane"]


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0., 1.)
    return t * t * (3. - 2. * t)


def project(mesh, fit=fit, name="Haldane"):
    # Interpolate the rest-space masks at mesh points for preview. In the game
    # these expressions are evaluated per pixel in the existing body material.
    co = np.empty((len(mesh.vertices), 3), np.float32)
    mesh.vertices.foreach_get("co", co.ravel())
    x, depth, z = co.T
    depth = -depth
    x = 512 + x * (1024 / fit.span)
    y = 512 + (fit.height - z) * (1024 / fit.span)
    a, b, c, e = fit.depth
    dx, dy = x - fit.centre[0], y - fit.centre[1]
    rx, ry = fit.radius
    u, v, half = fit.eyes
    eye = abs(x-u) - half
    eye_target = (556, 450) if name == "Wick" else (514, 345) if name == "Odell" else (u, v)
    band = 1 - smooth(.55, 1.12, np.hypot((x-eye_target[0]) / 240, (y-eye_target[1]) / 89))
    iris = 1 - smooth(.55, 1, np.hypot(eye / 110, (y-v) / 79))
    extent = (abs(dx/rx)**2.75 + abs(dy/ry)**2.75)**(1/2.75)
    face = smooth(*fit.hairline, y) * (1 - smooth(c, e, depth))
    paint = (1 - smooth(.72, .985, extent)) * smooth(a, b, depth) * face * (.84 + .16*iris)
    if name == "Haldane":
        paint *= 1 - smooth(765, 895, y) * (1 - smooth(8.5, 10.35, depth))
        assert paint.max() > .98 and not np.any(paint[z < 155])
    front = depth - a + 4.8
    inside = (1 - smooth(.75, 1, np.hypot((dx/(rx+29))**2, (dy/(ry+24))**2))) * smooth(3.8, 8, front) * face
    edge = (1 - smooth(.72, 1.1, np.hypot(dx/393, dy/511))) * smooth(-2.1, 3.7, front) * face
    side = edge * (1 - inside)
    skin = np.maximum(inside, edge) * (1 - smooth(*fit.chin, y))
    lids = 1 - smooth(.52, 1.1, np.hypot(eye / 104, (y-v) / 49))
    spec = .5 - (.18 + .15*side) * skin * (1 - .96*lids)
    spec += (.12 - spec) * skin * lids

    def add(name, *channels):
        data = np.stack(channels, axis=1).astype('f')
        attr = mesh.attributes.new(name=name, type="FLOAT_VECTOR", domain="POINT")
        attr.data.foreach_set("vector", data.ravel())

    tx, ty = x + fit.eye_shift[0]*band, y + fit.eye_shift[1]*band
    if name == "Odell":
        nose = (1 - smooth(.65, 1., np.hypot((x-509)/106, (y-509)/73)))
        nose *= smooth(10.38, 11.47, depth) * (1 - smooth(13.88, 14.48, depth))
        rim = smooth(457, 513, y) * (1 - smooth(538, 563, y)) * nose
        tx += rim * (3.55 + .111 * (x-509))
        ty += rim * (-6.1 - .7 * smooth(-13, 38, x-509))
    add("LF_FaceUV", tx/1024, 1 - ty/1024, np.zeros_like(x))
    add("LF_Paint", paint, skin * (1 - .88*lids), .58 + .12*side)
    add("LF_Skin", 1 - skin, spec, 1 - (1 - fit.normal_strength) * skin)
    mesh.update()


def material(mat, fit=fit, name="Haldane", folder=art):
    tree = mat.node_tree
    names = tree.nodes
    link = tree.links.new

    def node(kind, label, x, y):
        n = names.new("ShaderNode" + kind)
        n.name = n.label = label
        n.location = (x, y)
        return n

    def attribute(key, x, y):
        n = node("Attribute", key, x, y)
        n.attribute_name = key
        return n.outputs["Vector"]

    def parts(key, y):
        n = node("SeparateXYZ", key[3:] + " channels", -710, y)
        link(attribute(key, -955, y), n.inputs[0])
        return n.outputs

    def math(op, label, x, y, a, b):
        n = node("Math", label, x, y)
        n.operation = op
        link(a, n.inputs[0])
        link(b, n.inputs[1])
        return n.outputs[0]

    def mix(label, x, y, t, a, b):
        n = node("MixRGB", label, x, y)
        link(t, n.inputs[0])
        link(a, n.inputs[1])
        link(b, n.inputs[2])
        return n.outputs["Color"]

    for key, pos in {
        "Principled BSDF": (470, 410), "Material Output": (820, 410),
        "Image Texture": (-460, 1200), "Image Texture.001": (-995, 145),
        "Separate Color": (-690, 110), "Image Texture.002": (-660, -540), "Normal Map": (130, -510)
    }.items():
        names[key].location = pos

    paint, matte, floor = parts("LF_Paint", 515)
    metal, spec, strength = parts("LF_Skin", -265)
    label = f"T_{name}_Face"
    face = node("TexImage", name + " portrait", -690, 875)
    face.image = bpy.data.images.load(str(folder / (label + ".png")), check_existing=False)
    face.image.name = label
    face.image.colorspace_settings.name = "sRGB"
    face.image.pack()
    face.image.filepath = "//" + label + ".png"
    face.extension = "EXTEND"
    link(attribute("LF_FaceUV", -955, 875), face.inputs["Vector"])
    tone = node("MixRGB", "Match the body", -315, 865)
    tone.blend_type = "MULTIPLY"
    tone.inputs[0].default_value = 1.
    link(face.outputs["Color"], tone.inputs[1])
    tone.inputs[2].default_value = (*fit.tint, 1.)
    bsdf = names["Principled BSDF"].inputs
    base = names["Image Texture"].outputs["Color"]
    masks = names["Separate Color"].outputs
    link(mix("Face over body", 15, 780, paint, base, tone.outputs["Color"]), bsdf["Base Color"])
    rough = masks["Green"]
    soft = math("MAXIMUM", "Cheek roughness", -400, 334, rough, floor)
    link(mix("Preserve lids", -80, 352, matte, rough, soft), bsdf["Roughness"])
    link(math("MULTIPLY", "Keep metal off skin", -400, 82, masks["Blue"], metal), bsdf["Metallic"])
    link(spec, bsdf["Specular IOR Level"])
    link(strength, names["Normal Map"].inputs["Strength"])
    return face.image


def camera():
    # Keep the original full-length camera available in the same scene.
    from mathutils import Vector
    scene = bpy.context.scene
    lens = bpy.data.cameras.new("Close-up")
    lens.lens = 85.
    lens.clip_end = 1000.
    shot = bpy.data.objects.new("Haldane close-up", lens)
    scene.collection.objects.link(shot)
    shot.location = (25., -122., 155.)
    shot.rotation_euler = (Vector((0., -4., 162.8)) - shot.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = shot
    scene.render.resolution_x = scene.render.resolution_y = 1440
    scene.render.resolution_percentage = 100
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 36
    scene.view_settings.exposure -= 1.45
    scene.cycles.use_denoising = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = "//Haldane_preview.png"


def build():
    assert bpy.app.background
    bpy.ops.wm.open_mainfile(filepath=str(art / "Haldane.blend"), load_ui=False, use_scripts=False)
    meshes = [o.data for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("SK_Haldane")]
    assert len(meshes) == 3
    for mesh in meshes:
        project(mesh)
    material(bpy.data.materials["M_Gunslinger"])
    camera()
    bpy.context.preferences.filepaths.save_version = 0
    dest = str(art / "Haldane_Lookdev.blend")
    bpy.ops.wm.save_as_mainfile(filepath=dest, compress=True)
    bpy.ops.wm.open_mainfile(filepath=dest, load_ui=False, use_scripts=False)
    assert bpy.context.scene.camera.name == "Haldane close-up"
    assert bpy.data.images["T_Haldane_Face"].packed_file
    for obj in bpy.data.objects:
        if obj.type == "MESH" and obj.name.startswith("SK_Haldane"):
            assert all(key in obj.data.attributes for key in ("LF_FaceUV", "LF_Paint", "LF_Skin"))
    assert all(link.is_valid for link in bpy.data.materials["M_Gunslinger"].node_tree.links)


if __name__ == "__main__":
    build()
