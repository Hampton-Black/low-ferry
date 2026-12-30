"""Fit the two visible ocular surfaces and the four lids to the actual rest mesh."""

import json
import os
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform

here = Path(__file__).resolve().parent
art = here / "art"
bodies = Path(os.environ.get("LF_BODY_DIR", here.parent))
sys.path[:0] = [str(here), str(here.parent / "Family")]
from brows import arcs, deltas
from portraits import FITS

eyes = json.loads((here / "eyes.json").read_text())
stroke = 1.32  # Centimetres of travel at unit weight. See LFTuning::LidTravel.
columns = 28
upper = [-48., -38., -31., -25., -20., -15., -11., -7., -4., -2., 0.]
lower = [0., 2., 5., 9., 14., 20., 27., 37.]
lens = [0., .32, .68, 1.]


def smooth(a, b, x):
    t = min(1., max(0., (x-a)/(b-a)))
    return t*t*(3.-2.*t)


def curve(values, x):
    """Cubic Hermite interpolation of the lash line, including the tear duct."""
    t = min(1., max(0., x))*(len(values)-1)
    i = min(len(values)-2, int(t))
    v = t-i
    a, b = values[i:i+2]
    da = (b-values[i-1])*.5 if i else b-a
    db = (values[i+2]-a)*.5 if i+2 < len(values) else b-a
    return a+(b-a)*(3-2*v)*v*v + v*(1-v)*((1-v)*da-v*db)


class Surface:
    def __init__(self, name):
        self.name = name
        f = FITS[name]
        self.scale = 1254./f.span
        self.height = f.height
        self.dx, self.dy = (v*1254./1024. for v in f.eye_shift)
        target = (556, 450) if name=="Wick" else (514, 345) if name=="Odell" else f.eyes[:2]
        self.cx, self.cy = (v*1254./1024. for v in target)
        original = bpy.data.objects["SK_"+name]
        self.mesh = original.data
        self.vertices = self.mesh.vertices
        # Retain the original skin normals, including the crease below the brow.
        self.faces = [p.vertices[:] for p in self.mesh.polygons
                      if abs(p.center.z-f.height) < 12. and -f.depth[-1] < p.center.y < -2.]
        self.tree = BVHTree.FromPolygons([v.co for v in self.vertices], self.faces, all_triangles=True)
        self.head = original.vertex_groups["head"].index
        self.worst = 1.

    def point(self, x, y, normal=False):
        # Invert the small feathered correction in the portrait projection.
        u, v = x, y
        for _ in range(4):
            r = np.hypot((u-self.cx)/240., (v-self.cy)/89.)*1024./1254.
            mask = 1.-smooth(.55, 1.12, r)
            u, v = x-mask*self.dx, y-mask*self.dy
        p, n, i, _ = self.tree.ray_cast(((u-627.)/self.scale, -16.8, self.height-(v-627.)/self.scale),
                                       (0., 1., 0.))
        assert p, (self.name, x, y)
        if not normal:
            return p
        triangle = [self.vertices[k] for k in self.faces[i]]
        w = barycentric_transform(p, *(t.co for t in triangle), Vector((1,0,0)), Vector((0,1,0)), Vector((0,0,1)))
        self.worst = min(self.worst, sum(a*g.weight for a, t in zip(w, triangle) for g in t.groups if g.group == self.head))
        n = barycentric_transform(p, *(t.co for t in triangle), *(t.normal for t in triangle))
        return p, n.normalized()


class Pair:
    def __init__(self, surface):
        self.skin = surface
        self.points, self.faces, self.normals = [], [], []
        self.weights, self.texcoords = [], []
        self.centres = []
        self.stats = []

    def eye(self, side, description, origin):
        (ix, iy, radius), (x0, x1), high, low = description
        ox, oy = origin
        self.centres.append((ix+ox, iy+oy, radius))
        # Duplicate only at the two lid margins. Positions and influences at
        # those edges match, so the wet surface cannot stick through the lids.
        xy = np.linspace(x0+1.25, x1-1.25, columns+1)
        widths = [len(upper), len(lens), len(lower)]
        base = len(self.points)
        pins = ["up", "down", "out", "in", "eye"]
        key = "_R" if side == 0 else "_L"
        for i, x in enumerate(xy):
            t = (x-x0)/(x1-x0)
            top = curve(high,t)
            bottom = max(top+0.70,curve(low,t))
            rise = bottom-top
            # The upper lid does most of the work. Corners remain pinned.
            end = smooth(.000, .105, min(t, 1.-t))
            # Leave one narrow lash line even at full closure. At least one
            # quantisation step per lens row keeps the faces in winding order.
            end *= max(0., 1.-(4.*stroke*self.skin.scale/255.)/rise)
            seam = top+rise*.815
            slope = [(curve(v,t+.002)-curve(v,t-.002))/(.004*(x1-x0)) for v in (high,low)]
            for layer, values in enumerate((upper, lens, lower)):
                for j, v in enumerate(values):
                    # Screen y points down. Preserve the thickness of the eyelash
                    # rim as the skin over the lid unfolds.
                    if layer == 0:
                        y = top+v
                        shift = (seam-top)*(1.-smooth(.5, 26., abs(v)))*end
                        z = 1.-smooth(20., 46., abs(v))
                    elif layer == 1:
                        y = top+rise*v
                        shift = (seam-y)*end
                        z = 1.
                    else:
                        y = bottom+v
                        shift = (seam-bottom)*(1.-smooth(1., 21., abs(v)))*end
                        z = 1.-smooth(12., 36., abs(v))

                    p, n = self.skin.point(x+ox, y+oy, True)
                    shut = self.skin.point(x+ox, y+oy+shift)
                    # Project both extremes and sample the path between them to
                    # clear the facets of this particular scan at half closure.
                    extra = 0.
                    for s in (.23, .48, .74):
                        middle = self.skin.point(x+ox, y+oy+s*shift)
                        extra = max(extra, p.lerp(shut,s).y-middle.y)
                    rim = end*z
                    inset = (.077*rim-.017*(1.-rim))+extra
                    bulge = end*4.*v*(1.-v) if layer == 1 else 0.
                    p.y -= inset + .021*bulge
                    shut.y -= inset
                    # Keep the maximum at the cap's centre and pin both corners.
                    delta = shut-p
                    signed = (delta.z, -delta.z, -delta.y, delta.y, 0.)
                    weights = [max(0, round(255.*value/stroke)) for value in signed]
                    assert sum(weights) < 255, (self.skin.name, x, y, delta, weights)
                    weights[4] = round(bulge*(255-sum(weights))*.75)
                    self.weights.append({"anchor": 255-sum(weights),
                                         **{a+key: b for a,b in zip(pins, weights) if b}})
                    if layer == 1:
                        cap = Vector(((x-ix)/(radius*2.65), -1., -(y-iy)/(radius*2.2))).normalized()
                        n = n.lerp(cap, .37*bulge).normalized()
                    self.points.append(tuple(p))
                    self.normals.append(tuple(n))
                    self.stats.append((shift, extra, inset, -p.y))
                    self.texcoords.append(((x+ox)/1254., (y+oy)/1254., (4*side+layer)/8.,
                                           end if layer==1 else rim,
                                           (top+oy)/1254., (bottom+oy)/1254., *slope))
                    if i and j:
                        h = len(self.points)-1
                        a = h-sum(widths)
                        self.faces.extend(((a-1, a, h), (a-1, h, h-1)))
        assert len(self.points)-base == (columns+1)*sum(widths)

    def build(self, label):
        mesh = bpy.data.meshes.new(label)
        mesh.from_pydata(self.points, [], self.faces)
        mesh.update()
        assert not mesh.validate()
        obj = bpy.data.objects.new(label, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for idx in range(4):
            channel = mesh.uv_layers.new(name=("Portrait", "Surface", "Margins", "Slopes")[idx])
            for loop in mesh.loops:
                uv = self.texcoords[loop.vertex_index]
                channel.data[loop.index].uv = (uv[idx*2], 1.-uv[idx*2+1])
        mesh.uv_layers.active_index = 0
        for p in mesh.polygons:
            p.use_smooth = True
        mesh.normals_split_custom_set_from_vertices(self.normals)
        mesh.update()
        arm = bpy.data.armatures.new("Ocular")
        rig = bpy.data.objects.new("gaze_root", arm)
        bpy.context.scene.collection.objects.link(rig)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active = rig
        rig.select_set(True)
        bpy.ops.object.mode_set(mode='EDIT')
        root = arm.edit_bones.new("anchor")
        root.head,root.tail = (0., 0., 0.), (0., 1., 0.)
        for tag in ("_R","_L"):
            for k in ("up","down","out","in","eye"):
                p = arm.edit_bones.new(k+tag)
                p.head,p.tail = (0., 0., 0.), (0., 1., 0.)
                p.parent = root
        bpy.ops.object.mode_set(mode='OBJECT')
        obj.parent = rig
        obj.modifiers.new(name="Lids",type='ARMATURE').object = rig
        for b in arm.bones:
            group = obj.vertex_groups.new(name=b.name)
            for i, w in enumerate(self.weights):
                if w.get(b.name):group.add([i], w[b.name]/255., "REPLACE")
        mesh.materials.append(bpy.data.materials.new("M_Ocular"))
        obj.select_set(True)
        bpy.context.view_layer.update()
        return obj,rig


def export(name, obj):
    path = art / (obj.name+".fbx")
    status = bpy.ops.export_scene.fbx(
        filepath=str(path), check_existing=False, use_selection=True, object_types={"ARMATURE","MESH"},
        add_leaf_bones=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.,
        apply_scale_options="FBX_SCALE_NONE", axis_forward="-Y", axis_up="Z", use_space_transform=True,
        use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=False, use_triangles=True,
        bake_anim=False, embed_textures=False, path_mode="STRIP", use_custom_props=False)
    assert "FINISHED" in status


def check_fit(pair):
    """Check the quantized blink path, including closed eyes under an asymmetric brow."""
    name = pair.skin.name
    pos, triangles = np.asarray(pair.points), np.asarray(pair.faces)
    moves = np.array([[0,0,1], [0,0,-1], [0,-1,0], [0,1,0], [0,0,0]])
    weights = np.array([[sum(g.get(b+i,0) for i in ("_R","_L"))
                         for b in ("up","down","out","in","eye")] for g in pair.weights])/255.
    stroke3 = (weights @ moves) * stroke
    centre = weights[:,4:5]
    mask = dict(deltas(pos, arcs(name, FITS[name], pair.centres)))

    # Each lash line is split for UVs. Neither edge may part as the lid closes.
    groups = {}
    for i, v in enumerate(pos.round(5)):
        groups.setdefault(tuple(v),[]).append(i)
    seams = np.array([ids for ids in groups.values() if len(ids)>1])
    assert seams.shape == (4*(columns+1), 2) and not centre[seams].any(), name
    for values in (stroke3, *mask.values()):
        assert np.allclose(values[seams[:,0]], values[seams[:,1]], atol=.00001), name

    # Signed area is quadratic in closure. Check endpoints and interior minima,
    # at each corner of the in-game gaze and brow range, in the fitted plane.
    for x in (-.60, .60):
        for y in (-.22, .40):
            look = np.array([x,0,-y])*.035*centre
            for r in (-.105,.21):
                for l in (-.105,.21):
                    skin = pos + r*mask["R"] + l*mask["L"]

                    def area(t):
                        a,b,c = (skin + (1.-t)*look + t*stroke3)[triangles].transpose(1,0,2)
                        u,v = b-a, c-a
                        return u[:,0]*v[:,2]-u[:,2]*v[:,0]

                    start,half,end = (area(t) for t in (0., .5, 1.))
                    a = 2.*(start+end-2.*half)
                    b = end-start-a
                    t = np.clip(-b/(2.*np.maximum(a,1.e-14)),0.,1.)
                    assert np.minimum(start,end).min()>0. and ((a*t+b)*t+start).min()>0., name


def fit_person(name):
    folder = "Haldane" if name=="Haldane" else "Family"
    body = bodies / folder / "art" / (name+".blend")
    bpy.ops.wm.open_mainfile(filepath=str(body), load_ui=False, use_scripts=False)
    model = Surface(name)
    pair = Pair(model)
    for side,values in enumerate(eyes[name][1:]):
        pair.eye(side,values,eyes[name][0])
    check_fit(pair)
    obj, rig = pair.build("SK_Gaze_"+name)
    return obj, rig, pair


def build(name):
    obj, rig, pair = fit_person(name)
    model = pair.skin
    export(name,obj)
    return dict(eyes=pair.centres, triangles=len(pair.faces),vertices=len(pair.points),
                head=float(round(model.worst,4)), control=float(round(np.max(pair.stats,axis=0)[1],4)),
                depth=[float(round(v,3)) for v in (np.min(pair.stats,axis=0)[3],np.max(pair.stats,axis=0)[3])])


if __name__ == "__main__":
    assert bpy.app.background
    art.mkdir(parents=True,exist_ok=True)
    names = os.getenv("LF_EYES","").split() or list(eyes)
    result = {name:build(name) for name in names}
    (art/"profiles.json").write_text(json.dumps(result,indent=2))
