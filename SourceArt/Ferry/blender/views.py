"""Add a second lighting setup. All parts in both scenes refer to the same mesh data."""

scene.name = "01   Afterglow"
scene.cycles.samples = 32
scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
scene.render.filepath = "//renders/Afterglow_"
scene.render.film_transparent = False
scene.view_settings.look = "AgX - Medium High Contrast"
scene.camera.data.passepartout_alpha = 0.93
for side in [-1, 1]:
    light("Rail oil", "POINT", (3190, 727 * side, 261), (1.0, 0.47, 0.21), 136000, 19)
    light("Saloon sconce", "POINT", (5495, 136 * side, 283), (1.0, 0.56, 0.24), 172000, 16)
sky.hide_select = True
# The real-time fixtures use a wider light source than their little metal cages.
for name in ("SM_Lantern", "SM_ChimneyGlass"):
    bpy.data.objects[name].visible_shadow = False
# One atmosphere and one set of movable pieces per shot setup. Preserve the original
# names, geometry and material indices for each module, including the sky dome.
night = scene.copy()
night.use_fake_user = True
night.name = "02   Blue hour"
night.render.filepath = "//renders/BlueHour_"
night.world = scene.world.copy()
night.world.name = "Over the salt pan"
night.world.node_tree.nodes["Background"].inputs[0].default_value = (0.157, 0.213, 0.332, 1)
night.world.node_tree.nodes["Background"].inputs[1].default_value = 1.04
for coll in list(night.collection.children):
    overrides = [ob for ob in coll.objects if ob == sky or ob.name in ["Last light", "SM_Latch", "SM_Doors"]]
    if not overrides:
        continue
    separate = bpy.data.collections.new(coll.name + "   •   night")
    night.collection.children.unlink(coll)
    night.collection.children.link(separate)
    for ob in coll.objects:
        dup = ob if ob not in overrides else ob.copy()
        separate.objects.link(dup)
        if ob == sky:
            dup.name = "Blue hour sky"
            dup.material_slots[0].link = "OBJECT"
            dup.material_slots[0].material = mats["Twilight"]
        elif ob.name == "Last light":
            dup.name = "Moon"
            dup.data = ob.data.copy()
            dup.data.energy = 0.94
            dup.data.color = (0.57, 0.70, 1.0)
            dup.location = B((0, -4600, 3140))
            face(dup, (4300, 0, 135))
        elif ob.name in ["SM_Latch", "SM_Doors"]:
            dup.name = ob.name + " closed"
            dup.hide_render = False
            dup.hide_viewport = False
night.camera = bpy.data.objects["Return"]
for sc in [scene, night]:
    layer = sc.view_layers[0]
    layer.update()
    for ob in sc.objects:
        if ob.type == "MESH":
            ob.hide_set(ob.hide_render, view_layer=layer)
        if ob.type == "CAMERA":
            ob.data.passepartout_alpha = 0.93
            ob.data.display_size = 55
# Only the letter outlines are used on deck. Strip the external font before saving.
for facefile in list(bpy.data.fonts):
    if facefile.filepath and facefile.filepath.endswith(".ttf"):
        bpy.data.fonts.remove(facefile)
readme = bpy.data.texts.new("START HERE")
readme.write("""FIVE ROUNDS AT LOW FERRY
The stranded ferry   /   26 by 16 metres

01   Afterglow     Arriving at the saloon. The gangway and doorway are open.
02   Blue hour     Look back toward town with the two fight gates closed.

Choose the scene at the top right. Numpad 0 goes to its camera. The camera
names include Evening watch and Family photograph inside. F12 renders a
still in Cycles. The opening solid view shows the painted weathering.
Z then Rendered shows the lamps and sky. The textures are packed.

Shared meshes keep edits consistent across both lighting setups. Original
exports carry the SM_ prefix and use centimetres. Blender Y is reversed on
export to Low Ferry. Grain holds the tiled surface UVs and Scuff holds the
unique deck mask. Weather is a linear float colour on the face corners.

The two sides of the winch, the bell, the glass, the chain and the freight
line up with the game's shot volumes. Their collision lives in LFDeckLayout.
In Unreal the lamp can break, the bell swings and the drum can pay out.
SM_Shard, SM_PaidOut and SM_Bourbon start hidden. The cast lives in Unreal.

Timber, metal, ground, hessian and the two source skies come from Poly Haven
under CC0. Rye by Sorkin Type Co and Kalam by Indian Type Foundry are OFL 1.1.
See SourceArt/Ferry/README.md for original sources and rebuilding the set.
""")
bpy.context.window.scene = scene
bpy.context.view_layer.update()
