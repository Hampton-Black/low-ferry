"""Build the close-up rigs in a separate Wharf project. Body packages are read-only."""

import json
import os
import sys
from pathlib import Path
import unreal as u

if Path(u.Paths.get_project_file_path()).stem != "Wharf":
    raise RuntimeError("Use a scratch Wharf project")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
here = project / "SourceArt" / "Performance"
art = here / "art"
sys.path.insert(0, str(here.parent / "Family"))
from portraits import FITS
sys.path.insert(0,str(here))
from brows import arcs

profiles = json.loads((art/"profiles.json").read_text())
dst = "/Game/Performance"
lib, mel = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")


def save(asset):
    assert lib.save_loaded_asset(asset, False), asset.get_path_name()


def face(name):
    path = "/Game/" + ("Gunslinger" if name == "Haldane" else "Family") + "/T_" + name + "_Face"
    asset = lib.load_asset(path)
    assert asset, path
    return asset



def add_expression(mat, name):
    """The two surfaces receive identical movement, including last frame's velocity."""
    def node(kind, x, y):
        n = mel.create_material_expression(mat, getattr(u, "MaterialExpression"+kind), x, y)
        assert n, kind
        return n

    def wire(source, target, pin):
        assert mel.connect_material_expressions(source, "", target, pin), pin

    def vector(key, value, y):
        n = node("VectorParameter", -1510, y)
        n.set_editor_property("parameter_name",key)
        n.set_editor_property("default_value",u.LinearColor(*value,1.))
        return n

    g = arcs(name, FITS[name], profiles[name]["eyes"])
    nodes = {"P":node("PreSkinnedPosition", -1340, 1100)}
    for i, (key, xyz) in enumerate(g.items()):
        nodes[key] = vector(key,xyz,1280+i*170)
    for i, side in enumerate(("R","L")):
        key = "Raise"+side
        switch = node("PreviousFrameSwitch", -1080,1820+i*420)
        for j, (label,pin) in enumerate(((key, "Current Frame"), ("Last"+side,"Previous Frame"))):
            value = vector(label, (0.,0.,0.), 1830+i*420+j*175)
            wire(value, switch, pin)
        nodes[key] = switch

    displace = node("Custom", -700,1470)
    pins = []
    for key in nodes:
        pin = u.CustomInput()
        pin.set_editor_property("input_name",key)
        pins.append(pin)
    displace.set_editor_property("inputs",pins)
    displace.set_editor_property("description","Raise and knit the brows")
    displace.set_editor_property("code",(here/"brows.hlsl").read_text())
    displace.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
    for key, source in nodes.items():
        wire(source,displace,key)
    assert mel.connect_material_property(displace,"",u.MaterialProperty.MP_WORLD_POSITION_OFFSET)


def acting_material(name):
    # Never overwrite the portrait used at distance. A geometric expression
    # adds vertex work only while the close-up rig is on screen.
    src = "/Game/Gunslinger/M_Gunslinger" if name=="Haldane" else "/Game/Family/M_"+name
    path = dst+"/M_Act_"+name
    assert not lib.does_asset_exist(path)
    mat = lib.duplicate_asset(src,path)
    assert mat, src
    add_expression(mat,name)
    mel.layout_material_expressions(mat)
    save(mat)



def material():
    master = "M_Ocular"
    if lib.does_asset_exist(dst+"/"+master):
        m = lib.load_asset(dst+"/"+master)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(master, dst, u.Material, u.MaterialFactoryNew())
    assert m
    m.set_editor_property("used_with_skeletal_mesh", True)

    def node(kind, x, y):
        return mel.create_material_expression(m, getattr(u,"MaterialExpression"+kind), x, y)

    inputs = {}
    for k, label in enumerate(("Paint","Surface","Bounds","Slopes")):
        tex = node("TextureCoordinate", -740, k*155-595)
        tex.set_editor_property("coordinate_index", k)
        inputs[label] = tex
    for k, label in enumerate(("OriginR","OriginL","AimR","AimL","Tint")):
        val = node("VectorParameter", -740, k*165+60)
        val.set_editor_property("parameter_name", label)
        default = {"OriginR": (529,538,30), "OriginL": (842,538,30), "Tint": (1.,1.,1.)}
        val.set_editor_property("default_value", u.LinearColor(*default.get(label,(0.,0.,0.)),1.))
        inputs[label] = val
    tex = node("TextureObjectParameter", -760, -880)
    tex.set_editor_property("parameter_name","FaceMap")
    tex.set_editor_property("texture",face("Wick"))
    tex.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    inputs["Portrait"] = tex
    shader = node("Custom", -345, -320)
    pins = []
    for label in inputs:
        pin = u.CustomInput()
        pin.set_editor_property("input_name",label)
        pins.append(pin)
    shader.set_editor_property("inputs",pins)
    shader.set_editor_property("description","Gaze and lid margins")
    shader.set_editor_property("code",(here/"eye.hlsl").read_text())
    shader.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT4)
    for key, source in inputs.items():
        assert mel.connect_material_expressions(source,"",shader,key), key
    for letters, output, y in (("rgb","BASE_COLOR",-340), ("a","ROUGHNESS",-125)):
        channels = node("ComponentMask",0,y)
        for letter in "rgba":channels.set_editor_property(letter,letter in letters)
        assert mel.connect_material_expressions(shader,"",channels,"")
        assert mel.connect_material_property(channels,"",getattr(u.MaterialProperty,"MP_"+output))
    spec = node("Constant", 0, 155)
    spec.set_editor_property("r",.19)
    add_expression(m,"Wick")
    assert mel.connect_material_property(spec,"",u.MaterialProperty.MP_SPECULAR)
    mel.layout_material_expressions(m)
    save(m)
    return m


def instance(master, name):
    label = "MI_Gaze_"+name
    inst = lib.load_asset(dst+"/"+label) if lib.does_asset_exist(dst+"/"+label) else None
    if not inst:
        inst = tools.create_asset(label, dst, u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst,master)
    assert mel.set_material_instance_texture_parameter_value(inst,"FaceMap",face(name))
    for key,value in zip(("OriginR","OriginL","Tint"),[*profiles[name]["eyes"], FITS[name].tint]):
        assert mel.set_material_instance_vector_parameter_value(inst,key,u.LinearColor(*value,1.))
    for key, value in arcs(name, FITS[name], profiles[name]["eyes"]).items():
        assert mel.set_material_instance_vector_parameter_value(inst,key,u.LinearColor(*value,1.))
    mel.update_material_instance(inst)
    save(inst)
    return inst


def build(name, mat, skeleton):
    label = "SK_Gaze_"+name
    assert not lib.does_asset_exist(dst+"/"+label)
    t = u.AssetImportTask()
    t.filename = str(art/(label+".fbx"))
    t.destination_path = dst
    t.automated = True
    t.save = False
    t.replace_existing = False
    ui = u.FbxImportUI()
    ui.set_editor_property("automated_import_should_detect_type",False)
    ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_textures = ui.import_materials = ui.import_animations = False
    ui.create_physics_asset = False
    if skeleton:ui.skeleton = skeleton
    data = ui.skeletal_mesh_import_data
    data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    data.convert_scene = True
    data.force_front_x_axis = False
    data.import_mesh_lods = False
    t.options = ui
    tools.import_asset_tasks([t])
    mesh, = [o for o in t.get_objects() if isinstance(o,u.SkeletalMesh)]
    assert mesh.get_name() == label
    rig = mesh.get_editor_property("skeleton")
    assert rig and (not skeleton or rig==skeleton)
    slots = mesh.get_editor_property("materials")
    assert len(slots)==1
    row = slots[0]
    row.material_interface = mat
    row.material_slot_name = "M_Ocular"
    slots[0] = row
    mesh.set_editor_property("materials",slots)
    check = u.SkeletalMeshComponent()
    check.set_skeletal_mesh_asset(mesh)
    assert all(check.get_bone_index(n)>=0 for n in ("anchor","eye_R","eye_L","up_R","down_L"))
    se = u.get_default_object(u.SkeletalMeshEditorSubsystem)
    assert se.get_lod_count(mesh)==1 and se.get_num_sections(mesh,0)==1
    bounds = mesh.get_imported_bounds()
    report = dict(nodes=check.get_num_bones(),verts=se.get_num_verts(mesh,0),
                  centre=list(bounds.origin.to_tuple()),extent=list(bounds.box_extent.to_tuple()),rig=rig.get_name())
    assert 0 < bounds.box_extent.x < 9 and 145 < bounds.origin.z < 180, report
    save(mesh)
    if not skeleton:save(rig)
    return rig, report


m = material()
if not os.getenv("LF_EYE_MATERIAL_ONLY"):
    summary = {}
    template = None
    for who in profiles:
        acting_material(who)
        template,summary[who] = build(who,instance(m,who),template)
    (project/"Saved/gaze.json").write_text(json.dumps(summary,indent=2))
u.log("GAZE OK")
