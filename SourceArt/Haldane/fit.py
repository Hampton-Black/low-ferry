"""Settle the beard edge and rebind the lower face on the existing Haldane mesh and export its three LODs."""

import sys
from pathlib import Path

import bpy
import numpy as np

here = Path(__file__).resolve().parent
art = here / "art"
sys.path.insert(0, str(here.parent / "Family"))
import bindpose

levels = (("SK_Haldane", 47602, 95444), ("SK_Haldane_LOD1", 21894, 44028), ("SK_Haldane_LOD2", 9928, 20096))


def read_mesh(obj):
    mesh = obj.data
    xyz = np.empty((len(mesh.vertices), 3), np.float32)
    mesh.vertices.foreach_get("co", xyz.ravel())
    triangles = np.empty((len(mesh.polygons), 3), np.int32)
    mesh.loops.foreach_get("vertex_index", triangles.ravel())
    assert len(mesh.uv_layers) == len(mesh.materials) == 1
    uv = np.empty((len(mesh.loops), 2), np.float32)
    mesh.uv_layers.active.data.foreach_get("uv", uv.ravel())
    weights = np.zeros((len(xyz), len(obj.vertex_groups)), np.float32)
    for vertex in mesh.vertices:
        for slot in vertex.groups:
            weights[vertex.index, slot.group] = slot.weight
    assert np.allclose(weights.sum(1), 1., atol=1.e-6, rtol=0.)
    assert np.max(np.count_nonzero(weights, axis=1)) <= 4
    return xyz, triangles, uv, weights


def correct(obj, edits, before):
    name = obj.name
    bones = [group.name for group in obj.vertex_groups]
    assert bones == edits["bones"].tolist()
    rows = edits[name + "_index"].astype(int)
    assert np.array_equal(before[0][rows], edits[name + "_xyz"])
    assert np.array_equal(before[-1][rows], edits[name + "_base"])
    packed = edits[name + "_weights"]
    assert np.all(packed.sum(1) == 255) and (packed > 0).sum(1).max() <= 4
    expected = before[-1].copy()
    expected[rows] = packed.astype(np.float32) / 255.
    for group in obj.vertex_groups:
        idx = group.index
        changes = packed[:, idx]
        original = rows[before[-1][rows, idx] > 0]
        if len(original):
            group.remove(original.tolist())
        for value in np.unique(changes[changes > 0]):
            group.add(rows[changes == value].tolist(), int(value) / 255., "REPLACE")
    # A small contour correction is independent of the skin changes. Leave the
    # existing four weights alone where only the shape of the beard was touched.
    indices = edits[name + "_edge"].astype(int)
    xyz = before[0].copy()
    assert np.array_equal(xyz[indices], edits[name + "_from"])
    xyz[indices] = edits[name + "_to"]
    assert np.linalg.norm(xyz - before[0], axis=1).max() <= .159
    obj.data.vertices.foreach_set("co", xyz.ravel())
    obj.data.update()
    return (xyz, before[1], before[2], expected)


def export(obj, armature, bind):
    # The material slot, axes, unit scale and armature match the original motion clips.
    output = art / (obj.name + ".fbx")
    bpy.ops.object.select_all(action="DESELECT")
    armature.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = armature
    assert obj.active_material.name == "M_Gunslinger"
    material = obj.active_material
    material.name = "M_Gunslinger_PBR"
    marker = bpy.data.materials.new("M_Gunslinger")
    obj.data.materials[0] = marker
    result = bpy.ops.export_scene.fbx(
        filepath=str(output), check_existing=False, use_selection=True, object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.,
        apply_scale_options="FBX_SCALE_NONE", axis_forward="-Y", axis_up="Z", use_space_transform=True,
        use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=True, use_triangles=True,
        bake_anim=False, embed_textures=False, path_mode="STRIP", use_custom_props=False,
    )
    assert "FINISHED" in result
    obj.data.materials[0] = material
    bpy.data.materials.remove(marker)
    material.name = "M_Gunslinger"
    bindpose.finish(output, bind)


def build():
    assert bpy.app.background
    with np.load(art / "jaw.npz", allow_pickle=False) as edits:
        bpy.ops.wm.open_mainfile(filepath=str(art / "Haldane_Base.blend"), load_ui=False, use_scripts=False)
        armature = bpy.data.objects["root"]
        original = armature.data.pose_position
        armature.data.pose_position = "REST"
        assert len(armature.data.bones) == 88
        expected = {}
        for name, count, faces in levels:
            obj = bpy.data.objects[name]
            layer, = obj.users_collection
            hidden = layer.hide_viewport, layer.hide_render
            layer.hide_viewport = layer.hide_render = False
            bpy.context.view_layer.update()
            obj.hide_set(False)
            assert obj.parent == armature and len(obj.data.vertices) == count and len(obj.data.polygons) == faces
            expected[name] = correct(obj, edits, read_mesh(obj))
            bpy.context.view_layer.update()
            export(obj, armature, edits["links"])
            layer.hide_viewport, layer.hide_render = hidden

        armature.data.pose_position = original
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action="DESELECT")
        obj = bpy.data.objects["SK_Haldane"]
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.context.preferences.filepaths.save_version = 0
        output = art / "Haldane.blend"
        bpy.ops.wm.save_as_mainfile(filepath=str(output), compress=True)
        bpy.ops.wm.open_mainfile(filepath=str(output), load_ui=False, use_scripts=False)
        for name, values in expected.items():
            obj = bpy.data.objects[name]
            assert obj.parent == bpy.data.objects["root"]
            assert all(np.array_equal(x, y) for x, y in zip(values, read_mesh(obj))), name
            print(name, "verified", len(edits[name + "_index"]), "reweighted and", len(edits[name + "_edge"]), "reshaped vertices")
        assert sum(bool(image.packed_file) for image in bpy.data.images if image.name.startswith("T_Gunslinger")) == 3


if __name__ == "__main__":
    build()
