# Export local, centred modules. Set dressing and game collision are separate.
stats = {}
for name, (ob, loc) in parts.items():
    mesh = ob.data
    corners = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", corners)
    a = corners.reshape(-1, 3)
    a[:, 1] *= -1
    stats[name] = dict(
        tris=len(mesh.loop_triangles),
        slots=[m.name for m in mesh.materials],
        bounds=[a.min(0).tolist(), a.max(0).tolist()],
        at=list(loc),
    )
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(
        filepath=str(art / (name + ".fbx")),
        check_existing=False,
        use_selection=True,
        object_types={"MESH"},
        apply_unit_scale=True,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Y",
        axis_up="Z",
        use_space_transform=True,
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        use_tspace=True,
        use_triangles=True,
        bake_anim=False,
        embed_textures=False,
        path_mode="STRIP",
        use_custom_props=False,
        colors_type="LINEAR",
        prioritize_active_color=True,
    )
for name, (ob, loc) in parts.items():
    ob.location = B(loc)
sky = parts["SM_Sky"][0]
sky.scale = (10, 10, 10)
sky.visible_shadow = False
sky.visible_diffuse = False
sky.visible_glossy = True
(art / "parts.json").write_text(json.dumps(dict(parts=stats, surfaces=surfaces, maps=texfiles), indent=2))
print("EXPORTED", len(parts), sum(x["tris"] for x in stats.values()), flush=True)


# The working .blend is the complete set, with linked instances, packed scans and cameras.
def instance(name, loc, angle=0):
    source = parts["SM_" + name][0]
    ob = source.copy()
    source.users_collection[0].objects.link(ob)
    ob.location = B(loc)
    ob.rotation_euler.z = radians(-angle)
    return ob


parts["SM_Bulwark"][0].rotation_euler.z = -pi
instance("Bulwark", (4300, 795, 145), 0)
parts["SM_Transom"][0].rotation_euler.z = -pi * 0.5
instance("Transom", (3005, 455, 145), 90)
parts["SM_Gangway"][0].rotation_euler.y = -atan2(100, 500)
# Stowage follows the deck table. FBX dimensions above remain nominal for use at runtime.
used = set()
for k, x, y, yaw, h in [
    ("Freight", 3605, -316, -7, 128), ("Bales", 4198, -348, 9, 126), ("Tea", 5080, -380, -6, 133),
    ("Bales", 3580, -595, 4, 125), ("Freight", 4357, -536, -4, 128), ("Cask", 5000, -600, 3, 130),
    ("Stores", 3538, 316, 5, 129), ("Bales", 4385, 348, -10, 136), ("Case", 5080, 380, 8, 127),
    ("Freight", 3580, 595, -6, 129), ("Stores", 4232, 536, 5, 125), ("Tea", 5000, 600, -5, 132),
]:
    ob = parts["SM_" + k][0] if k not in used else instance(k, O)
    used.add(k)
    ob.location = B((x, y, 100 + h / 2))
    ob.rotation_euler.z = radians(-yaw - (180 if y < 0 else 0))
    ob.scale.z = h / 130
for key in ["Shard", "PaidOut", "Latch", "Doors", "Bourbon"]:
    if "SM_" + key in parts:
        ob = parts["SM_" + key][0]
        ob.hide_render = True
        ob.hide_set(True)
imgs = {}
for k, file in texfiles.items():
    im = bpy.data.images.load(str(D / file))
    if k.endswith(("_N", "_R")):
        im.colorspace_settings.name = "Non-Color"
    im.name = k
    imgs[k] = im
for k, mat in mats.items():
    spec = surfaces[k]
    tree = mat.node_tree
    nodes = tree.nodes
    links = tree.links
    link = links.new
    sh = nodes.get("Principled BSDF")

    def build(t, x, y):
        node = nodes.new(t)
        node.location = (x, y)
        return node

    def two(a, b, x, y, mul=1.0):
        node = build("ShaderNodeMixRGB", x, y)
        node.blend_type = "MULTIPLY"
        node.inputs[0].default_value = mul
        link(a, node.inputs[1])
        if isinstance(b, (tuple, list)):
            node.inputs[2].default_value = (*b, 1)
        else:
            link(b, node.inputs[2])
        return node.outputs[0]

    def tex(k, x, y):
        node = build("ShaderNodeTexImage", x, y)
        node.image = imgs[k]
        return node.outputs[0]

    def amount(a, b, x, y):
        node = build("ShaderNodeMath", x, y)
        node.operation = "MULTIPLY"
        link(a, node.inputs[0])
        node.inputs[1].default_value = b
        return node.outputs[0]

    vc = build("ShaderNodeVertexColor", -1330, 940)
    vc.layer_name = "Weather"
    tint = two(vc.outputs[0], spec["tint"], -1090, 950)
    if spec["tex"]:
        tx = "T_" + spec["tex"]
        tint = two(tint, tex(tx if spec["unlit"] else tx + "_D", -1170, 690), -740, 835)
        if k == "Deck":
            co = build("ShaderNodeUVMap", -1670, 1350)
            co.uv_map = "Scuff"
            wear = build("ShaderNodeTexImage", -1380, 1350)
            wear.image = imgs["T_Wear"]
            link(co.outputs["UV"], wear.inputs[0])
            tint = two(tint, wear.outputs[0], -477, 718)
        if not spec["unlit"]:
            link(amount(tex(tx + "_R", -1170, 300), spec["r"], -716, 300), sh.inputs["Roughness"])
            normal = tex(tx + "_N", -1170, -110)
            f = build("ShaderNodeRGBCurve", -835, -130)
            cur = f.mapping
            for pt in cur.curves[1].points:
                pt.location.y = 1 - pt.location.y
            cur.update()
            link(normal, f.inputs["Color"])
            normalmap = build("ShaderNodeNormalMap", -466, -113)
            normalmap.inputs["Strength"].default_value = spec["n"]
            link(f.outputs[0], normalmap.inputs[1])
            link(normalmap.outputs[0], sh.inputs["Normal"])
    else:
        sh.inputs["Roughness"].default_value = spec["r"]
    if spec["unlit"]:
        em = build("ShaderNodeEmission", -110, 360)
        em.inputs["Strength"].default_value = spec["glow"]
        link(tint, em.inputs[0])
        link(em.outputs[0], nodes.get("Material Output").inputs[0])
        nodes.remove(sh)
    else:
        link(tint, sh.inputs["Base Color"])
        sh.inputs["Metallic"].default_value = spec["metal"]
        if spec["glow"]:
            link(tint, sh.inputs["Emission Color"])
            sh.inputs["Emission Strength"].default_value = spec["glow"]
# Apply the approved print after the module export. Unreal swaps its material
# at runtime. An independent deck rebuild can still omit the character kit.
portrait = D.parent / "Family" / "art" / "T_Family.png"
if portrait.is_file():
    photo = bpy.data.materials.new("Evening watch")
    photo.use_nodes = True
    tree = photo.node_tree
    paper = tree.nodes.get("Principled BSDF")
    card = tree.nodes.new("ShaderNodeTexImage")
    card.image = bpy.data.images.load(str(portrait))
    card.image.name = "T_Family"
    card.location = (-400, 260)
    tree.links.new(card.outputs["Color"], paper.inputs["Base Color"])
    tree.links.new(card.outputs["Color"], paper.inputs["Emission Color"])
    paper.inputs["Emission Strength"].default_value = .15
    paper.inputs["Roughness"].default_value = .65
    parts["SM_Print"][0].data.materials[0] = photo
studio = bpy.data.collections.new("08   Light and views")
scene.collection.children.link(studio)


def face(ob, at):
    ob.rotation_euler = (V(B(at)) - ob.location).to_track_quat("-Z", "Y").to_euler()


def light(name, t, loc, color, power, radius, at=None):
    data = bpy.data.lights.new(name, t)
    data.energy = power
    data.color = color
    ob = bpy.data.objects.new(name, data)
    studio.objects.link(ob)
    ob.location = B(loc)
    if at:
        face(ob, at)
    if t == "SUN":
        data.angle = 0.08
    else:
        data.shadow_soft_size = radius
    return ob


scene.world = bpy.data.worlds.new("Salt and smoke")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.24, 0.32, 0.47, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.92
light("Last light", "SUN", (-1800, -3600, 1350), (1, 0.65, 0.39), 4.0, 0, (4400, 0, 0))
light("Cabin", "POINT", (5400, 0, 414), (1, 0.56, 0.23), 238000, 115)
for side in (-1, 1):
    light("Counter light", "POINT", (6195, side * 238, 304), (1, .68, .4), 372000, 61)
light("Wick", "POINT", (4419, -118, 326), (1, 0.53, 0.22), 1060000, 25)


def cam(label, pos, at, lens):
    ob = bpy.data.objects.new(label, bpy.data.cameras.new(label))
    studio.objects.link(ob)
    ob.location = B(pos)
    face(ob, at)
    ob.data.clip_end = 220000
    ob.data.clip_start = 1
    ob.data.lens = lens
    return ob


cam("Crooked bell", (4760, -251, 256), (4360, -76, 340), 66)
cam("Return", (5440, 124, 282), (3700, -110, 245), 22)
cam("At the gate", (3100, 239, 228), (5500, 0, 401), 30)
cam("Evening watch", (5740, -58, 240), (6280, -12, 242), 19)
cam("Family photograph", (6257, 383, 260), (6375, 380, 250), 44)
scene.camera = cam("The crossing", (1520, -1810, 958), (4230, -63, 243), 31.2)
scene.render.resolution_x = 1500
scene.render.resolution_y = 844
scene.render.resolution_percentage = 100
bpy.context.view_layer.update()
bpy.ops.object.select_all(action="DESELECT")
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == "VIEW_3D":
            space = area.spaces.active
            space.clip_start = 1.5
            space.clip_end = 220000
            space.region_3d.view_distance = 3450
            space.region_3d.view_location = (4320, 50, 250)
            space.region_3d.view_rotation = scene.camera.rotation_euler.to_quaternion()
            space.overlay.show_overlays = False
            space.shading.color_type = "VERTEX"
            space.shading.show_shadows = True
            space.shading.shadow_intensity = 0.48
            space.shading.show_cavity = True
            space.shading.cavity_type = "BOTH"
            space.shading.light = "STUDIO"
            space.shading.show_object_outline = False
include("views")
bpy.ops.file.pack_all()
if portrait.is_file():
    assert card.image.packed_file
    card.image.filepath_raw = "//textures/T_Family.png"
    for pack in card.image.packed_files:
        pack.filepath = card.image.filepath_raw
for key, image in imgs.items():
    assert image.packed_file, key
    image.filepath_raw = "//textures/" + key + Path(texfiles[key]).suffix
    for pack in image.packed_files:
        pack.filepath = image.filepath_raw
bpy.ops.wm.save_as_mainfile(filepath=str(D / "look/Low_Ferry.blend"), compress=True)
print("PACKED", flush=True)
