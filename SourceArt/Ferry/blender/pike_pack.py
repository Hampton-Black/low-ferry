manifest = "pike"
origin = home
include("studio")

# Keep the mesh export independent of the prints. The optional offline character
# kit adds both choices to the Blender material menu after the bare FBX is saved.
for name, title in (("Pikes", "Sunday at the photographer"), ("Solo", "Hester alone")):
    key = "T_" + name
    photo = D.parent / "Family" / "art" / (key + ".png")
    if not photo.is_file():
        continue
    image = imgs[key] = bpy.data.images.load(str(photo))
    image.name = key
    texfiles[key] = str(photo)
    paper = bpy.data.materials.new(title)
    paper.use_nodes = True
    paper.use_fake_user = True
    graph = paper.node_tree
    shader = graph.nodes.get("Principled BSDF")
    card = graph.nodes.new("ShaderNodeTexImage")
    card.image = image
    card.location = (-410, 200)
    graph.links.new(card.outputs["Color"], shader.inputs["Base Color"])
    graph.links.new(card.outputs["Color"], shader.inputs["Emission Color"])
    shader.inputs["Emission Strength"].default_value = .14
    shader.inputs["Roughness"].default_value = .65
    if name == "Pikes":
        parts["SM_PikePrint"][0].data.materials[0] = paper

wash("Evening light", (164, 733, 329), (1, .739, .539), 6710000, 450, (54, 166, 120))
wash("Sky", (-608, 514, 478), (.57, .78, 1), 5610000, 400, (-205, 237, 59))
wash("Window", (-220, 241, 127), (1, .54, .19), 77000, 25, (-143, 180, 108))
wash("Fill", (38, 184, 256), (1, .74, .48), 740000, 170, (26, -115, 59))
wash("Door", (124, 42, 223), (1, .83, .61), 520000, 133, (31, 270, 136))
wash("Stitches", (204,-178,211), (1, .87, .68), 139000, 66, (118,-255,161))
scene.camera = lens("01  House by the wire", (334, 1115, 221), (-19, 226, 167), 31)
lens("02  By the window", (-129, 576, 166), (-147, 211, 124), 32)
lens("03  The wick", (-209, 353, 136), (-217, 244, 118), 37)
lens("04  The threshold", (161, 204, 156), (-52, 15, 117), 21)
lens("05  Five stitches", (181,-229,190), (122,-255,167), 42)
lens("06  Family photograph", (26, 195, 147), (35, 267, 145), 41)
pack_scene("Pike", (-50, 196, 166))
