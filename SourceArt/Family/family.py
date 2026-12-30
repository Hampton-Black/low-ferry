"""Build one group of actors and their materials in a blank Wharf project."""

import json
import os
import sys
from pathlib import Path

import unreal as u

if Path(u.Paths.get_project_file_path()).stem != "Wharf":
    raise RuntimeError("Use an empty scratch Wharf project")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
group = os.environ.get("LF_CAST", "bar")
actors = json.loads((project / "SourceArt" / "Family" / "cast.json").read_text())[group]
art = project / "SourceArt" / "Family" / "art"
sys.path.insert(0, str(art.parent))
import portraits

dst = "/Game/Family"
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


def texture(file, kind):
    t = task(art / file)
    t.factory = u.TextureFactory()
    tools.import_asset_tasks([t])
    tex = next(o for o in t.get_objects() if isinstance(o, u.Texture2D))
    assert tex.get_name() == Path(file).stem
    if kind == "FACE":
        portraits.setup_texture(tex)
    else:
        mode = {"COLOR": "TC_DEFAULT", "NORMAL": "TC_NORMALMAP", "MASKS": "TC_MASKS"}[kind]
        tex.set_editor_property("compression_settings", getattr(u.TextureCompressionSettings, mode))
        tex.set_editor_property("srgb", kind == "COLOR")
        tex.set_editor_property("flip_green_channel", kind == "NORMAL")
    save(tex)
    return tex


def bray_roughness(m, masks):
    # The export has near-mirror patches under both eyes. Feather the correction
    # inside the face's UV island so the brass, hat and coat keep their finish.
    uv = mel.create_material_expression(m, u.MaterialExpressionTextureCoordinate, -1160, 240)
    centre = mel.create_material_expression(m, u.MaterialExpressionConstant2Vector, -1160, 390)
    centre.set_editor_property("r", 0.832)
    centre.set_editor_property("g", 0.804)
    face = mel.create_material_expression(m, u.MaterialExpressionSphereMask, -930, 310)
    face.set_editor_property("attenuation_radius", 0.053)
    face.set_editor_property("hardness_percent", 80.0)
    assert mel.connect_material_expressions(uv, "", face, "A")
    assert mel.connect_material_expressions(centre, "", face, "B")
    floor = mel.create_material_expression(m, u.MaterialExpressionMultiply, -680, 310)
    floor.set_editor_property("const_b", 0.52)
    assert mel.connect_material_expressions(face, "", floor, "A")
    result = mel.create_material_expression(m, u.MaterialExpressionMax, -355, 100)
    assert mel.connect_material_expressions(masks, "G", result, "A")
    assert mel.connect_material_expressions(floor, "", result, "B")
    return result


def material(name, photo=False):
    m = tools.create_asset("M_" + name, dst, u.Material, u.MaterialFactoryNew())
    assert m

    def sample(file, kind, y):
        node = mel.create_material_expression(m, u.MaterialExpressionTextureSample, -670 if photo else -970, y)
        node.set_editor_property("texture", texture("T_" + name + file, kind))
        if kind == "FACE":
            kind = "COLOR"
        node.set_editor_property("sampler_type", getattr(u.MaterialSamplerType, "SAMPLERTYPE_" + kind))
        return node

    def prop(node, channel, key):
        assert mel.connect_material_property(node, channel, getattr(u.MaterialProperty, "MP_" + key))

    if photo:
        # A small amount of bounce keeps the old paper readable in the dark saloon.
        color = sample(".png", "COLOR", -220)
        prop(color, "", "BASE_COLOR")
        bounce = mel.create_material_expression(m, u.MaterialExpressionMultiply, -320, -60)
        bounce.set_editor_property("const_b", 0.29)
        assert mel.connect_material_expressions(color, "", bounce, "A")
        prop(bounce, "", "EMISSIVE_COLOR")
        m.set_editor_property("two_sided", True)
    else:
        m.set_editor_property("used_with_skeletal_mesh", True)
        base = sample("_Color.jpg", "COLOR", -850)
        normal = sample("_Normal.png", "NORMAL", 680)
        masks = sample("_Masks.jpg", "MASKS", 20)
        face = sample("_Face.png", "FACE", -510)
        portraits.portrait(m, name, base, normal, masks, face, bray_roughness)
    mel.layout_material_expressions(m)
    save(m)
    return m


def actor(name):
    mat = material(name)
    label = "SK_" + name
    t = task(art / (label + ".fbx"))
    ui = u.FbxImportUI()
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_as_skeletal = True
    ui.import_mesh = True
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
    assert sk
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
    row.material_slot_name = "M_" + name
    slots[0] = row
    mesh.set_editor_property("materials", slots)
    for level, screen in ((1, 0.41), (2, 0.18)):
        path = art / (label + f"_LOD{level}.fbx")
        assert path.is_file(), str(path)
        assert se.import_lod(mesh, level, str(path)) == level
        se.set_lod_properties(mesh, level, {"ScreenSize": f"(Default={screen})"})
    assert se.get_lod_count(mesh) == 3
    assert mesh.get_editor_property("materials")[0].material_interface == mat
    assert all(se.get_num_sections(mesh, i) == 1 for i in range(3))
    save(sk)
    save(mesh)
    return dict(
        mesh=mesh.get_path_name(),
        skeleton=sk.get_path_name(),
        height_cm=bounds.box_extent.z * 2,
        bones=comp.get_num_bones(),
        verts=[se.get_num_verts(mesh, i) for i in range(3)],
    )


assert not lib.list_assets(dst)
with open(project / "Saved" / "family.json", "w") as out:
    info = [actor(n) for n in actors]
    if group == "bar":
        for n in ("Family", "Pair"):
            material(n, True)
    if group == "pike":
        for n in ("Pikes", "Solo"):
            material(n, True)
    json.dump(info, out, indent=2)
