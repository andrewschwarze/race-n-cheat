"""Build the RaceNCheat tropical circuit kit in Blender 5.3 background mode.

blender -b --factory-startup --python-exit-code 1 -P ArtSource/Scripts/make_kit.py
Add -- --export-only to skip renders. Always run in a fresh background session.
"""
import bpy
import bmesh
import json
import sys
from math import cos, pi, sin, tau
from mathutils import Vector
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXPORT = ROOT / "Exports"
PREVIEW = ROOT / "Previews"
EXPORT.mkdir(parents=True, exist_ok=True)
PREVIEW.mkdir(parents=True, exist_ok=True)
assert bpy.app.background, "Use -b --factory-startup"
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 1
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete()
palette = {
    "Body": "08d6ed", "Ink": "192039", "Glass": "183759", "White": "fff9e6",
    "Alloy": "819bb1", "Signal": "ff1746", "Lamp": "bdfffa", "Gold": "ffcc22",
    "Leaf": "11af71", "Lime": "84dc42", "Bark": "b4643c", "Honey": "ee9843",
    "Orange": "ff680b", "Peach": "ff9832", "Sky": "91cdff"
}


def linear(hex_code):
    def convert(c):
        return round(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055)**2.4, 6)
    return [convert(c / 255) for c in bytes.fromhex(hex_code)]


materials = {}
for name, value in palette.items():
    mat = bpy.data.materials.new(name)
    rgba = (*linear(value), 1)
    mat.diffuse_color = rgba
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF").inputs
    shader["Base Color"].default_value = rgba
    shader["Roughness"].default_value = {"Glass": 0.14, "Ink": 0.53}.get(name, 0.26)
    shader["Metallic"].default_value = 0.52 if name == "Alloy" else 0.05
    if name in ("Lamp", "Signal"):
        shader["Emission Color"].default_value = rgba
        shader["Emission Strength"].default_value = 0.5
    materials[name] = mat

parts = []
assets = {}


def finish(mat, bevel=0, segments=3):
    obj = bpy.context.object
    obj.data.materials.append(materials[mat])
    if bevel:
        mod = obj.modifiers.new("Plastic edge", "BEVEL")
        mod.width = bevel
        mod.segments = segments
        mod.harden_normals = True
        mod.angle_limit = 0.18
        obj.modifiers.new("Face normals", "WEIGHTED_NORMAL")
    parts.append(obj)
    return obj


def box(mat, loc, size, edge=0, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    obj = bpy.context.object
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = rot
    return finish(mat, min(edge, min(size)*.46), 2)


def cylinder(mat, loc, radius, depth, rot=(0, 0, 0), edge=0.012, count=24, tip=None):
    bpy.ops.mesh.primitive_cone_add(vertices=count, radius1=radius,
                                   radius2=radius if tip is None else tip,
                                   depth=depth, location=loc, rotation=rot)
    obj = finish(mat, min(edge, depth*.42), 2 if edge>.025 else 1)
    if edge:
        # Bevel the two rim loops only. Beveling longitudinal edges too
        # creates tiny collapsed triangles where the bevels meet.
        obj.modifiers["Plastic edge"].angle_limit = .8
    return obj


def oval(mat, loc, size, smooth=True):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, radius=1, location=loc)
    obj = bpy.context.object
    obj.scale = size
    for poly in obj.data.polygons:
        poly.use_smooth = smooth
    return finish(mat)


def sweep(mat, rings, edge=0):
    """Join matching polygon sections, cap both ends and orient faces outward."""
    n = len(rings[0])
    verts = [p for ring in rings for p in ring]
    faces = [list(range(n)), list(range(len(verts) - n, len(verts)))]
    for i in range(len(rings) - 1):
        for j in range(n):
            a = i * n + j
            b = i * n + (j + 1) % n
            faces.append((a, b, b+n, a+n))
    mesh = bpy.data.meshes.new("Mould")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    bpy.ops.object.select_all(action="DESELECT")
    obj = bpy.data.objects.new("Mould", mesh)
    scene.collection.objects.link(obj)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    return finish(mat, edge)


def profile(mat, sections, edge, center=0):
    # Each station defines longitudinal position, sill, shoulder, and half-widths.
    return sweep(mat, [[(x, center+y, z) for y, z in
                        [(-a, lo), (a, lo), (b, hi), (-b, hi)]]
                       for x, lo, hi, a, b in sections], edge)


def export(name):
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.convert(target="MESH")
    if len(parts) > 1:
        bpy.ops.object.join()
    obj = bpy.context.object
    scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.name = obj.data.name = name
    bpy.ops.object.material_slot_remove_unused()
    bpy.context.view_layer.update()
    assert not obj.data.validate(verbose=True), name
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    assert all(edge.is_manifold for edge in bm.edges), name
    assert bm.calc_volume(signed=True) > 0, name
    bm.free()
    print(name, obj.dimensions[:], len(obj.data.loop_triangles), [m.name for m in obj.data.materials])
    # FBX_SCALE_NONE preserves the metric source dimensions on reimport.
    if "--preview-only" not in sys.argv:
        bpy.ops.export_scene.fbx(filepath=str(EXPORT / f"{name}.fbx"),
                                 use_selection=True, object_types={"MESH"},
                                 axis_forward="-Y", axis_up="Z", apply_unit_scale=False,
                                 apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE",
                                 use_triangles=True, bake_anim=False)
    assets[name] = obj
    obj.hide_render = True
    parts.clear()


def wheel(x, side, size):
    axis = (pi / 2, 0, 0)

    def disk(mat, y, radius, depth, edge=0.012):
        cylinder(mat, (x, side * y, size), radius, depth, axis, edge)

    disk("Ink", 0.972, size, 0.42, 0.065)
    disk("White", 1.178, size * 0.73, 0.042)
    disk("Glass", 1.196, size * 0.638, 0.025)
    for i in range(5):
        a = i * tau / 5
        box("Alloy", (x + cos(a)*size*.39, side*1.211, size+sin(a)*size*.39),
            (size*.52, .03, .073), .013, (0, -a + .16, 0))
    disk("Ink", 1.232, 0.121, 0.047)
    disk("Gold", 1.255, .082, .036)


def comet():
    # The chassis and glass share a low wedge silhouette.
    profile("Body", [(-2.04,.38,1.02,.91,1.01),(-1.55,.28,1.105,.99,1.095),
                     (-.66,.26,1.065,.89,1.01),(.75,.26,.96,.89,1.01),
                     (1.42,.26,.942,1,1.055),(2.09,.34,.694,.91,.93)], .115)
    profile("Ink", [(-2.08,.22,.55,.94,.96),(-1.6,.18,.5,.98,1),
                    (.86,.17,.38,.925,.96),(2.17,.19,.38,.98,.95)], .066)
    profile("Glass", [(-1.525,.945,1.112,.835,.81),(-.72,.93,1.573,.92,.72),
                      (.07,.87,1.582,.91,.702),(1.02,.84,.98,.86,.84)], .064)
    box("Body", (-.3,0,1.55), (.925,1.43,.13),.064)
    box("Ink",(-2.02,0,.765),(.175,1.88,.415),.085)
    box("Signal",(-2.105,0,.778),(.026,1.6,.063),.012)
    box("Body",(-2.115,0,.768),(.065,.565,.23),.032)
    for k in range(6):
        box("White" if k % 2 else "Ink",(-2.15,(k-2.5)*.068,.769),(.016,.069,.134))
    box("Ink",(2.09,0,.46),(.12,1.21,.24),.053)
    box("Gold",(2.155,0,.48),(.025,.13,.13),.012,(pi/4,0,0))

    for side in (-1,1):
        wheel(-1.32,side,.502)
        wheel(1.31,side,.437)
        box("Body",(0,side*.988,.28),(1.74,.135,.199),.042)
        box("White",(0,side*1.045,.305),(1.58,.04,.065),.012)
        # A-pillar, tapering down into the mirror.
        box("Body",(.55,side*.77,1.265),(1.106,.107,.105),.049,(0,.566,side*.16))
        box("Body",(-.672,side*.815,1.269),(.216,.14,.653),.052,
            (side*.41,.06,0))
        box("Ink",(.681,side*.998,1.054),(.095,.341,.09),.03)
        box("Body",(.693,side*1.126,1.122),(.217,.261,.156),.068)
        box("Glass",(.595,side*1.138,1.13),(.039,.17,.084),.017)
        # Racing stripes continue across roof, nose and wing.
        y = side*.181
        box("White",(-.3,y,1.612),(.856,.172,.021),.01)
        profile("White", [(1.01,.861,.969,.087,.087),(1.42,.829,.958,.087,.087),
                          (2.045,.57,.724,.081,.081)],.008,y)
        box("Ink",(2.056,side*.71,.547),(.156,.47,.216),.065,(0,.16,-side*.10))
        box("Lamp",(2.122,side*.72,.55),(.081,.389,.115),.04,(0,.16,-side*.10))
        # Triple lamps and stepped jet pipes remain readable from the chase view.
        for i in range(3):
            box("Signal",(-2.121,side*(.454+.158*i),.792),(.059,.103,.22),.027,
                (-side*.285,0,0))
        for mat,x,radius,depth in [("Alloy",-2.089,.147,.177),("Ink",-2.148,.112,.09),
                                   ("Lamp",-2.18,.073,.032)]:
            cylinder(mat,(x,side*.683,.39),radius,depth,(0,pi/2,0))
        box("Ink",(-1.818,side*.715,1.261),(.127,.116,.572),.026,(0,-.36,0))
        box("Body",(-1.916,side*1.096,1.496),(.509,.092,.315),.04,(0,.174,0))
        box("White",(-1.917,y,1.568),(.398,.172,.035),.014,(0,.166,0))

    box("Body",(-1.917,0,1.503),(.42,2.184,.121),.047,(0,.166,0))
    for i in (-2,-1,0,1,2):
        box("Glass",(-1.971,i*.167,.294),(.396,.046,.234),.019,(0,-.28,0))
    export("Comet")


def palm():
    def trunk(i):
        return Vector((.012*i*i, .035*i, .643*i))

    for i in range(11):
        stem = trunk(i+1) - trunk(i)
        cylinder("Honey" if i%3 else "Bark", trunk(i)+stem*.518, .53-.021*i,
                 stem.length+.11, stem.to_track_quat("Z","Y").to_euler(),
                 .049, 9, .4-.014*i)
    root = trunk(11)
    for i in range(11):
        a = i * tau / 11
        direction = Vector((cos(a), sin(a), 0))
        across = Vector((-sin(a), cos(a), 0))
        lower = i % 2 == 0
        rings = []
        for t in (0,.203,.42,.69,.885,1):
            mid = root + direction * (t * (4.75 if lower else 3.73))
            mid.z += (4.54 if lower else 7.74)*t - (6.65 if lower else 7.17)*t*t
            width = .077 + sin(pi*t) * (1.11 if lower else .933)
            ridge = Vector((0,0,.326*width))
            rings.append([mid+ridge,mid+across*width,mid-ridge*.36,mid-across*width])
        sweep("Leaf" if lower else "Lime",rings)
        if i%3 == 0:
            oval("Bark",root+direction*.552,(.38,.38,.48),False)
    export("Palm")


def scenery():
    for x,y,z,r in [(-6,0,3,3.1),(6,.4,3,3.8),(0,1,4.2,4.65),(-2,-3,2.5,2.8),(3,-3,2.8,3.0)]:
        oval("White",(x,y,z),(r*1.21,r,r))
    export("Cloud")
    cylinder("Ink",(0,0,.385),1.35,.769,edge=.18)
    cylinder("Signal",(0,0,.865),1.191,.713,edge=.112)
    cylinder("White",(0,0,2.027),.841,1.742,edge=.089,tip=.56)
    cylinder("Signal",(0,0,2.089),.793,.667,edge=.077,tip=.668)
    cylinder("Ink",(0,0,3.054),.673,.356,edge=.068)
    cylinder("Gold",(0,0,3.842),.456,1.218,edge=.132)
    oval("Signal",(0,0,4.445),(.625,.625,.435))
    export("Buoy")


def road():
    for i in (-1,1):
        box("Signal" if i<0 else "White", (i,0,.5),(2,.62,1),.087)
    export("Barrier")
    # Shared cross-section with integral edge rails and flush yellow inlay.
    half = [(13.22,0),(13.68,0),(13.94,0),(14.06,.09),(14.06,.36),
            (14.14,.44),(14.42,.44),(14.5,.36),(14.5,-.51),(14.38,-.63)]
    section = [(-y,z) for y,z in reversed(half)] + half
    for name,steps in (("Straight",1),("Ramp",10),("Bend",32),("Bank",32)):
        rings = []
        for i in range(steps+1):
            t = i/steps
            if name in ("Bend","Bank"):
                yaw = pi*t/4
                pos = Vector((75*sin(yaw),75*(1-cos(yaw)),0))
            else:
                yaw = 0
                pos = Vector((10*t,0,2*t*t if name=="Ramp" else 0))
            roll = -.235*sin(pi*t)**2 if name=="Bank" else 0
            right = Vector((-sin(yaw),cos(yaw),0))
            up = Vector((0,0,1))
            across = right*cos(roll) + up*sin(roll)
            normal = up*cos(roll) - right*sin(roll)
            rings.append([pos+across*y+normal*z for y,z in section])
        mesh = sweep("Orange", rings).data
        mesh.materials.append(materials["Gold"])
        mesh.materials.append(materials["Peach"])
        for face in list(mesh.polygons)[2:]:
            band = (face.index-2) % len(section)
            if band in (8,10):
                face.material_index = 1
            elif band < 7 or 11 < band < 19:
                face.material_index = 2
        export(name)


def structures():
    # Support is hung from its top centre under the plastic deck.
    box("Ink",(0,0,-.42),(2.9,26,.84),.18)
    for side in (-1,1):
        y = 7.5*side
        cylinder("Gold",(0,y,-5.2),1.08,9.5,edge=.14,tip=.86)
        cylinder("Signal",(0,y,-9.52),1.45,.96,edge=.15)
        cylinder("White",(0,y,-8.71),1.155,.88,edge=.08)
        box("Peach",(0,y+side*1.896,-2.969),(1.4,1.1,6.32),.13,(-side*.702,0,0))
    export("Support")

    box("Ink",(0,0,10),(1.5,32,2.5),.36)
    box("Gold",(0,0,11.26),(.93,30,.37),.17)
    for side in (-1,1):
        y = 14.94 * side
        box("Body",(0,y,5.02),(1.52,1.4,10.04),.27)
        box("Ink",(0,y,.63),(2.4,1.96,1.26),.16)
        for i in range(3):
            box("Lamp",(-.77,y,1.95+1.05*i),(.164,.84,.585),.07)
        for i in range(9):
            for row in (-1,1):
                mat = "White" if (row==1) == (i%2==0) else "Glass"
                box(mat,(-.764,side*(5.31+1.023*i),10+row*.509),(.108,1.02,1.018),.03)
    for i in range(-1,2):
        cylinder("Glass",(-.794,3*i,10),1.05,.21,(0,pi/2,0),.087)
        cylinder(["Signal","Gold","Lime"][i+1],(-.911,3*i,10),.824,.18,(0,pi/2,0),.076)
    export("Gate")


if "--road-only" not in sys.argv:
    comet()
    if "--comet-only" not in sys.argv:
        palm()
        scenery()
if "--comet-only" not in sys.argv:
    road()
    structures()
if "--preview-only" not in sys.argv:
    (EXPORT/"palette.json").write_text(json.dumps({k:linear(v) for k,v in palette.items()},indent=2)+"\n")


def render_previews():
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 8
    scene.cycles.max_bounces = 4
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.world.use_nodes = True
    sky = scene.world.node_tree.nodes["Background"].inputs
    sky["Color"].default_value = (.723,.868,1,1)
    sky["Strength"].default_value = .53

    bpy.ops.mesh.primitive_plane_add(size=240,location=(0,0,-.006))
    floor = bpy.context.object
    floor.data.materials.append(materials["Sky"])
    bpy.ops.object.camera_add()
    camera = scene.camera = bpy.context.object
    camera.data.type = "ORTHO"
    for offset, watts, size in [((4,-5,7), 860, 4), ((-3,5,5), 1060, 3), ((-6,-4,3), 330, 4)]:
        bpy.ops.object.light_add(type="AREA", location=offset)
        lamp = bpy.context.object
        lamp.data.energy = watts
        lamp.data.shape = "DISK"
        lamp.data.size = size
        lamp.rotation_euler = (-Vector(offset)).to_track_quat("-Z","Y").to_euler()

    only = next((arg.split("=",1)[1] for arg in sys.argv if arg.startswith("--asset=")), None)
    if only and only not in assets:
        raise ValueError(f"Unknown preview asset {only}")
    for name, obj in assets.items():
        if only and only != name:
            continue
        camera.data.ortho_scale = {"Palm":8.55, "Buoy":7.83}.get(name,7.06)
        obj.hide_render = False
        scale = 4.7 / max(obj.dimensions)
        lo = Vector([min(p[i] for p in obj.bound_box) for i in range(3)])
        hi = Vector([max(p[i] for p in obj.bound_box) for i in range(3)])
        obj.scale = (scale,) * 3
        obj.location = Vector((-(hi.x+lo.x)/2, -(hi.y+lo.y)/2, -lo.z)) * scale
        center = Vector((0,0,(hi.z-lo.z)*scale*.48))
        for rear in (False,True) if name=="Comet" else (False,):
            camera.location = center + Vector((-7 if rear or name=="Gate" else 7,-8,4.5))
            camera.rotation_euler = (center-camera.location).to_track_quat("-Z","Y").to_euler()
            scene.render.filepath = str(PREVIEW / (name + ("Rear" if rear else "") + ".png"))
            bpy.ops.render.render(write_still=True)
        obj.hide_render = True
        obj.scale = (1,1,1)
        obj.location = (0,0,0)


if "--export-only" not in sys.argv:
    render_previews()

