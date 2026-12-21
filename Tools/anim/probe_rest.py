import bpy, sys
from mathutils import Vector
path = sys.argv[sys.argv.index("--") + 1]
which = sys.argv[sys.argv.index("--") + 2]
bpy.ops.wm.read_factory_settings(use_empty=True)
if path.endswith(".glb"): bpy.ops.import_scene.gltf(filepath=path)
else: bpy.ops.import_scene.fbx(filepath=path)
a = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
print("ARMXF", a.location, a.rotation_euler, a.scale)
MW = a.matrix_world
names = {"hero": ["Spine2","Head","LeftShoulder","LeftArm","LeftForeArm","LeftHand","RightArm","LeftUpLeg","LeftLeg","LeftFoot","LeftToeBase"],
         "src": ["pelvis","spine_03","Head","clavicle_l","upperarm_l","lowerarm_l","hand_l","upperarm_r","thigh_l","calf_l","foot_l","ball_l"]}[which]
for n in names:
    b = a.data.bones[n]
    print("REST", n, tuple(round(x,3) for x in (MW @ b.head_local)), "dir", tuple(round(x,2) for x in ((MW.to_3x3() @ (b.tail_local-b.head_local)).normalized())))
# rest-pose note: pose bones are at rest at import unless action applied
