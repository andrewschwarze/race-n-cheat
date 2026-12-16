"""Validate the exported kit in a fresh Blender background session."""
import json
from pathlib import Path

import bpy
import bmesh
from mathutils import Vector

EXPORT = Path(__file__).resolve().parents[1] / "Exports"
PALETTE = json.loads((EXPORT/"palette.json").read_text())
# Approximate Blender-space bounding boxes in metres. Recheck after design changes.
BOUNDS = {
    "Comet": (4.376, 2.546, 1.684),
    "Palm": (9.33, 9.07, 9.45),
    "Buoy": (2.70, 2.70, 4.88),
    "Cloud": (20.35, 11.65, 9.65),
    "Straight": (10, 29, 1.07),
    "Ramp": (10, 29, 3.07),
    "Bend": (63.29, 46.72, 1.07),
    "Bank": (63.29, 46.72, 7.75),
    "Barrier": (4, .62, 1),
    "Gate": (2.4, 32, 11.45),
    "Support": (2.9, 26, 10),
}
assert bpy.app.background
for name, size in BOUNDS.items():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.fbx_import(filepath=str(EXPORT / f"{name}.fbx"))
    obj, = bpy.context.scene.objects
    assert obj.type == "MESH" and obj.location.length < .001, name
    assert {m.name for m in obj.data.materials} <= PALETTE.keys(), name
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    mesh.transform(obj.matrix_world)
    mesh.normal_update()
    lo = Vector([min(v.co[i] for v in mesh.verts) for i in range(3)])
    hi = Vector([max(v.co[i] for v in mesh.verts) for i in range(3)])
    print(name, len(mesh.faces), "triangles", lo, hi)
    assert ((hi-lo) - Vector(size)).length < .03, name
    assert all(e.is_contiguous for e in mesh.edges), name
    assert mesh.calc_volume(signed=True) > 0, name
    assert all(f.calc_area() > 1e-10 for f in mesh.faces), name
    if name == "Comet":
        assert abs(lo.z) < .001
        assert "Body" in obj.data.materials
        # The rear light cluster is behind the pivot.
        signals = [f for f in mesh.faces if obj.data.materials[f.material_index].name == "Signal"]
        assert signals and all(f.calc_center_median().x < -2 for f in signals)
    mesh.free()
print(f"{len(BOUNDS)} FBX reimports verified.")
