include("export")
used = {m for s in stats.values() for m in s["slots"]}
surfaces = {k: v for k, v in surfaces.items() if k in used}
mats = {k: v for k, v in mats.items() if k in used}
(art / (manifest + ".json")).write_text(
    json.dumps(dict(parts=stats, surfaces=surfaces, maps=texfiles), indent=2)
)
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
    ob.location = B(origin + V(pos))
    if at:
        ob.rotation_euler = (V(B(origin + V(at))) - ob.location).to_track_quat("-Z", "Y").to_euler()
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


def pack_scene(title, centre):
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
                s.region_3d.view_location = B(origin + V(centre))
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
    bpy.ops.wm.save_as_mainfile(filepath=str(D / "look" / (title + ".blend")), compress=True)
    print("PACKED", flush=True)
