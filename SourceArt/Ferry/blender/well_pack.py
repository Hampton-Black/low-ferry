manifest = "well"
origin = site
include("studio")

wash("West of the lake", (530, -772, 473), (1, 0.724, 0.49), 7200000, 377, (0, 12, 126))
wash("Open sky", (-376, -135, 536), (0.7, 0.85, 1), 3380000, 480, (-30, -41, 38))
wash("Edge", (51, 396, 351), (1, 0.769, 0.553), 3580000, 344, (53, 4, 136))
wash("Lamp", (-119, -67, 151), (1, 0.55, 0.22), 118000, 30, (-163, -64, 35))
scene.camera = lens("01  The keeper's post", (286, -821, 194), (-10, 1, 123), 32)
lens("02  Toll", (66, -243, 125), (9, -87, 95), 29)
lens("03  Copper repair", (-128, -187, 109), (-192, -57, 21), 40)
lens("04  The handle", (289, -185, 191), (102, -6, 126), 33)
lens("05  At the gate", (-426, -841, 160), (15, -50, 140), 30)
for name in ("Crook", "Drum", "Load", "Dry", "Full", "Overflow", "Loose", "Pour", "Stream", "Race", "Spray"):
    ob = parts["SM_Well" + name][0]
    ob.hide_render = True
    ob.hide_set(True)
# This preview-only floor shares the texture and UVs of the existing basin in Unreal.
bpy.ops.mesh.primitive_plane_add(size=4500, location=B(site))
ground = bpy.context.active_object
ground.name = "Preview only | street"
ground.data.materials.append(mats[T])
for c in ground.data.uv_layers.active.data:
    c.uv.x = c.uv.x * 10
    c.uv.y = c.uv.y * 10
shade = ground.data.color_attributes.new(name="Weather", type="FLOAT_COLOR", domain="CORNER")
for c in shade.data:
    c.color = (0.67, 0.55, 0.48, 1.0)
pack_scene("Well", (0, -12, 127))
