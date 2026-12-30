"""Build the fitted face layers into their existing single-section body materials.

The Blender guide is an orthographic view of the rest mesh from negative Y.
FBX reflects Y. Working in pre-skinned coordinates keeps the paint attached to
the surface as the head turns, independently of the dialogue camera and LOD.
"""

from typing import NamedTuple


class Fit(NamedTuple):
    # Coordinates in the 1024-unit guide. Depth limits are centimetres from Y=0.
    centre: tuple
    radius: tuple
    eyes: tuple  # centre x, centre y, half separation
    eye_shift: tuple
    depth: tuple  # back fade, full, full, front fade
    hairline: tuple
    chin: tuple
    tint: tuple  # in linear colour
    normal_strength: float
    height: float = 169.0
    span: float = 25.6


FITS = {
    "Haldane": Fit((503, 568), (320, 392), (504, 424, 129), (0, -6),
                   (4.85, 8.35, 14.8, 16.25), (311, 354), (878, 923), (1.165, 1.27, 1.385), .33),
    "Bray": Fit((539, 551), (318, 399), (538, 400, 138), (0, -4),
                (3.35, 6.65, 11.7, 13.4), (263, 316), (871, 931), (1.09, 1.17, 1.23), .30),
    "Nat": Fit((520, 579), (332, 381), (520, 437, 140), (0, -5),
               (6.3, 9.0, 14.6, 16.2), (314, 389), (868, 923), (.96, .96, .96), .28, 164.5, 30.72),
    "Teague": Fit((590, 532), (325, 409), (593, 382, 136), (-1, -11),
                  (4.2, 8.2, 14.3, 16.2), (223, 292), (856, 916), (1.06, 1.11, 1.13), .40),
    "Ines": Fit((543, 434), (340, 445), (546, 312, 151), (-1, -5),
                (4.9, 8.8, 14.5, 16.6), (61, 152), (823, 884), (1.02, 1.06, 1.09), .31),
    "Wick": Fit((558, 563), (308, 394), (558, 448, 133), (0, -6),
                (4.8, 8.4, 14., 16.), (267, 354), (885, 948), (1.03, 1.04, 1.04), .25),
    "Tobiah": Fit((592, 598), (356, 464), (595, 448, 148), (-1, -9),
                  (5.4, 8.4, 13.45, 15.), (270, 335), (828, 893), (.94, .97, .99), .43),
    "Jubal": Fit((512, 418), (356, 468), (513, 279, 144), (0, -1),
                 (8.4, 11.5, 17.65, 19.5), (10, 90), (790, 858), (1., 1.12, 1.21), .42),
    "Hester": Fit((529, 483), (342, 469), (532, 377, 146), (0, -6),
                  (5.7, 9.4, 14.6, 16.6), (100, 189), (859, 915), (1., 1.02, 1.07), .36),
    "Odell": Fit((512, 448), (314, 416), (513, 344, 133), (0, -7),
                 (4.8, 8.4, 14., 16.), (87, 187), (885, 948), (.965, .975, 1.), .43),
}


def setup_texture(tex):
    import unreal as u

    tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("power_of_two_mode", u.TexturePowerOfTwoSetting.RESIZE_TO_SPECIFIC_RESOLUTION)
    for axis in ("x", "y"):
        tex.set_editor_property("resize_during_build_" + axis, 2048)
        tex.set_editor_property("address_" + axis, u.TextureAddress.TA_CLAMP)
    tex.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    tex.set_editor_property("never_stream", False)


def vector(values):
    return "float{}({})".format(len(values), ", ".join(str(float(x)) for x in values))


def projection(name, fit):
    # RG are the sample coordinates. B blends the face colour. A controls the
    # local normal response at Odell's reshaped nostrils.
    x, y, half = fit.eyes
    eye_target = (556, 450) if name == "Wick" else (514, 345) if name == "Odell" else (x, y)
    lo, start, end, hi = fit.depth
    code = f"""
float2 p = float2(P.x, -P.z) * {1024. / fit.span} + 512.;
float2 ray = (p - {vector(eye_target)}) / float2(240., 89.);
float2 uv = p + {vector(fit.eye_shift)} * (1. - smoothstep(.55, 1.12, length(ray)));
float2 d = abs((p - {vector(fit.centre)}) / {vector(fit.radius)});
float extent = pow(pow(d.x, 2.75) + pow(d.y, 2.75), .36363636);
float paint = (1. - smoothstep(.72, .985, extent)) * smoothstep({lo}, {start}, P.y)
            * (1. - smoothstep({end}, {hi}, P.y)) * smoothstep({fit.hairline[0]}., {fit.hairline[1]}., p.y);
float2 eyes = p - {vector((x, y))};
float iris = 1. - smoothstep(.55, 1., length(float2(abs(eyes.x) - {half}., eyes.y) / float2(110., 79.)));
float nose = 0.;
"""
    if name == "Haldane":
        # With the hat brim and chin in profile the throat sits behind the beard.
        code += """
paint *= 1. - smoothstep(765., 895., p.y) * (1. - smoothstep(8.5, 10.35, P.y));
"""
    if name == "Odell":
        code += """
// Keep the underside of the nose clear of the moustache.
float2 r = p - float2(509., 509.);
nose = (1. - smoothstep(.65, 1., length(r / float2(106., 73.))))
     * smoothstep(10.38, 11.47, P.y) * (1. - smoothstep(13.88, 14.48, P.y));
float rim = smoothstep(457., 513., p.y) * (1. - smoothstep(538., 563., p.y)) * nose;
uv += rim * float2(3.55 + .111 * r.x, -6.1 - .7 * smoothstep(-13., 38., r.x));
"""
    return code + """
return float4(uv / 1024., paint * lerp(lerp(.84, 1., iris), .993, nose), nose);
"""


def response(name, fit):
    # One mask drives the four surface properties. Leave the metal fittings and
    # clothing alone, and keep a little more contrast around the lids.
    x, y, half = fit.eyes
    a, b = fit.hairline
    c, d = fit.chin
    inner = (342, 416) if name == "Wick" else (350, 462) if name == "Odell" else (fit.radius[0]+29, fit.radius[1]+24)
    top = (286, 338) if name == "Wick" else (64, 135) if name == "Odell" else (a, b)
    outside = (281, 335) if name == "Wick" else (24, 105) if name == "Odell" else (a, b)
    near, far, front, stop = fit.depth
    back = 0 if name in ("Wick", "Odell") else near-4.8
    front = 14.2 if name in ("Wick", "Odell") else front
    stop = 16.7 if name in ("Wick", "Odell") else stop
    half = 132 if name in ("Wick", "Odell") else half
    eye_finish = ""
    if name in ("Teague", "Haldane"):
        # Keep reflected light from washing across the whole iris under the brim.
        eye_finish = """
float recess = skin * lids;
roughness = lerp(roughness, max(roughness, .48), recess);
specular = lerp(specular, .12, recess);"""
    return f"""
float2 p = float2(P.x, -P.z) * {1024. / fit.span} + 512.;
float2 dist = p - {vector(fit.centre)};
float2 u = abs(dist / {vector(inner)});
float z = P.y - {back:.4f};
float finish = 1. - smoothstep({front}, {stop}, P.y);
float inside = (1. - smoothstep(.75, 1., length(u*u))) * smoothstep(3.8, 8., z)
             * finish * smoothstep({top[0]}., {top[1]}., p.y);
float edge = (1. - smoothstep(.72, 1.1, length(dist / float2(393., 511.))))
           * smoothstep(-2.1, 3.7, z) * finish * smoothstep({outside[0]}., {outside[1]}., p.y);
float skin = saturate(max(inside, edge) * (1. - smoothstep({c}., {d}., p.y)));
float2 e = p - {vector((x,y))};
float lids = 1. - smoothstep(.52, 1.1, length(float2(abs(e.x) - {half}., e.y) / float2(104., 49.)));
float matte = skin * (1. - .88*lids);
float side = edge * (1. - inside);
float roughness = lerp(Surface.g, max(Surface.g, .58 + .12*side), matte);
float specular = lerp(.5, .32 - .15*side, skin * (1. - .96*lids));{eye_finish}
return float4(lerp(1., lerp({fit.normal_strength}, .17, Coords.a), skin),
              roughness, Surface.b * (1. - skin), specular);
"""


def portrait(material, name, base, normal, masks, face, bray_floor):
    """Connect the face to the four original material inputs and a local specular mask."""
    import unreal as u

    fit = FITS[name]
    mel = u.MaterialEditingLibrary

    def node(kind, x, y):
        result = mel.create_material_expression(material, getattr(u, "MaterialExpression" + kind), x, y)
        assert result, kind
        return result

    def wire(src, target, pin="", channel=""):
        assert mel.connect_material_expressions(src, channel, target, pin), pin

    def prop(src, key, channel=""):
        assert mel.connect_material_property(src, channel, getattr(u.MaterialProperty, "MP_" + key)), key

    def shader(x, y, title, inputs, width, code):
        result = node("Custom", x, y)
        pins = []
        for key in inputs:
            pin = u.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        result.set_editor_property("inputs", pins)
        result.set_editor_property("output_type", getattr(u.CustomMaterialOutputType, "CMOT_FLOAT" + str(width)))
        result.set_editor_property("description", title)
        result.set_editor_property("code", code)
        for key, src in inputs.items():
            wire(src, result, key)
        return result

    def channels(src, which, x, y):
        mask = node("ComponentMask", x, y)
        for key in "rgba":
            mask.set_editor_property(key, key in which)
        wire(src, mask)
        return mask

    position = node("PreSkinnedPosition", -2240, -460)
    centre = node("Constant3Vector", -2240, -275)
    centre.set_editor_property("constant", u.LinearColor(0, 0, fit.height, 0))
    relative = node("Subtract", -2000, -402)
    wire(position, relative, "A")
    wire(centre, relative, "B")
    p = node("VertexInterpolator", -1790, -395)
    wire(relative, p)
    coords = shader(-1560, -450, "Portrait coordinates", {"P": p}, 4, projection(name, fit))
    wire(channels(coords, "rg", -1250, -540), face, "UVs")
    color = shader(-485, -520, "Face colour", {"BasePaint": base, "Portrait": face, "Coords": coords}, 3,
                   f"return lerp(BasePaint, Portrait * {vector(fit.tint)}, Coords.b);")
    prop(color, "BASE_COLOR")
    surface = shader(-644, 30, "Skin response", {"P": p, "Surface": masks, "Coords": coords}, 4, response(name, fit))
    relief = shader(-289, 539, "Skin normals", {"N": normal, "Response": surface}, 3,
                    "return normalize(float3(N.xy * Response.r, lerp(1., N.z, Response.r)));")
    prop(relief, "NORMAL")
    prop(masks, "AMBIENT_OCCLUSION", "R")
    roughness = channels(surface, "g", -321, -51)
    if name == "Bray":
        # Preserve the established under-eye floor, including the UV seam.
        floor = bray_floor(material, masks)
        lower = node("Max", -150, -20)
        wire(roughness, lower, "A")
        wire(floor, lower, "B")
        roughness = lower
    prop(roughness, "ROUGHNESS")
    prop(channels(surface, "b", -313, 148), "METALLIC")
    prop(channels(surface, "a", -313, 311), "SPECULAR")
