# The same packed scans and per-corner tint as the Unreal materials.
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
        result = em.outputs[0]
        if k in ("Trickle", "Chimney"):
            clear = build("ShaderNodeBsdfTransparent", -115, 90)
            blend = build("ShaderNodeMixShader", 90, 260)
            blend.inputs[0].default_value = 0.31 if k == "Trickle" else 0.12
            link(clear.outputs[0], blend.inputs[1])
            link(result, blend.inputs[2])
            result = blend.outputs[0]
        link(result, nodes.get("Material Output").inputs[0])
        nodes.remove(sh)
    else:
        link(tint, sh.inputs["Base Color"])
        sh.inputs["Metallic"].default_value = spec["metal"]
        if spec["glow"]:
            link(tint, sh.inputs["Emission Color"])
            sh.inputs["Emission Strength"].default_value = spec["glow"]
