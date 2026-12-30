"""Make editable Blender studies from the same fitted points used in game.

Select the eight custom properties on Eye controls. Scrub the timeline to see
a glance and a blink. The game calculates the acting live from the night.
"""

import os
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "Haldane")]
import fit
import brows
import preview as face_preview


def drive(part, key, index, controls, expression, **inputs):
    channel = part.driver_add(key, index)
    driver = channel.driver
    driver.type = 'SCRIPTED'
    for label, prop in inputs.items():
        var = driver.variables.new()
        var.name = label
        var.type = 'SINGLE_PROP'
        target = var.targets[0]
        target.id = controls
        target.data_path = f'["{prop}"]'
    driver.expression = expression


def guide(scene, target):
    ctrl = bpy.data.objects.new("Eye controls", None)
    scene.collection.objects.link(ctrl)
    ctrl.empty_display_type = "CIRCLE"
    ctrl.location = target + Vector((18., -3., 1.))
    ctrl.empty_display_size = 2.
    ctrl.rotation_euler[0] = 1.5707963
    ctrl.show_name = True
    ctrl.show_in_front = True
    for side in ("R", "L"):
        for key, lo, hi, note in (
                ("Horizontal", -.58, .58, "Positive moves right as seen by the camera"),
                ("Vertical", -.18, .4, "Positive looks down"),
                ("Brow", -.105, .21, "Brow lift in centimetres. Negative draws it in"),
                ("Blink", 0., 1., "One shuts both lids of this eye")):
            prop = f"{key} {side}"
            ctrl[prop] = 0.
            ctrl.id_properties_ui(prop).update(min=lo, max=hi, description=note)

    # Eyes settle before the lids. Let the two sides differ by a few milliseconds.
    for frame, x, y, blink in (
            (1, 0., 0., 0.), (16, 0., 0., 0.), (19, -.42, .06, .055),
            (33, -.42, .06, .055), (35, -.42, .06, .54), (36, -.31, .05, 1.),
            (37, -.12, .04, 1.), (40, 0., 0., .11), (42, 0., 0., 0.),
            (56, 0., 0., 0.), (60, .23, .29, .14), (75, .23, .29, .14),
            (79, 0., 0., 0.), (96, 0., 0., 0.)):
        for side, bias in (("L", -1), ("R", 1)):
            for key, value in zip(("Horizontal", "Vertical", "Blink"), (x+.017*bias, y, blink)):
                prop = f"{key} {side}"
                ctrl[prop] = value
                offset = .16*bias if 33 <= frame <= 42 and key == "Blink" else 0.
                ctrl.keyframe_insert(data_path=f'["{prop}"]', frame=frame+offset, group="Eye "+side)
    for side, motion in (("R", .147), ("L", -.061)):
        for frame, amplitude in ((1, 0.), (19, 0.), (26, motion), (32, motion), (36, -.034),
                                 (44, .042), (52, 0.), (62, -.064), (72, -.064), (87, 0.), (96, 0.)):
            prop = "Brow "+side
            ctrl[prop] = amplitude
            ctrl.keyframe_insert(data_path=f'["{prop}"]', frame=frame, group="Eye "+side)
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 96
    for t, label in ((1, "Hold"), (19, "Find"), (35, "Half shut"), (36, "Blink"),
                     (42, "Meet"), (60, "Look down"), (79, "Return")):
        scene.timeline_markers.new(label, frame=t)
    return ctrl


def attach(controls, rig, body):
    target = body.parent
    bone = target.pose.bones["head"]
    constraint = rig.constraints.new('CHILD_OF')
    constraint.name = "Follow head"
    constraint.target = target
    constraint.subtarget = bone.name
    constraint.inverse_matrix = (target.matrix_world @ bone.matrix).inverted()
    for side in ("R", "L"):
        prop = "Blink "+side
        for key, axis, sign in (("up", 2, 1), ("down", 2, -1), ("out", 1, -1), ("in", 1, 1)):
            drive(rig.pose.bones[key+"_"+side], "location", axis, controls, f"{sign*fit.stroke} * lid", lid=prop)
        drive(rig.pose.bones["eye_"+side], "location", 0, controls, ".035*x*(1-lid)",
              x="Horizontal "+side, lid=prop)
        drive(rig.pose.bones["eye_"+side], "location", 2, controls, "-.035*y*(1-lid)",
              y="Vertical "+side, lid=prop)


def expression(obj, mask, controls):
    """Match the rest-space displacement of brows.hlsl in Blender coordinates."""
    base = np.empty((len(obj.data.vertices), 3), np.float32)
    obj.data.vertices.foreach_get("co", base.ravel())
    if not obj.data.shape_keys:
        obj.shape_key_add(name="Basis")
    for side, delta in brows.deltas(base, mask):
        block = obj.shape_key_add(name="Brow "+side, from_mix=False)
        block.slider_min, block.slider_max = -.105, .21
        block.data.foreach_set("co", (base+delta).ravel())
        drive(block,"value",-1,controls,"amount",amount="Brow "+side)


def eyes(obj, pair, controls, face):
    # A compact direct UV preview for the material viewport. See eye.hlsl for
    # the in-game iris reconstruction, roughness and glint at the upper rim.
    mat = obj.data.materials[0]
    mat.use_nodes = True
    links = mat.node_tree.links
    nodes = mat.node_tree.nodes
    bsdf = nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = .56
    bsdf.inputs["Specular IOR Level"].default_value = .19
    nodes["Material Output"].location = (790, 150)
    bsdf.location = (425, 150)

    def node(kind, title, x, y):
        n = nodes.new("ShaderNode"+kind)
        n.label = n.name = title
        n.location = (x, y)
        return n

    uv = node("UVMap","Fitted portrait", -1060, 440)
    uv.uv_map = "Portrait"
    result = uv.outputs[0]
    data = np.asarray(pair.texcoords)
    light = []
    for i, side in enumerate(("R", "L")):
        key = "Cornea "+side
        mask = (data[:,2]*8 == 4*i+1)
        cx, cy, radius = pair.centres[i]
        dx = np.abs(data[:,0]*1254.-cx)/radius
        weight = np.clip((2.-dx)/.9,0.,1.)*mask
        shift = (.185*data[:,4]+.815*data[:,5]-data[:,1])*data[:,3]*mask
        # The lid unfolds over the pupil. Preserve the dark lashes on its
        # advancing edge and cut the light inside the shrinking aperture.
        above = (data[:,4]-data[:,1])*1254.
        falloff = np.clip((above-2.)/26.,0.,1.)
        shift -= .81/1254. * above * (1.-falloff*falloff*(3.-2.*falloff)) * data[:,3]*(data[:,2]*8 == 4*i)
        size = radius/1254. * weight
        vector = np.stack((-size, size, -shift), axis=1).astype('f')
        light.append(mask*data[:,3])
        attr = obj.data.attributes.new(name=key, type="FLOAT_VECTOR", domain="POINT")
        attr.data.foreach_set("vector", vector.ravel())
        y = 240-i*520
        attrib = node("Attribute",key,-1370,y)
        attrib.attribute_name = key
        inp = node("CombineXYZ","Gaze "+side,-1370,y-250)
        for j, name in enumerate(("Horizontal", "Vertical", "Blink")):
            drive(inp.inputs[j], "default_value", -1, controls, "aim", aim=name+" "+side)
        values = node("VectorMath","Slide "+side,-1140,y)
        values.operation = 'MULTIPLY'
        links.new(attrib.outputs["Vector"], values.inputs[0])
        links.new(inp.outputs[0], values.inputs[1])
        xyz = node("SeparateXYZ","Motion "+side,-950,y)
        links.new(values.outputs[0], xyz.inputs[0])
        lid = node("Math","Aperture "+side,-750,y-75)
        lid.operation = 'ADD'
        links.new(xyz.outputs[1], lid.inputs[0])
        links.new(xyz.outputs[2], lid.inputs[1])
        delta = node("CombineXYZ","Offset "+side,-545,y)
        links.new(xyz.outputs[0], delta.inputs[0])
        links.new(lid.outputs[0], delta.inputs[1])
        add = node("VectorMath","Place "+side,-520+i*203,440)
        add.operation = 'ADD'
        links.new(result,add.inputs[0])
        links.new(delta.outputs[0],add.inputs[1])
        result = add.outputs[0]

    atlas = node("TexImage","Same 2K face",-100,440)
    atlas.image = face
    links.new(result, atlas.inputs["Vector"])
    tone = node("MixRGB","Skin tint",219,413)
    tone.blend_type = "MULTIPLY"
    tone.inputs[0].default_value = 1.
    tone.inputs[2].default_value = (*fit.FITS[pair.skin.name].tint, 1.)
    shade = np.stack((*light,np.zeros_like(light[0])),axis=1).astype('f')
    value = obj.data.attributes.new(name="Shadow", type="FLOAT_VECTOR", domain="POINT")
    value.data.foreach_set("vector",shade.ravel())
    shadow = node("Attribute","Shadow", -405, -565)
    shadow.attribute_name = "Shadow"
    closed = node("CombineXYZ","Closure", -405,-782)
    for j, side in enumerate(("R", "L")):
        drive(closed.inputs[j], "default_value", -1, controls, ".79*lid*lid", lid="Blink "+side)
    amount = node("VectorMath","Rim",-185,-565)
    amount.operation = "DOT_PRODUCT"
    links.new(shadow.outputs["Vector"],amount.inputs[0])
    links.new(closed.outputs[0],amount.inputs[1])
    shade = node("MixRGB","Lash shadow",100,-252)
    shade.blend_type = "MULTIPLY"
    shade.inputs[2].default_value = (0.,0.,0.,1.)
    links.new(amount.outputs["Value"],shade.inputs[0])
    links.new(atlas.outputs["Color"],shade.inputs[1])
    links.new(shade.outputs[0], tone.inputs[1])
    links.new(tone.outputs[0], bsdf.inputs["Base Color"])


def studio(scene, target):
    for ob in scene.objects:
        if ob.type == 'LIGHT':
            ob.hide_render = True
    world = bpy.data.worlds.new('Riverbank')
    world.color = (.18, .144, .115)
    scene.world = world
    lens = bpy.data.cameras.new("Portrait")
    lens.lens = 103.
    lens.clip_end = 1200.
    cam = bpy.data.objects.new("Portrait", lens)
    scene.collection.objects.link(cam)
    cam.location = target + Vector((6.,-102.,-2.8))
    cam.rotation_euler = (target - cam.location).to_track_quat('-Z','Y').to_euler()
    scene.camera = cam

    def light(name, at, power, size, colour):
        data = bpy.data.lights.new(name, "AREA")
        data.energy = power
        data.shape, data.size = 'DISK', size
        data.color = colour
        lamp = bpy.data.objects.new(name, data)
        scene.collection.objects.link(lamp)
        lamp.location = target + Vector(at)
        lamp.rotation_euler = (target-lamp.location).to_track_quat('-Z','Y').to_euler()

    light('Sash', (-66.,-72.,43.), 245000., 65., (1.,.87,.72))
    light('Return', (45.,-71.,-20.), 76500., 72., (.67,.78,1.))
    light('Edge', (46.,50.,30.), 210000., 35., (1.,.76,.47))
    scene.view_settings.exposure = -.15
    scene.render.engine = 'CYCLES'
    scene.render.resolution_x,scene.render.resolution_y = 1280,1080
    scene.render.resolution_percentage = 100
    scene.cycles.samples = 36
    scene.cycles.use_denoising = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = "//renders/"+scene.name+"_"
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                space = area.spaces.active
                space.region_3d.view_perspective = 'CAMERA'
                space.region_3d.view_camera_zoom = 7.
                space.shading.color_type = 'TEXTURE'
                space.overlay.show_overlays = False
            elif area.type == 'PROPERTIES' and screen == bpy.context.screen:
                area.spaces.active.context = 'OBJECT'


def make(name):
    obj, rig, pair = fit.fit_person(name)
    scene = bpy.context.scene
    scene.name = name
    body = bpy.data.objects["SK_"+name]
    # Haldane's source file opens on a locomotion take. Keep the action in
    # the original file and study these changes in the common bind frame.
    armature = body.parent
    armature.animation_data_clear()
    for bone in armature.pose.bones:
        bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    for ob in scene.objects:
        if ob.type == 'MESH':
            ob.hide_render = ob not in (body, obj)
            ob.hide_set(ob.hide_render)
    folder = fit.bodies / ("Haldane" if name == "Haldane" else "Family") / "art"
    portrait = fit.FITS[name]
    face_preview.project(body.data, portrait, name)
    image = face_preview.material(body.data.materials[0], portrait, name, folder)
    target = Vector(np.mean(pair.points,axis=0)) + Vector((0.,0.,-3.))
    controller = guide(scene, target)
    attach(controller, rig, body)
    masks = brows.arcs(name, portrait, pair.centres)
    for skin in (body, obj):
        expression(skin, masks, controller)
    eyes(obj, pair, controller, image)
    studio(scene, target)
    scene.frame_set(1)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = controller
    controller.select_set(True)
    for ob in (rig, body.parent):
        ob.hide_set(True)
    for im in bpy.data.images:
        if im.type == "IMAGE" and not im.packed_file:
            im.pack()
    bpy.context.preferences.filepaths.save_version = 0
    path = fit.art/(name+"_Performance.blend")
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True)

    # Reopen the packed file. Check real evaluated vertices, not just the sliders.
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False, use_scripts=False)
    assert bpy.data.images["T_"+name+"_Face"].packed_file
    assert all(link.is_valid for link in bpy.data.materials["M_Ocular"].node_tree.links)
    ob = bpy.data.objects["SK_Gaze_"+name]
    scene = bpy.context.scene
    def points(frame, ob=ob):
        scene.frame_set(frame)
        deps = bpy.context.evaluated_depsgraph_get()
        mesh = ob.evaluated_get(deps).data
        p = np.empty((len(mesh.vertices),3),np.float32)
        mesh.vertices.foreach_get('co',p.ravel())
        return p
    opened, closed, back = points(1), points(36), points(96)
    assert np.allclose(opened,back,atol=.0001)
    assert np.max(opened[:,2]-closed[:,2]) > .28
    face = bpy.data.objects["SK_"+name]
    neutral = points(1, face)
    lifted = points(26, face)
    assert np.allclose(neutral,points(96, face),atol=.0001)
    up, down = (lifted[:,2]-neutral[:,2]).max(), (lifted[:,2]-neutral[:,2]).min()
    assert up > .043 and down < -.015, (name, up, down)
    scene.frame_set(1)
    return dict(file=path.name, brow_mm=round(float(up)*10.,2), lid_mm=round(float(np.max(opened[:,2]-closed[:,2]))*10.,2))


if __name__ == '__main__':
    assert bpy.app.background
    result = {n:make(n) for n in os.getenv("LF_EYES","").split() or list(fit.eyes)}
