"""Open each finished rig from disk and check every LOD in a background Blender."""

import json
import os
from pathlib import Path

import bpy
import numpy as np

if not bpy.app.background:
    raise RuntimeError("Open the saved files in a separate background process.")
base = Path(__file__).resolve().parent
group = os.environ.get("LF_CAST", "bar")
actors = json.loads((base / "cast.json").read_text())[group]
art = base / "art"


def verify(obj, rig):
    mesh = obj.data
    assert len(mesh.materials) == 1 and len(mesh.uv_layers) == 1
    assert obj.find_armature() == rig
    assert len(mesh.loops) == 3 * len(mesh.polygons)
    assert len(mesh.uv_layers.active.data) == len(mesh.loops)
    xyz = np.empty((len(mesh.vertices), 3), np.float32)
    mesh.vertices.foreach_get("co", xyz.ravel())
    uv = np.empty((len(mesh.loops), 2), np.float32)
    mesh.uv_layers.active.data.foreach_get("uv", uv.ravel())
    assert np.isfinite(xyz).all() and np.isfinite(uv).all()
    tri = np.empty((len(mesh.polygons), 3), np.int32)
    mesh.loops.foreach_get("vertex_index", tri.ravel())
    p, q, r = xyz[tri].transpose(1, 0, 2)
    assert np.all(np.linalg.norm(np.cross(q - p, r - p), axis=1) > 1.0e-9)
    edges = np.vstack((tri[:, :2], tri[:, 1:], tri[:, [2, 0]]))
    # Each edge must appear twice, once in each direction.
    key = np.sort(edges.astype(np.int64), axis=1) @ np.array([len(xyz), 1])
    ids = np.argsort(key)
    assert (key[ids[::2]] == key[ids[1::2]]).all()
    assert (key[ids[1:-1:2]] != key[ids[2::2]]).all()
    assert (edges[ids[::2]] == edges[ids[1::2], ::-1]).all()
    weights = [sum(g.weight for g in v.groups) for v in mesh.vertices]
    influences = [len(v.groups) for v in mesh.vertices]
    assert max(influences) <= 4 and min(influences) >= 1
    assert np.max(np.abs(np.asarray(weights) - 1.0)) < 1.0e-5
    assert all(rig.data.bones.get(g.name) for g in obj.vertex_groups)
    # Read back the edited positions and weights from the saved scene at every LOD.
    with np.load(art / "closeups.npz", allow_pickle=False) as edits:
        assert [g.name for g in obj.vertex_groups] == edits["bones"].tolist()
        ids = edits[obj.name + "_index"]
        assert np.allclose(xyz[ids], edits[obj.name + "_to"], rtol=0, atol=0.0001)
        expected = edits[obj.name + "_weights"]
        actual = np.zeros_like(expected)
        for row, i in enumerate(ids):
            for g in mesh.vertices[int(i)].groups:
                actual[row, g.group] = round(g.weight * 255)
        assert np.array_equal(actual, expected)
    print(obj.name, len(xyz), "vertices", len(tri), "triangles", max(influences), "influences", flush=True)


for actor in actors:
    bpy.ops.wm.open_mainfile(filepath=str(art / f"{actor}.blend"))
    scene = bpy.context.scene
    (rig,) = [o for o in scene.objects if o.type == "ARMATURE"]
    assert len(rig.data.bones) == 88  # FBX exports the armature object as the 89th, root.
    images = [i for i in bpy.data.images if i.source == "FILE"]
    assert len(images) == 3
    assert all(i.packed_file and tuple(i.size) == (2048, 2048) for i in images)
    # Unreal builds a streamable 2K texture from this separate projection.
    face = bpy.data.images.load(str(art / f"T_{actor}_Face.png"), check_existing=False)
    assert face.size[0] == face.size[1] and face.size[0] >= 1024
    bpy.data.images.remove(face)
    models = [o for o in scene.objects if o.type == "MESH"]
    assert len(models) == 3
    for obj in models:
        verify(obj, rig)

print("Family source verified", flush=True)
