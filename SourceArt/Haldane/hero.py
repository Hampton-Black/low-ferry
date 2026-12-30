"""Import the three Haldane meshes using the original skeleton and 4K body maps."""

import json
import sys
from pathlib import Path

import unreal as u

if Path(u.Paths.get_project_file_path()).stem != "Wharf":
    raise RuntimeError("Use a scratch Wharf project with the three original body maps and the Haldane skeleton")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
art = project / "SourceArt" / "Haldane" / "art"
sys.path.insert(0, str(art.parents[1] / "Family"))
import portraits

dst = "/Game/Gunslinger"
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")


def save(asset):
    assert lib.save_loaded_asset(asset, False), asset.get_path_name()


def task(file):
    t = u.AssetImportTask()
    t.filename = str(file)
    t.destination_path = dst
    t.automated = True
    t.save = False
    t.replace_existing = False
    return t


def paint():
    # The body normal is already DirectX. Reuse the three 4K imports untouched.
    assert not lib.does_asset_exist(dst + "/M_Gunslinger")
    material = tools.create_asset("M_Gunslinger", dst, u.Material, u.MaterialFactoryNew())
    material.set_editor_property("used_with_skeletal_mesh", True)

    def body(suffix, sampler, y):
        tex = lib.load_asset(dst + "/T_Gunslinger_" + suffix)
        assert tex and (sampler != "NORMAL" or not tex.get_editor_property("flip_green_channel"))
        sample = mel.create_material_expression(material, u.MaterialExpressionTextureSample, -975, y)
        sample.set_editor_property("texture", tex)
        sample.set_editor_property("sampler_type", getattr(u.MaterialSamplerType, "SAMPLERTYPE_" + sampler))
        return sample

    base = body("BaseColor", "COLOR", -850)
    masks = body("Masks", "MASKS", 20)
    normal = body("Normal_DX", "NORMAL", 680)

    source = art / "T_Haldane_Face.png"
    assert source.is_file() and not lib.does_asset_exist(dst + "/" + source.stem)
    t = task(source)
    t.factory = u.TextureFactory()
    tools.import_asset_tasks([t])
    tex, = [v for v in t.get_objects() if isinstance(v, u.Texture2D)]
    assert tex.get_name() == source.stem
    portraits.setup_texture(tex)
    save(tex)
    sample = mel.create_material_expression(material, u.MaterialExpressionTextureSample, -975, -540)
    sample.set_editor_property("texture", tex)
    sample.set_editor_property("sampler_type", u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    portraits.portrait(material, "Haldane", base, normal, masks, sample, None)
    mel.layout_material_expressions(material)
    save(material)
    return material


def hero():
    name = "Haldane"
    skeleton = lib.load_asset(dst + "/SK_Haldane_Skeleton")
    assert skeleton and not lib.does_asset_exist(dst + "/SK_Haldane")
    mat = paint()
    label = "SK_" + name
    t = task(art / (label + ".fbx"))
    ui = u.FbxImportUI()
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_as_skeletal = True
    ui.import_mesh = True
    ui.skeleton = skeleton
    ui.import_textures = ui.import_materials = ui.import_animations = False
    ui.create_physics_asset = False
    data = ui.skeletal_mesh_import_data
    data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    data.convert_scene = True
    data.force_front_x_axis = False
    data.import_mesh_lods = False
    t.options = ui
    tools.import_asset_tasks([t])
    mesh = next(o for o in t.get_objects() if isinstance(o, u.SkeletalMesh))
    assert mesh.get_name() == label
    sk = mesh.get_editor_property("skeleton")
    assert sk and sk == skeleton
    comp = u.SkeletalMeshComponent()
    comp.set_skeletal_mesh_asset(mesh)
    bounds = mesh.get_imported_bounds()
    assert abs(bounds.box_extent.z * 2 - 187) < 1
    assert all(
        comp.get_bone_index(n) >= 0
        for n in ("pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r", "ik_foot_root")
    )
    se = u.get_default_object(u.SkeletalMeshEditorSubsystem)
    slots = mesh.get_editor_property("materials")
    assert len(slots) == 1
    row = slots[0]
    row.material_interface = mat
    row.material_slot_name = "M_Gunslinger"
    slots[0] = row
    mesh.set_editor_property("materials", slots)
    for level, screen in ((1, 0.42), (2, 0.18)):
        path = art / (label + f"_LOD{level}.fbx")
        assert path.is_file(), str(path)
        assert se.import_lod(mesh, level, str(path)) == level
        se.set_lod_properties(mesh, level, {"ScreenSize": f"(Default={screen})"})
    assert se.get_lod_count(mesh) == 3
    assert mesh.get_editor_property("materials")[0].material_interface == mat
    assert all(se.get_num_sections(mesh, i) == 1 for i in range(3))
    save(mesh)
    return dict(
        mesh=mesh.get_path_name(),
        skeleton=sk.get_path_name(),
        height_cm=bounds.box_extent.z * 2,
        bones=comp.get_num_bones(),
        verts=[se.get_num_verts(mesh, i) for i in range(3)],
    )


info = hero()
assert info["bones"] == 89 and info["verts"] == [60974, 30582, 15270], info
(project / "Saved/haldane.json").write_text(json.dumps(info, indent=2))
u.log("HALDANE OK " + str(info))
