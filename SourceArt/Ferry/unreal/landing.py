"""Import the ferry into an isolated Wharf project. No map or gameplay modules are loaded."""

import json
import os
import shutil
import traceback
from pathlib import Path

import unreal as u

if Path(u.Paths.get_project_file_path()).stem != "Wharf":
    raise RuntimeError("Run in a scratch Wharf project. This script creates new /Game/Ferry packages.")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
D = project / "SourceArt/Ferry"
dst = "/Game/Ferry"
art = D / "art"
manifest = "office.json" if os.environ.get("LF_OFFICE") == "1" else "parts.json"
if os.environ.get("LF_WELL") == "1":
    manifest = "well.json"
if os.environ.get("LF_PIKE") == "1":
    manifest = "pike.json"
if os.environ.get("LF_STREET") == "1":
    manifest = "street.json"
meta = json.loads((art / manifest).read_text())
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
report = open(project / "Saved" / "import.txt", "w")


def note(*args):
    print(*args, file=report, flush=True)


def get(name):
    path = dst + "/" + name
    return u.load_asset(path) if lib.does_asset_exist(path) else None


def save(o):
    assert lib.save_loaded_asset(o, False), o.get_path_name()


def task(f):
    t = u.AssetImportTask()
    t.filename = str(f)
    t.destination_path = dst
    t.automated = True
    t.save = False
    t.replace_existing = False
    return t


def texture(k, f):
    asset = get(k)
    if asset:
        return asset
    file = art / (k + Path(f).suffix)
    if D / f != file:
        shutil.copyfile(D / f, file)
    t = task(file)
    t.factory = u.TextureFactory()
    tools.import_asset_tasks([t])
    tex = next(o for o in t.get_objects() if isinstance(o, u.Texture2D))
    assert tex.get_name() == k, tex.get_name()
    mode = "TC_NORMALMAP" if k.endswith("_N") else "TC_MASKS" if k.endswith("_R") else "TC_DEFAULT"
    tex.set_editor_property("compression_settings", getattr(u.TextureCompressionSettings, mode))
    tex.set_editor_property("srgb", mode == "TC_DEFAULT")
    tex.set_editor_property("flip_green_channel", False)
    save(tex)
    note(k, mode)
    return tex


def material(k, spec):
    asset = get("M_" + k)
    if asset:
        return asset
    m = tools.create_asset("M_" + k, dst, u.Material, u.MaterialFactoryNew())
    assert m
    if spec["two"]:
        m.set_editor_property("two_sided", True)
    if spec["unlit"]:
        m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
        if k in ["Clouds", "Twilight"]:
            m.set_editor_property("is_sky", True)

    def expr(kind, x, y):
        return mel.create_material_expression(m, getattr(u, "MaterialExpression" + kind), x, y)

    def link(a, b, pin="", ch=""):
        assert mel.connect_material_expressions(a, ch, b, pin), (a, b, pin, ch)

    def prop(a, key, ch=""):
        assert mel.connect_material_property(a, ch, getattr(u.MaterialProperty, "MP_" + key)), (k, key, ch)

    def const(v, x, y):
        if isinstance(v, (tuple, list)):
            node = expr("Constant3Vector", x, y)
            node.set_editor_property("constant", u.LinearColor(*v, 1))
        else:
            node = expr("Constant", x, y)
            node.set_editor_property("r", v)
        return node

    def mul(a, b, x, y, ch=""):
        node = expr("Multiply", x, y)
        link(a, node, "A", ch)
        if isinstance(b, (int, float)):
            node.set_editor_property("const_b", b)
        else:
            link(b, node, "B")
        return node

    def sample(name, x, y):
        node = expr("TextureSample", x, y)
        node.set_editor_property("texture", texs[name])
        mode = "NORMAL" if name.endswith("_N") else "MASKS" if name.endswith("_R") else "COLOR"
        node.set_editor_property("sampler_type", getattr(u.MaterialSamplerType, "SAMPLERTYPE_" + mode))
        return node

    tint = const(spec["tint"], -1360, -280)
    v = expr("VertexColor", -1360, -520)
    color = mul(v, tint, -1100, -340)
    if spec["tex"]:
        prefix = "T_" + spec["tex"]
        surf = sample(prefix if spec["unlit"] else prefix + "_D", -1060, -130)
        color = mul(color, surf, -645, -225)
    if k == "Chimney":
        m.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
        edge = expr("Fresnel", -885, -97)
        edge.set_editor_property("exponent", 2.7)
        edge.set_editor_property("base_reflect_fraction", 0.13)
        prop(mul(edge, 0.62, -490, -90), "OPACITY")
    if k in ("Trickle", "Water"):
        # The flume is clear against the dark wood. Leave the water in each pail
        # opaque for screen reflections, with a slower travelling shimmer on top.
        falling = k == "Trickle"
        if falling:
            m.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
        pos = expr("WorldPosition", -2300, -1120)
        clock = expr("Time", -2300, -1560)

        def add(a, b, x, y):
            node = expr("Add", x, y)
            link(a, node, "A")
            if isinstance(b, (float, int)):
                node.set_editor_property("const_b", b)
            else:
                link(b, node, "B")
            return node

        def ripple(direction, speed, y):
            dot = expr("DotProduct", -1790, y)
            link(pos, dot, "A")
            link(const(direction, -2030, y + 70), dot, "B")
            phase = add(dot, mul(clock, speed, -1780, y - 119), -1570, y)
            sine = expr("Sine", -1370, y)
            link(phase, sine)
            return sine

        a = ripple((0.211, 0.092, 0.083), 3.79, -1700) if falling else ripple((0.041, 0.094, 0), 0.27, -1700)
        b = (
            ripple((-0.084, 0.411, 0.19), 6.42, -1160)
            if falling
            else ripple((0.111, -0.053, 0), -0.165, -1160)
        )
        wave = mul(add(a, b, -1170, -1510), 0.25, -970, -1510)
        wave = add(wave, 0.5, -805, -1510)
        glint = expr("Power", -660, -1510)
        link(wave, glint, "Base")
        glint.set_editor_property("const_exponent", 4.0)
        if falling:
            rim = expr("Fresnel", -1070, -820)
            rim.set_editor_property("exponent", 2.4)
            bright = add(glint, mul(rim, 0.52, -818, -820), -462, -1220)
            prop(add(mul(bright, 0.53, -300, -1120), 0.126, -119, -1120), "OPACITY")
            color = mul(color, add(mul(bright, 1.17, -315, -760), 0.38, -160, -760), -123, -427)
        else:
            color = add(color, mul(glint, const((0.094, 0.1, 0.096), -772, -965), -542, -970), -354, -434)
    if k == "Deck":
        co = expr("TextureCoordinate", -1360, -840)
        co.set_editor_property("coordinate_index", 1)
        tex = sample("T_Wear", -1015, -830)
        link(co, tex, "UVs")
        color = mul(color, tex, -432, -424)
    if k == "Pennant":
        co = expr("TextureCoordinate", -1620, -1090)
        mask = expr("ComponentMask", -1430, -1040)
        link(co, mask)
        for a in "rgba":
            mask.set_editor_property(a, a == "r")
        phase = expr("ScalarParameter", -1380, -800)
        phase.set_editor_property("parameter_name", "Wind")

        def wave(speed, hz, amp, y):
            sub = expr("Subtract", -926, y)
            link(mul(mask, hz, -1130, y - 39), sub, "A")
            link(mul(phase, speed, -1130, y + 104), sub, "B")
            sine = expr("Sine", -740, y)
            link(sub, sine)
            return mul(sine, const(amp, -735, y + 124), -498, y)

        mix = expr("Add", -314, -932)
        link(wave(1.0, 0.456, (4.91, 0.57, 1.51), -1241), mix, "A")
        link(wave(2.0, 0.98, (1.68, -0.46, -0.71), -880), mix, "B")
        prop(mul(mix, mask, -142, -926), "WORLD_POSITION_OFFSET")
    if not spec["unlit"]:
        prop(color, "BASE_COLOR")
        if spec["tex"]:
            normal = sample(prefix + "_N", -990, 550)
            if spec["n"] != 1:
                mixed = expr("LinearInterpolate", -525, 522)
                link(const((0, 0, 1), -765, 439), mixed, "A")
                link(normal, mixed, "B")
                mixed.set_editor_property("const_alpha", spec["n"])
                normal = mixed
            prop(normal, "NORMAL")
            prop(mul(sample(prefix + "_R", -990, 171), spec["r"], -460, 152, "R"), "ROUGHNESS")
        else:
            prop(const(spec["r"], -460, 164), "ROUGHNESS")
        prop(const(spec["metal"], -370, -54), "METALLIC")
    if spec["glow"]:
        prop(mul(color, spec["glow"], -296, -293), "EMISSIVE_COLOR")
    save(m)
    note("M_" + k, "ok")
    return m


def part(k, entry):
    mesh = get(k)
    if not mesh:
        t = task(art / (k + ".fbx"))
        ui = u.FbxImportUI()
        ui.set_editor_property("automated_import_should_detect_type", False)
        ui.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
        ui.import_as_skeletal = False
        ui.import_mesh = True
        ui.import_textures = ui.import_materials = ui.import_animations = False
        d = ui.static_mesh_import_data
        d.convert_scene = True
        d.force_front_x_axis = False
        d.combine_meshes = True
        d.auto_generate_collision = False
        d.set_editor_property("vertex_color_import_option", u.VertexColorImportOption.REPLACE)
        d.set_editor_property("generate_lightmap_u_vs", False)
        d.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
        t.options = ui
        tools.import_asset_tasks([t])
        mesh = next(o for o in t.get_objects() if isinstance(o, u.StaticMesh))
        assert mesh.get_name() == k
        slots = mesh.get_editor_property("static_materials")
        for i, s in enumerate(slots):
            key = str(s.material_slot_name).split(".")[0]
            assert key in entry["slots"], (key, k)
            mesh.set_material(i, mats[key])
        save(mesh)
    box = mesh.get_bounding_box()
    err = max(
        abs(v - r)
        for p, ref in zip((box.min, box.max), entry["bounds"])
        for v, r in zip((p.x, p.y, p.z), ref)
    )
    note(k, "delta_cm", round(err, 3), "slots", len(mesh.get_editor_property("static_materials")))
    assert err < 0.14, (err, k)
    return mesh


try:
    for ext in ["FBX", "JPG", "PNG"]:
        u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import." + ext + " 0")
    texs = {k: texture(k, f) for k, f in meta["maps"].items()}
    mats = {k: material(k, s) for k, s in meta["surfaces"].items()}
    for key, entry in meta["parts"].items():
        part(key, entry)
    note("SUCCESS")
except:
    note(traceback.format_exc())
    raise
