# Retargets one clip from a free humanoid pack (Quaternius Universal Animation Library, CC0) onto the hero's skeleton.
# Run: blender -b -P retarget.py -- <src file> <action name> <out dir> <clip name> [start=N] [end=N] [inplace=1] [preview=f1,f2,..]
# Method: hips + spine + head take the source's world rotation change (the hero keeps its own stance), arms and legs are
# aimed at the source's limb directions, hands/toes ride their forearm/foot. Nothing is hand-posed: every key comes from the source clip.
import bpy, sys, math
from mathutils import Vector, Matrix

ARGS = sys.argv[sys.argv.index("--") + 1:]
SRC, ACTION, OUT, NAME = ARGS[:4]
OPT = dict(a.split("=") for a in ARGS[4:] if "=" in a)
HERO = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/hero_mesh.fbx"

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=HERO)
hero = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
hero_mesh = [o for o in bpy.data.objects if o.type == 'MESH']
before = set(bpy.data.objects)
if SRC.endswith(".glb"):
    bpy.ops.import_scene.gltf(filepath=SRC)
else:
    bpy.ops.import_scene.fbx(filepath=SRC)
src = [o for o in bpy.data.objects if o.type == 'ARMATURE' and o not in before][0]
for o in list(bpy.data.objects):
    if o.type == 'MESH' and o not in hero_mesh:
        bpy.data.objects.remove(o)
act = [a for a in bpy.data.actions if a.name == ACTION or a.name.endswith("|" + ACTION)][0]
src.animation_data_create()
src.animation_data.action = act
A0, A1 = int(act.frame_range[0]), int(act.frame_range[1])
F0, F1 = int(OPT.get("start", A0)), int(OPT.get("end", A1))
sc = bpy.context.scene

HP = hero.pose.bones
SP = src.pose.bones
for b in HP: b.rotation_mode = 'QUATERNION'
bpy.context.view_layer.objects.active = hero
bpy.ops.object.mode_set(mode='POSE')

def up(): bpy.context.view_layer.update()
def hw(n): return hero.matrix_world @ HP[n].head
def hrot(n): return (hero.matrix_world @ HP[n].matrix).to_3x3().normalized()
def sw(n): return src.matrix_world @ SP[n].head
def srot(n): return (src.matrix_world @ SP[n].matrix).to_3x3().normalized()
def srot0(n): return (src.matrix_world @ src.data.bones[n].matrix_local).to_3x3().normalized()

def set_rot(n, R3):
    h = hw(n)
    M = Matrix.Translation(h) @ (R3 * HSC).to_4x4()
    HP[n].matrix = hero.matrix_world.inverted() @ M
    up()

def aim(n, child, target):
    cur = (hw(child) - hw(n)).normalized()
    q = cur.rotation_difference(target.normalized())
    h = hw(n)
    R = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h)
    HP[n].matrix = hero.matrix_world.inverted() @ (R @ (hero.matrix_world @ HP[n].matrix))
    up()

# ---- rest data
sc.frame_set(F0); up()
hero_rest_loc = hero.location.copy()
hero_rest_rot = hero.rotation_euler.copy()
hero_rest_mw = hero.matrix_world.copy()
HSC = hero_rest_mw.to_scale().x
HR0 = {n: hrot(n) for n in HP.keys()}
HIPS_R0 = hero_rest_mw.to_3x3().normalized()
print('HSC', hero_rest_mw.to_scale())
s_pel0 = srot0("pelvis")
sc.frame_set(F0); up()
src_p0 = sw("pelvis").copy()
# hero hips world height (m) vs source pelvis height at rest (m): both rigs stand ~0.9 m at the hips
hero_hip_h = hero_rest_mw.translation.z
SCALE = 1.0

PAIRS = {  # hero bone -> source bone (delta rotation)
    "Spine": "spine_01", "Spine1": "spine_02", "Spine2": "spine_03", "Neck": "neck_01", "Head": "Head",
    "LeftShoulder": "clavicle_l", "RightShoulder": "clavicle_r",
}
AIMS = [  # hero bone, hero child, source bone, source child
    ("LeftArm", "LeftForeArm", "upperarm_l", "lowerarm_l"), ("LeftForeArm", "LeftHand", "lowerarm_l", "hand_l"),
    ("RightArm", "RightForeArm", "upperarm_r", "lowerarm_r"), ("RightForeArm", "RightHand", "lowerarm_r", "hand_r"),
    ("LeftUpLeg", "LeftLeg", "thigh_l", "calf_l"), ("LeftLeg", "LeftFoot", "calf_l", "foot_l"),
    ("RightUpLeg", "RightLeg", "thigh_r", "calf_r"), ("RightLeg", "RightFoot", "calf_r", "foot_r"),
    ("LeftFoot", "LeftToeBase", "foot_l", "ball_l"), ("RightFoot", "RightToeBase", "foot_r", "ball_r"),
]
RIDE = [("LeftHand", "LeftForeArm"), ("RightHand", "RightForeArm"), ("LeftToeBase", "LeftFoot"), ("RightToeBase", "RightFoot")]

def sample(f):
    sc.frame_set(f); up()
    # hips
    D = srot("pelvis") @ s_pel0.inverted()
    R = D @ HIPS_R0
    p = sw("pelvis")
    if OPT.get("inplace", "1") == "1":
        pos = Vector((hero_rest_mw.translation.x, hero_rest_mw.translation.y, p.z * SCALE))
        pos.x += (p.x - src_p0.x) * 0.0
    else:
        pos = Vector((hero_rest_mw.translation.x + (p.x - src_p0.x), hero_rest_mw.translation.y + (p.y - src_p0.y), p.z))
    # keep the hero's own hip-to-ground offset relation: lift by the difference of rest heights
    M = Matrix.Translation(pos) @ (R * HSC).to_4x4()
    hero.matrix_world = M
    up()
    order = ["Spine", "Spine1", "Spine2", "Neck", "Head", "LeftShoulder", "RightShoulder"]
    for n in order:
        sn = PAIRS[n]
        Dn = srot(sn) @ srot0(sn).inverted()
        set_rot(n, Dn @ HR0[n])
    for hn, hc, sn, sc_ in AIMS[:8]:
        aim(hn, hc, sw(sc_) - sw(sn))
    for hn, hc, sn, sc_ in AIMS[8:]:
        aim(hn, hc, sw(sc_) - sw(sn))
    # hands and toes ride their parent segment
    for n, par in RIDE:
        rel = HR0[par].inverted() @ HR0[n]
        set_rot(n, hrot(par) @ rel)

def key_all(frame):
    for b in HP:
        b.keyframe_insert("location", frame=frame)
        b.keyframe_insert("rotation_quaternion", frame=frame)
    hero.keyframe_insert("location", frame=frame)
    hero.keyframe_insert("rotation_euler", frame=frame)

def setup_render():
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.render.resolution_x, sc.render.resolution_y = 480, 480
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'SINGLE'
    sc.display.shading.single_color = (0.75, 0.75, 0.8)
    sc.render.film_transparent = False
    cam_d = bpy.data.cameras.new("c")
    cam_d.type = 'ORTHO'
    cam_d.ortho_scale = 2.4
    cam = bpy.data.objects.new("c", cam_d)
    sc.collection.objects.link(cam)
    sc.camera = cam
    return cam

def render(tag):
    cam = sc.camera
    for vn, loc, rot in (("side", (4, 0, 1.0), (math.radians(90), 0, math.radians(90))), ("front", (0, -4, 1.0), (math.radians(90), 0, 0))):
        cam.location = loc
        cam.rotation_euler = rot
        sc.render.filepath = "%s/prev_%s_%s.png" % (OUT, tag, vn)
        bpy.ops.render.render(write_still=True)

if "preview" in OPT:
    import os
    setup_render()
    for f in [int(x) for x in OPT["preview"].split(",")]:
        sample(f)
        render("%s_f%02d" % (NAME, f))
        print("PREVIEW f%d" % f, "hipsz %.3f" % hero.matrix_world.translation.z, "LHand", tuple(round(x,2) for x in hw("LeftHand")), "RHand", tuple(round(x,2) for x in hw("RightHand")))
else:
    out_act = bpy.data.actions.new(NAME)
    hero.animation_data_create()
    hero.animation_data.action = out_act
    n = 0
    for f in range(F0, F1 + 1):
        sample(f)
        # re-key hips object transform (location/rotation_euler follow matrix_world)
        key_all(1 + n)
        n += 1
    sc.frame_start, sc.frame_end = 1, n
    src.animation_data.action = None
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.object.select_all(action='DESELECT')
    hero.select_set(True)
    bpy.context.view_layer.objects.active = hero
    bpy.ops.export_scene.fbx(filepath="%s/%s.fbx" % (OUT, NAME), object_types={'ARMATURE'}, use_selection=True, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_simplify_factor=0.0, use_armature_deform_only=False)
    print("RETARGET done %s frames=%d" % (NAME, n))
