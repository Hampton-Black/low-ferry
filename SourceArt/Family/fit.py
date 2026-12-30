"""Fit a shared rest pose, bind up to four influences and write the three LODs."""

import json
import os
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

assert bpy.app.background
work = Path(__file__).resolve().parent
group = os.environ.get("LF_CAST", "bar")
actors = json.loads((work / "cast.json").read_text())[group]
art = work / "art"
sys.path.insert(0, str(work))
import bindpose


def bray_roughness(mat):
    # Match the soft mask in family.py. Blender measures V from the bottom.
    tree = mat.node_tree
    surface = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
    roughness = surface.inputs["Roughness"]
    original = roughness.links[0].from_socket
    uv = tree.nodes.new("ShaderNodeUVMap")
    uv.location = (-1060, -70)
    uv.uv_map = "UVMap"
    radius = tree.nodes.new("ShaderNodeVectorMath")
    radius.operation = "DISTANCE"
    radius.location = (-860, -70)
    radius.inputs[1].default_value = (0.832, 1 - 0.804, 0)
    tree.links.new(uv.outputs["UV"], radius.inputs[0])
    fade = tree.nodes.new("ShaderNodeMapRange")
    fade.location = (-560, -75)
    fade.label = "Cheek highlights"
    fade.clamp = True
    for i, value in enumerate([0.053 * 0.8, 0.053, 0.52, 0.0], 1):
        fade.inputs[i].default_value = value
    tree.links.new(radius.outputs["Value"], fade.inputs[0])
    coat = tree.nodes.new("ShaderNodeMath")
    coat.operation = "MAXIMUM"
    coat.location = (-180, -55)
    tree.links.new(original, coat.inputs[0])
    tree.links.new(fade.outputs[0], coat.inputs[1])
    tree.links.new(coat.outputs[0], roughness)
    for node in tree.nodes:
        if node.type == "NORMAL_MAP" or (node.type == "TEX_IMAGE" and node.location.y < 0):
            node.location.y -= 220


def open_scene(name):
    bpy.ops.wm.open_mainfile(filepath=str(art / "template.blend"))
    s = bpy.context.scene
    a = next(o for o in s.objects if o.type == "ARMATURE")
    for o in list(s.objects):
        if o != a:
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)
    a.parent = None
    a.matrix_world = Matrix.Identity(4)
    a.name = "root"
    a.data.name = name + " | Mannequin"
    s.unit_settings.system = "METRIC"
    s.unit_settings.scale_length = 0.01
    bpy.context.view_layer.update()
    bpy.context.preferences.filepaths.save_version = 0
    for item in list(s.collection.children):
        if a.name in item.objects:
            item.name = "01  |  Skeleton"
    if name == "Nat":
        # Lower the belt and shoulders for the boy; rest axes stay compatible.
        bpy.context.view_layer.objects.active = a
        a.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        for bone in a.data.edit_bones:
            bone.use_connect = False
        for bone in a.data.edit_bones:
            z = bone.head.z
            shift = (
                0 if z < 12 else (-2.5 if z < 60 else (-8 if bone.name.startswith(("neck", "head")) else -5))
            )
            if bone.name.startswith(("ik_foot", "ik_hand_root", "center_of_mass", "interaction")):
                shift = 0
            bone.translate(Vector((0, 0, shift)))
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.context.view_layer.update()
    with bpy.data.libraries.load(str(work / (name + "_source.blend")), link=False) as (src, dst):
        dst.materials = src.materials[:1]
    mat = dst.materials[0]
    mat.name = "M_" + name
    if name == "Bray":
        bray_roughness(mat)
    meshes = []
    for i in range(3):
        src = np.load(work / (name + str(i) + ".npz"))
        label = "SK_" + name + (f"_LOD{i}" if i else "")
        mesh = bpy.data.meshes.new(label + "_Mesh")
        mesh.from_pydata(src["verts"].tolist(), [], src["faces"].tolist(), shade_flat=False)
        mesh.update()
        uvs = mesh.uv_layers.new(name="UVMap")
        uvs.data.foreach_set("uv", np.ascontiguousarray(src["tex"], dtype=np.float32).ravel())
        mesh.materials.append(mat)
        mesh.update()
        m = bpy.data.objects.new(label, mesh)
        meshes.append(m)
        c = bpy.data.collections.new("0" + str(i + 2) + f"  |  LOD{i}")
        s.collection.children.link(c)
        c.objects.link(m)
        m.parent = a
        mod = m.modifiers.new("Skin | " + name, "ARMATURE")
        mod.object = a
        mod.use_deform_preserve_volume = False
        for b in a.data.bones:
            m.vertex_groups.new(name=b.name)
    bpy.context.view_layer.update()
    return s, a, meshes


def export(m, a, path, fwd="-Y", up="Z", custom=False):
    bpy.ops.object.select_all(action="DESELECT")
    a.select_set(True)
    m.select_set(True)
    bpy.context.view_layer.objects.active = a
    mat = m.data.materials[0]
    label = mat.name
    mat.name = label + "_PBR"
    marker = bpy.data.materials.new(label)
    m.data.materials[0] = marker
    assert "FINISHED" in bpy.ops.export_scene.fbx(
        filepath=str(path),
        check_existing=False,
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        use_armature_deform_only=False,
        apply_unit_scale=True,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward=fwd,
        axis_up=up,
        use_space_transform=True,
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        use_tspace=True,
        use_triangles=True,
        bake_anim=False,
        embed_textures=False,
        path_mode="STRIP",
        use_custom_props=False,
    )
    m.data.materials[0] = mat
    bpy.data.materials.remove(marker)
    mat.name = label


def smooth(a, b, x):
    q = np.clip((x - a) / (b - a), 0, 1)
    return q * q * (3 - 2 * q)


def rotate(pts, start, end, bstart, bend):
    vec = Vector(end) - Vector(start)
    goal = Vector(bend) - Vector(bstart)
    R = np.array(vec.rotation_difference(goal).to_matrix())
    stretch = goal.length / vec.length
    d = np.array(vec.normalized())
    m = pts - start
    return (m + (stretch - 1) * np.outer(m @ d, d)) @ R.T + bstart


def col(t):
    return t[:, None]


def blend(A, B, w):
    return A + (B - A) * col(w)


def apply_closeup(label, positions, weights, bones):
    """Restore the painted jaw weights and the two approved sculpts on this reduction."""
    with np.load(art / "closeups.npz", allow_pickle=False) as edits:
        ids = edits[label + "_index"]
        source = edits[label + "_from"]
        target = edits[label + "_to"]
        paint = edits[label + "_weights"]
        # A different simplification or bind pose invalidates vertex indices.
        if list(bones) != edits["bones"].tolist() or ids.max() >= len(positions) or not np.allclose(
            positions[ids], source, rtol=0, atol=0.0001
        ):
            raise ValueError(f"{label} has changed. Refit the close-up edits to the new mesh.")
        assert np.all(paint.sum(axis=1) == 255) and np.all((paint > 0).sum(axis=1) <= 4)
        moved = np.any(source != target, axis=1)
        positions[ids[moved]] = target[moved]
        weights[ids] = paint


def fmesh(m, a, name):
    mesh = m.data
    pts = np.zeros((len(mesh.vertices), 3), dtype=np.float32)
    mesh.vertices.foreach_get("co", pts.ravel())
    pts = pts.astype("f8")
    x, y, z = pts.T
    ax = np.abs(x)
    sign = np.where(x >= 0, 1.0, -1.0)
    nb = [b.name for b in a.data.bones]
    bhead = {b.name: np.array(b.head_local) for b in a.data.bones}
    weight = np.zeros((len(pts), len(nb)))
    ed = np.empty((len(mesh.edges), 2), np.int32)
    mesh.edges.foreach_get("vertices", ed.ravel())
    i, j = np.r_[ed[:, 0], ed[:, 1]], np.r_[ed[:, 1], ed[:, 0]]
    w = 1.0 / np.clip(np.linalg.norm(pts[i] - pts[j], axis=1), 0.28, 2)
    w = w / np.bincount(i, weights=w, minlength=len(x))[i]

    def relax(mask, n, fac=0.64):
        for k in range(n):
            mask = mask * (1 - fac) + fac * np.bincount(i, weights=w * mask[j], minlength=len(x))
        return np.clip(mask, 0, 1)

    def add(n, w):
        weight[:, nb.index(n)] += np.maximum(0.0, w)

    # Boundaries measured on the cloth and skin, in each source's normalized 194 cm frame.
    shoulders, elbows, wrists, tips, edge, leg_x, leg_y = {
        "Bray": (
            [19, 1, 151],
            [30, 1, 124],
            [41.5, -7, 103],
            [44, -11, 83],
            [30, 26, 20, 18.6, 18, 19.3, 20.4],
            [18, 15],
            [5, 3, -1],
        ),
        "Teague": (
            [21, 1, 152],
            [34, 1, 124],
            [44, -9, 104],
            [49, -16, 84],
            [33, 27, 23, 22, 22.4, 23, 23],
            [20, 16],
            [6, 3, 1],
        ),
        "Ines": (
            [19, 2, 151],
            [31.4, 3, 124],
            [44, -2.7, 102],
            [52.5, -6.6, 83.3],
            [31, 24, 19, 18.5, 18.7, 19, 19.5],
            [16, 13],
            [4, 2, 0],
        ),
        "Wick": (
            [20, 2, 150],
            [32, 2, 123],
            [43, 0, 102],
            [52, -2.7, 79.6],
            [30, 25, 23.4, 22.5, 22, 21, 20.8],
            [15, 13],
            [6, 5, 1],
        ),
        "Tobiah": (
            [18.9, 2.9, 149.7],
            [31.4, 0, 123.8],
            [42.8, -7.5, 99],
            [47.1, -12.4, 77.3],
            [29.6, 24, 21.3, 20, 19.1, 19, 19.7],
            [15.5, 14],
            [5.3, 1.1, -1],
        ),
        "Jubal": (
            [21.9, 2.8, 153],
            [33.4, 5.1, 125],
            [42.7, -2.5, 100],
            [45.1, -7.1, 79],
            [32, 26, 23.9, 23.5, 23.1, 23, 23],
            [17, 14.5],
            [8.2, 4.7, -.1],
        ),
        "Hester": (
            [19.8, -1.7, 152],
            [31.9, -4.3, 124],
            [41.8, -15.5, 100.8],
            [45.5, -21.9, 81.1],
            [32, 25.4, 20.5, 19.6, 18.9, 18.6, 19.8],
            [14, 12.3],
            [1.5, 0.7, -4.6],
        ),
        "Odell": (
            [20.7, 3.1, 151.2],
            [31.3, 4.7, 124.8],
            [39.9, -3.4, 98.2],
            [42.8, -8.1, 80.6],
            [29.7, 24.6, 22.8, 21.4, 20.6, 20.7, 21],
            [16.9, 14.5],
            [4.3, 4.6, .7],
        ),
        "Nat": (
            [18, 2, 146],
            [30, 0, 121],
            [41, -10, 100],
            [46, -14, 83],
            [29, 22, 19, 18.1, 18.4, 19, 21],
            [14.5, 13],
            [2, 0, -2],
        ),
    }[name]
    kid = name == "Nat"
    delta = 5 if kid else 0
    boundary = np.interp(z, [100, 116, 124, 131, 136, 142, 150], edge)
    band = np.interp(z + delta, [0, 123, 131, 138, 145, 152, 160, 200], [2, 2, 1.3, 3.4, 6, 7, 7, 7])
    arm = smooth(boundary - band, boundary + band, ax) * smooth(164, 152, z + delta)
    if name == "Hester":
        # The apron flares wider than her shoulders. No part of the hem should
        # follow the fingers, even where the outline crosses a wrist in front view.
        arm *= smooth(75, 80, z)
    arm = relax(arm, 7)
    base = pts.copy()
    base[:, 2] = np.interp(z, [0, 9, 53, 98, 121, 151, 162, 194], [0, 8.4, 50.25, 94, 115.5, 144.5, 155, 187])
    base[:, 1] -= np.interp(
        z, [0, 10, 52, 98, 142, 180], [leg_y[0] - 1, leg_y[0] - 1, leg_y[1] + 2.6, leg_y[2] + 2.3, 0.4, 0]
    )
    base[:, 0] -= (
        sign
        * np.interp(z, [0, 10, 53, 93, 110], [leg_x[0] - 14, leg_x[0] - 14, leg_x[1] - 12.3, 0.6, 0])
        * smooth(0, 8, ax)
    )
    if name == "Hester":
        base[:, 1] += np.interp(z, [35, 100, 140, 178], [0, .7, 3.85, 3.95])
    q = pts.copy()
    q[:, 0] = ax
    shoulder, elbow, wrist = map(np.array, (shoulders, elbows, wrists))
    target = [bhead[n + "_l"] for n in ("upperarm", "lowerarm", "hand")]
    ua = rotate(q, shoulder, elbow, target[0], target[1])
    fa = rotate(q, elbow, wrist, target[1], target[2])
    hand = rotate(q, wrist, tips, target[2], [52.6, -24.5, 89.8 - delta])
    el = smooth(elbow[2] + 7, elbow[2] - 7, z - (ax - elbow[0]) * 0.42)
    wr = smooth(wrist[2] + 3.8, wrist[2] - 3.6, z - (ax - wrist[0]) * 0.33)
    armp = blend(blend(ua, fa, el), hand, wr)
    armp[:, 0] *= sign
    new = blend(base, armp, arm)
    # Keep a continuous belt and soften the thigh transition along the coat hem.
    leg = (1 - arm) * smooth(103 - delta, 86 - delta, z)
    leg *= smooth(0, 4, ax) + (1 - smooth(0, 4, ax)) * smooth(99, 85, z) * 0.8
    if name == "Hester":
        # One uninterrupted skirt in this stationary role. Anchor to the hips,
        # reserving the lower leg chains for the boots inside its bell.
        leg *= smooth(28, 17, z) * smooth(28, 22, np.hypot(x, y))
    leg = relax(leg, 5)
    trunk = np.clip(1 - leg - arm, 0, 1)
    spine = [
        ("pelvis", 100),
        ("spine_01", 106.5),
        ("spine_02", 113),
        ("spine_03", 121),
        ("spine_04", 133.5),
        ("spine_05", 150.7),
        ("neck_01", 161.7),
        ("neck_02", 166.7),
        ("head", 171.6),
    ]
    # Headwear and loose hair are anchored to the skull. Fade the neck into the collar.
    zz = z + delta + smooth(7, 13, y) * smooth(154, 166, z + delta) * 6.5 + smooth(145, 159, z) * 3 * kid
    if name in ("Hester", "Odell"):
        # Keep the jaw and the low bun with the skull through a turn to the road.
        zz += smooth(159, 168, z) * smooth(181, 170, z) * 3.7
    cl = smooth(134, 153, z + delta) * smooth(166, 151, z + delta) * smooth(4.5, 19, ax) * 0.77
    for h, (n, cent) in enumerate(spine):
        f = (smooth(spine[h - 1][1], cent, zz) if h else 1.0) * (
            1 - smooth(cent, spine[h + 1][1], zz) if h + 1 < len(spine) else 1.0
        )
        add(n, trunk * (1 - cl) * f)
    for side, mask in [("l", x >= 0), ("r", x < 0)]:
        suf = "_" + side
        add("clavicle" + suf, trunk * cl * mask)
        lm = leg * mask
        calf = smooth(62, 45, z + delta * 0.5 + np.clip(y, -10, 10) * 0.18)
        ankle = smooth(16.4, 5.2, z - 0.16 * y)
        toe = smooth(-7, -17, base[:, 1]) * smooth(10, 3, z)
        add("thigh" + suf, lm * (1 - calf))
        add("calf" + suf, lm * calf * (1 - ankle))
        add("foot" + suf, lm * calf * ankle * (1 - toe))
        add("ball" + suf, lm * calf * ankle * toe)
        am = arm * mask
        add("upperarm" + suf, am * (1 - el))
        add("lowerarm" + suf, am * el * (1 - wr))
        hm = am * el * wr
        # Weight separated thumb and supporting fingers softly so adjacent webs stay joined in locomotion.
        hx = armp[:, 0] * sign
        hy = armp[:, 1]
        hz = armp[:, 2] + delta
        thumb = smooth(49, 46, hx) * smooth(101, 97, hz) * smooth(-21, -24, hy)
        fingers = smooth(101, 97, hz) * (1 - thumb)
        add("hand" + suf, hm * (1 - thumb - fingers))
        t2 = smooth(101, 98, hz)
        t3 = smooth(99, 96, hz)
        for jnt, pct in enumerate([1 - t2, t2 * (1 - t3), t2 * t3]):
            add("thumb_0" + str(jnt + 1) + suf, hm * thumb * pct)
        d = np.array([-26.0, -24.0, -22.0, -20.0])
        mix = np.exp(-(((col(np.clip(hy, -34, -12)) - d) / 1.45) ** 2))
        mix /= mix.sum(axis=1, keepdims=True)
        for digit, n in enumerate(["index", "middle", "ring", "pinky"]):
            offset = [0.5, 0, 1, 2.4][digit]
            f2 = smooth(98 + offset, 95 + offset, hz)
            f3 = smooth(95 + offset, 92 + offset, hz)
            for jnt, pct in enumerate([1 - f2, f2 * (1 - f3), f2 * f3]):
                add(n + "_0" + str(jnt + 1) + suf, hm * fingers * mix[:, digit] * pct)
    # Smooth only the joint transitions on the actual connected surface.
    for k, n in enumerate(nb):
        if weight[:, k].max() > 0:
            count = 2 if n.startswith(("thumb", "index", "middle", "pinky", "ring", "hand")) else 5
            weight[:, k] = relax(weight[:, k], count, 0.57)
    if name == "Hester":
        # A wide triangle on a lower LOD can diffuse boot weights back up
        # the skirt during smoothing. Finish with the same falloff at all LODs.
        cloth = smooth(18, 30, z) * smooth(79, 73, z)
        weight *= col(1 - cloth)
        add("pelvis", cloth)
    # Keep deformation weights normalized and cap to four real influences, excluding helpers and IK targets.
    selected = np.argpartition(weight, -4, axis=1)[:, -4:]
    out = np.zeros_like(weight)
    np.put_along_axis(out, selected, np.take_along_axis(weight, selected, axis=1), axis=1)
    out[out < 0.005] = 0.0
    print(
        "prior to normalization",
        np.min(out.sum(axis=1)),
        np.sum(out.sum(axis=1) < 0.8),
        pts[out.sum(axis=1).argmin()],
    )
    assert np.all(out.sum(axis=1) > 0.48)
    out /= out.sum(axis=1, keepdims=True)
    # UE skinning uses conventional linear blends. Quantize to an exact 255-unit sum.
    quant = np.rint(out * 255).astype(np.int32)
    quant[np.arange(len(pts)), quant.argmax(axis=1)] += 255 - quant.sum(axis=1)
    apply_closeup(m.name, new, quant, nb)
    assert np.all(quant >= 0) and np.all(quant.sum(axis=1) == 255)
    if name == "Hester":
        hem = (z > 30) & (z < 73)
        assert np.all(quant[hem, nb.index("pelvis")] == 255)
    for k, n in enumerate(nb):
        values = quant[:, k]
        group = m.vertex_groups[n]
        for val in np.unique(values):
            if val:
                group.add(np.flatnonzero(values == val).tolist(), float(val) / 255, "REPLACE")
    mesh.vertices.foreach_set("co", np.ascontiguousarray(new, np.float32).ravel())
    mesh.update()
    # Rebuild smooth local normals for the fitted arms and the turned mesh.
    if mesh.has_custom_normals:
        mesh.normals_split_custom_set([(0, 0, 0)] * len(mesh.loops))
    mesh.update()
    bpy.context.view_layer.update()
    stats = dict(
        object=m.name,
        count=len(pts),
        faces=len(mesh.polygons),
        bones_used=int((quant.sum(axis=0) > 0).sum()),
        max_influences=int((quant > 0).sum(axis=1).max()),
        unweighted=int((quant.sum(axis=1) == 0).sum()),
        h=float(np.ptp(new[:, 2])),
        bounds=[new.min(axis=0).tolist(), new.max(axis=0).tolist()],
    )
    np.savez(work / (m.name + "_bind.npz"), new=new, pts=pts, weights=quant, bones=nb)
    print("FITTED", stats, flush=True)
    return stats


if __name__ == "__main__":
    result = []
    for name in actors:
        s, a, meshes = open_scene(name)
        for i, m in enumerate(meshes):
            result.append(fmesh(m, a, name))
            path = art / (m.name + ".fbx")
            export(m, a, path)
            with np.load(art / "closeups.npz", allow_pickle=False) as edits:
                bindpose.finish(path, edits["bind_Nat" if name == "Nat" else "bind_adult"])
        for o in meshes[1:]:
            o.users_collection[0].hide_viewport = True
            o.users_collection[0].hide_render = True
        a.show_in_front = False
        a.data.display_type = "STICK"
        bpy.ops.object.select_all(action="DESELECT")
        bpy.context.view_layer.objects.active = meshes[0]
        meshes[0].select_set(True)
        for screen in bpy.data.screens:
            for area in screen.areas:
                if area.type == "VIEW_3D":
                    v = area.spaces.active
                    v.overlay.show_overlays = False
                    v.region_3d.view_location = (0, 0, 94)
                    v.region_3d.view_distance = 305
                    v.region_3d.view_rotation = (0.701, 0.701, 0.09, 0.09)
                    v.clip_end = 10000
                    v.shading.color_type = "TEXTURE"
        bpy.ops.file.pack_all()
        bpy.ops.wm.save_as_mainfile(filepath=str(art / (name + ".blend")), compress=True)
    (art / ("binding.json" if group == "bar" else group + "_binding.json")).write_text(json.dumps(result, indent=2))
