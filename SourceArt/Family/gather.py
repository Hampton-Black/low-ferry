"""Unpack the selected H3.5 GLBs into Blender. No changes to the user's open scene."""

import json
import os
from pathlib import Path

import bpy
import numpy as np

base = Path(__file__).resolve().parent
group = os.environ.get("LF_CAST", "bar")
actors = json.loads((base / "cast.json").read_text())[group]
art = base / "art"
assert bpy.app.background
for name in actors:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.import_scene.gltf(
        filepath=str(art / (name + ".glb")), import_pack_images=True, merge_vertices=False
    )
    bpy.context.view_layer.update()
    (obj,) = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    m = obj.data
    m.transform(obj.matrix_world)
    obj.matrix_world.identity()
    m.update()

    def data(seq, prop, size, dtype=np.float32):
        a = np.empty((len(seq), size), dtype=dtype)
        seq.foreach_get(prop, a.ravel())
        return a

    p = data(m.vertices, "co", 3)
    p[:, 2] -= np.min(p[:, 2])
    p = p[:, [1, 0, 2]].copy()
    p[:, 1] *= -1
    p *= 194 / np.ptp(p[:, 2])
    idx = data(m.loops, "vertex_index", 1, np.int32).ravel()
    uv0 = data(m.uv_layers.active.data, "uv", 2)
    uv = np.zeros((len(p), 2), np.float32)
    uv[idx] = uv0
    nor = np.zeros_like(p)
    nor[idx] = data(m.corner_normals, "vector", 3)[:, [1, 0, 2]]
    nor[:, 1] *= -1
    assert np.allclose(uv[idx], uv0)
    print("GLB", name, len(p), len(m.polygons), p.min(0), p.max(0), flush=True)
    for image in bpy.data.images:
        if image.packed_file:
            stem = {"Color": "Color", "NormalGL": "Normal", "ORM": "Masks"}[image.name.split("_")[0]]
            suffix = ".png" if image.file_format == "PNG" else ".jpg"
            (art / ("T_" + name + "_" + stem + suffix)).write_bytes(image.packed_file.data)
            print(stem, tuple(image.size))
    np.savez(base / (name + ".npz"), pts=p, idx=idx.reshape(-1, 3), uv=uv, nrm=nor)
    bpy.ops.wm.save_as_mainfile(filepath=str(base / (name + "_source.blend")), compress=True)
