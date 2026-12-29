include("export")
used = {m for s in stats.values() for m in s["slots"]}
surfaces = {k: v for k, v in surfaces.items() if k in used}
mats = {k: v for k, v in mats.items() if k in used}
(art / "office.json").write_text(json.dumps(dict(parts=stats, surfaces=surfaces, maps=texfiles), indent=2))
print("EXPORTED", len(parts), sum(x["tris"] for x in stats.values()), flush=True)
include("surfaces")
studio = bpy.data.collections.new("07   Light and views")
scene.collection.children.link(studio)
scene.world = bpy.data.worlds.new("Western sky")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.44, 0.57, 0.74, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.63


def stand(data, pos, at=None):
    ob = bpy.data.objects.new(data.name, data)
    studio.objects.link(ob)
    ob.location = B(shop + V(pos))
    if at:
        ob.rotation_euler = (V(B(shop + V(at))) - ob.location).to_track_quat("-Z", "Y").to_euler()
    return ob


def wash(name, loc, colour, energy, size, to):
    data = bpy.data.lights.new(name, "AREA")
    data.energy = energy
    data.color = colour
    data.shape = "DISK"
    data.size = size
    stand(data, loc, to)


def lens(name, loc, target, mm):
    cam = bpy.data.cameras.new(name)
    cam.clip_start = 0.5
    cam.clip_end = 2800
    cam.lens = mm
    return stand(cam, loc, target)


wash("Street", (-170, -406, 235), (1, 0.714, 0.489), 1940000, 245, (-41, 178, 68))
wash("Last light", (122, -358, 203), (1, 0.72, 0.53), 1100000, 137, (61, 67, 105))
for x, label in [(-237, "The board"), (96, "The key")]:
    wash(label, (x, -18, 215), (1, 0.683, 0.361), 409000, 50, (x, 87, 52))
wash("Sky", (-91, -86, 156), (0.611, 0.743, 1), 344000, 324, (-60, 272, 145))
wash("Notice", (-233, 117, 210), (1, 0.819, 0.61), 179000, 102, (-250, 263, 150))
scene.camera = lens("01  At the counter", (79, -239, 158), (-46, 130, 141), 17)
lens("02  Spring", (-250, 137, 160), (-250, 263, 160), 31.2)
lens("03  The key", (62, -52, 161), (24, 14, 110), 35)
lens("04  The clerk's side", (-109, 218, 167), (8, 9, 121), 24)
for name in ["OfficeDraft", "OfficeBeyond", "OfficeBelt"]:
    ob = parts["SM_" + name][0]
    ob.hide_render = True
    ob.hide_set(True)
scene.render.resolution_x = 1600
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
bpy.context.view_layer.update()
bpy.ops.object.select_all(action="DESELECT")
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == "VIEW_3D":
            s = area.spaces.active
            s.clip_start = 0.55
            s.clip_end = 6200
            s.region_3d.view_distance = 277
            s.region_3d.view_location = B(shop + V((-46, 130, 141)))
            s.region_3d.view_rotation = scene.camera.rotation_euler.to_quaternion()
            s.region_3d.view_perspective = "CAMERA"
            s.overlay.show_overlays = False
            s.shading.color_type = "VERTEX"
            s.shading.show_shadows = True
            s.shading.shadow_intensity = 0.4
            s.shading.show_cavity = True
            s.shading.cavity_type = "BOTH"
            s.shading.light = "STUDIO"
            s.shading.show_object_outline = False
bpy.ops.file.pack_all()
for key, im in imgs.items():
    assert im.packed_file, key
    im.filepath_raw = "//textures/" + key + Path(texfiles[key]).suffix
    for packed in im.packed_files:
        packed.filepath = im.filepath_raw
bpy.ops.wm.save_as_mainfile(filepath=str(D / "look/Telegraph.blend"), compress=True)
print("PACKED", flush=True)
