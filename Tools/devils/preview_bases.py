import bpy, sys, math
from mathutils import Vector
D = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/ThirdParty/quaternius_ultimate_monsters/dl/Big/FBX/"
OUT = sys.argv[sys.argv.index("--") + 1]
names = sys.argv[sys.argv.index("--") + 2:]
for n in names:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=D + n + ".fbx")
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    if n == names[0]:
        print("BONES", [b.name for b in arm.data.bones])
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'MATERIAL'
    sc.render.resolution_x = 500; sc.render.resolution_y = 560
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = 3.2
    for vn, loc, rot in (("f", (0,-8,1.1), (90,0,0)), ("s", (8,0,1.1), (90,0,90))):
        cam.location = loc; cam.rotation_euler = [math.radians(x) for x in rot]
        sc.render.filepath = "%s/base_%s_%s.png" % (OUT, n, vn)
        bpy.ops.render.render(write_still=True)
