import bpy, sys, math
from mathutils import Vector
SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/"
OUT = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "hero_mesh.fbx")
for o in bpy.data.objects:
    if o.type == 'MESH':
        bb = [o.matrix_world @ Vector(c) for c in o.bound_box]
        print("MESH", o.name, len(o.data.vertices), "min", [round(min(v[i] for v in bb),2) for i in range(3)], "max", [round(max(v[i] for v in bb),2) for i in range(3)], "vg", [g.name for g in o.vertex_groups][:30], "mats", [m.name for m in o.data.materials])
    if o.type == 'ARMATURE': print("ARM", o.name, o.location[:], o.scale[:])
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'SINGLE'; sc.display.shading.single_color = (0.8,0.8,0.8)
sc.render.resolution_x = 700; sc.render.resolution_y = 900
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type='ORTHO'; cam.data.ortho_scale = 2.4
for name, loc, rot in (("front",(0,-6,0.95),(90,0,0)),("side",(6,0,0.95),(90,0,90))):
    cam.location = loc; cam.rotation_euler = [math.radians(x) for x in rot]
    sc.render.filepath = OUT + "/hero_%s.png" % name
    bpy.ops.render.render(write_still=True)
