# Authors the hero's defensive clips (parry, block) on the SAME skeleton as the existing clips.
# Run:  blender -b -P author_moves.py -- <out_dir> [preview]
# Both hands keep hold of their own sickle: each hand is placed by a 2-bone arm solve to a target in chest space and the
# sickle (skinned rigidly to the hand) is aimed, so hand + blade always move as one. The script measures the blade
# tip/chest and blade/blade clearance every frame and prints the worst values.
import bpy, sys, math
from mathutils import Vector, Matrix, Quaternion

SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/"
ARGS = sys.argv[sys.argv.index("--") + 1:]
OUT = ARGS[0]
PREVIEW = "preview" in ARGS

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "hero_mesh.fbx")
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
mesh = [o for o in bpy.data.objects if o.type == 'MESH'][0]
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='POSE')
PB = arm.pose.bones
for b in PB:
    b.rotation_mode = 'QUATERNION'
MW = arm.matrix_world.copy()
MWI = MW.inverted()


def upd():
    bpy.context.view_layer.update()


def head_w(n):
    return MW @ PB[n].head


def rot3_w(n):
    return (MW @ PB[n].matrix).to_3x3().normalized()


def aim_bone(n, target_dir):
    """Rotate bone n about its head so its head->tail axis points along target_dir (world)."""
    cur = (rot3_w(n) @ Vector((0, 1, 0))).normalized()
    q = cur.rotation_difference(target_dir.normalized())
    h = head_w(n)
    R = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h)
    PB[n].matrix = MWI @ (R @ (MW @ PB[n].matrix))
    upd()


def rotate_world(n, axis, deg, pivot=None):
    h = pivot if pivot is not None else head_w(n)
    R = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, Vector(axis)) @ Matrix.Translation(-h)
    PB[n].matrix = MWI @ (R @ (MW @ PB[n].matrix))
    upd()


def reset_pose():
    for b in PB:
        b.location = (0, 0, 0)
        b.rotation_quaternion = (1, 0, 0, 0)
    arm.location = REST_LOC
    arm.rotation_euler = REST_ROT
    upd()


REST_LOC = arm.location.copy()
REST_ROT = arm.rotation_euler.copy()
reset_pose()

# ---- rest measurements (world space, idle stance)
REST = {b.name: (head_w(b.name), rot3_w(b.name)) for b in PB}
S2_REST_POS, S2_REST_ROT = REST["Spine2"]
L1 = {s: (head_w(s + "ForeArm") - head_w(s + "Arm")).length for s in ("Left", "Right")}
L2 = {s: (head_w(s + "Hand") - head_w(s + "ForeArm")).length for s in ("Left", "Right")}

# sickle geometry per hand: shaft axis (hand -> blade centroid) and blade tip, in the hand bone's local frame
vg = {g.index: g.name for g in mesh.vertex_groups}
SICKLE = {}
for s in ("Left", "Right"):
    pts = []
    for v in mesh.data.vertices:
        w = {vg[g.group]: g.weight for g in v.groups}
        if w.get(s + "Hand", 0) > 0.6:
            pts.append(mesh.matrix_world @ v.co)
    hh = head_w(s + "Hand")
    far = max(pts, key=lambda p: (p - hh).length)
    cen = sum(pts, Vector()) / len(pts)
    inv = REST[s + "Hand"][1].inverted()
    SICKLE[s] = {"shaft_local": inv @ (cen - hh).normalized(), "tip_local": inv @ (far - hh), "pts_local": [inv @ (p - hh) for p in pts]}


def hand_axes(s):
    return rot3_w(s + "Hand")


def place_sickle(s, shaft_dir, roll_deg):
    n = s + "Hand"
    cur = (rot3_w(n) @ SICKLE[s]["shaft_local"]).normalized()
    q = cur.rotation_difference(shaft_dir.normalized())
    h = head_w(n)
    R = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h)
    PB[n].matrix = MWI @ (R @ (MW @ PB[n].matrix))
    upd()
    if abs(roll_deg) > 1e-4:
        rotate_world(n, shaft_dir, roll_deg)


def solve_arm(s, target, pole):
    sh = head_w(s + "Arm")
    d_vec = target - sh
    d = min(d_vec.length, L1[s] + L2[s] - 1e-3)
    d = max(d, abs(L1[s] - L2[s]) + 1e-3)
    dirST = d_vec.normalized()
    a = (L1[s] ** 2 - L2[s] ** 2 + d * d) / (2 * d)
    hgt = math.sqrt(max(L1[s] ** 2 - a * a, 0.0))
    p = pole - sh
    p = (p - dirST * p.dot(dirST)).normalized()
    elbow = sh + dirST * a + p * hgt
    aim_bone(s + "Arm", elbow - sh)
    aim_bone(s + "ForeArm", (sh + dirST * d) - elbow)
    # hand bone follows the forearm; its head is now at the target (clamped)


def chest_to_world(off):
    """Offset given in the idle stance's world axes, carried with the current chest orientation."""
    cur = rot3_w("Spine2")
    delta = cur @ S2_REST_ROT.inverted()
    return head_w("Spine2") + delta @ Vector(off)


SPEC_KEYS = ["torso_pitch", "torso_twist", "torso_roll", "head_pitch", "head_yaw", "root_dz",
             "lx", "ly", "lz", "rx", "ry", "rz", "l_shaft", "r_shaft", "l_roll", "r_roll", "l_pole", "r_pole"]


def pose_from(spec):
    reset_pose()
    # whole-body drop / lean (armature object carries the hips)
    arm.location = REST_LOC + Vector((0, 0, spec["root_dz"]))
    upd()
    # torso: pitch about the world X axis (positive = lean forward = toward -Y), twist about Z, roll about Y
    for n, f in (("Spine", 0.35), ("Spine1", 0.35), ("Spine2", 0.30)):
        rotate_world(n, (1, 0, 0), -spec["torso_pitch"] * f)
        rotate_world(n, (0, 0, 1), spec["torso_twist"] * f)
        rotate_world(n, (0, 1, 0), spec["torso_roll"] * f)
    rotate_world("Neck", (1, 0, 0), -spec["head_pitch"] * 0.4)
    rotate_world("Head", (1, 0, 0), -spec["head_pitch"] * 0.6)
    rotate_world("Head", (0, 0, 1), spec["head_yaw"])
    for s, k in (("Left", "l"), ("Right", "r")):
        tgt = chest_to_world((spec[k + "x"], spec[k + "y"], spec[k + "z"]))
        sh = head_w(s + "Arm")
        sign = 1.0 if s == "Left" else -1.0
        pole = sh + Vector((sign * 0.45, -0.05, -0.55)) if spec[k + "_pole"] == 0 else sh + Vector(spec[k + "_pole"])
        solve_arm(s, tgt, pole)
        place_sickle(s, Vector(spec[k + "_shaft"]), spec[k + "_roll"])


def lerp_spec(a, b, t):
    t = t * t * (3 - 2 * t)
    out = {}
    for k in a:
        va, vb = a[k], b[k]
        if isinstance(va, (tuple, list)):
            out[k] = tuple(x + (y - x) * t for x, y in zip(va, vb))
        else:
            out[k] = va + (vb - va) * t
    return out


def sample(keys, f):
    ks = sorted(keys)
    if f <= ks[0]:
        return dict(keys[ks[0]])
    for i in range(len(ks) - 1):
        if ks[i] <= f <= ks[i + 1]:
            return lerp_spec(keys[ks[i]], keys[ks[i + 1]], (f - ks[i]) / (ks[i + 1] - ks[i]))
    return dict(keys[ks[-1]])


def make(**kw):
    base = dict(torso_pitch=0, torso_twist=0, torso_roll=0, head_pitch=0, head_yaw=0, root_dz=0,
                lx=0.28, ly=-0.28, lz=-0.58, rx=-0.45, ry=0.18, rz=-0.52,
                l_shaft=(0.07, -0.35, -0.3), r_shaft=(-0.38, 0.0, -0.32), l_roll=0, r_roll=0, l_pole=0, r_pole=0)
    base.update(kw)
    return base


def idle_spec():
    # measured from the idle stance itself so frame 0 matches the existing idle (no pop)
    reset_pose()
    sp = make()
    for s, k in (("Left", "l"), ("Right", "r")):
        rel = S2_REST_ROT.inverted() @ (head_w(s + "Hand") - S2_REST_POS)
        sp[k + "x"], sp[k + "y"], sp[k + "z"] = tuple(S2_REST_ROT @ rel)
        sp[k + "_shaft"] = tuple((rot3_w(s + "Hand") @ SICKLE[s]["shaft_local"]).normalized())
    return sp


IDLE = idle_spec()
print("IDLE_SPEC", {k: (tuple(round(x, 3) for x in v) if isinstance(v, tuple) else round(v, 3)) for k, v in IDLE.items() if k[0] in 'lr' and len(k) <= 7})


def spec(**kw):
    s = dict(IDLE)
    s.update(kw)
    return s


# ------------------------------------------------------------------------------------------ the clips
# Parry: wind-up (hands drop and coil), snap into a crossed guard, hold the clash, recover.
CROSS_L = dict(lx=0.13, ly=-0.60, lz=-0.10, l_shaft=(-0.50, -0.20, 0.84), l_roll=0)
CROSS_R = dict(rx=-0.22, ry=-0.68, rz=-0.06, r_shaft=(0.50, -0.20, 0.84), r_roll=0)
PARRY = {
    0: spec(),
    3: spec(torso_pitch=5, torso_twist=-10, root_dz=0.0, lx=0.30, ly=-0.20, lz=-0.45, rx=-0.40, ry=0.0, rz=-0.35),
    5: spec(torso_pitch=-5, torso_twist=6, head_pitch=-2, **CROSS_L, **CROSS_R),
    7: spec(torso_pitch=-6, torso_twist=4, head_pitch=-2, **CROSS_L, **CROSS_R),
    9: spec(torso_pitch=-5, torso_twist=8, head_pitch=-2, **dict(CROSS_L, lx=0.13, lz=0.03), **dict(CROSS_R, rx=-0.17, rz=0.08)),
    13: spec(torso_pitch=-2, torso_twist=0, lx=0.24, ly=-0.35, lz=-0.40, rx=-0.40, ry=0.05, rz=-0.38),
    16: spec(),
}
BLOCK_GUARD = dict(torso_pitch=4, torso_twist=4, head_pitch=3, root_dz=-0.04,
                   lx=0.12, ly=-0.55, lz=-0.02, l_shaft=(-0.55, -0.15, 0.82),
                   rx=-0.20, ry=-0.63, rz=0.04, r_shaft=(0.55, -0.15, 0.82))
BLOCK_ENTER = {0: spec(), 3: spec(torso_pitch=-4, lx=0.30, ly=-0.22, lz=-0.40, rx=-0.42, ry=0.02, rz=-0.35), 8: spec(**BLOCK_GUARD)}
BLOCK_HOLD = {
    0: spec(**BLOCK_GUARD),
    12: spec(**dict(BLOCK_GUARD, torso_pitch=8, lz=0.12, rz=0.18, root_dz=-0.05)),
    24: spec(**BLOCK_GUARD),
}
BLOCK_HIT = {
    0: spec(**BLOCK_GUARD),
    2: spec(**dict(BLOCK_GUARD, torso_pitch=-6, head_pitch=-5, ly=-0.44, ry=-0.48, root_dz=-0.02)),
    5: spec(**dict(BLOCK_GUARD, torso_pitch=4, ly=-0.52, ry=-0.57)),
    9: spec(**BLOCK_GUARD),
}
# Hit reaction: the chest snaps back, head whips, arms fling wide, then he recovers his guard.
HURT = {
    0: spec(),
    2: spec(torso_pitch=-17, torso_twist=-9, head_pitch=-16, head_yaw=7, root_dz=-0.035, lx=0.50, ly=0.06, lz=-0.34, rx=-0.62, ry=0.28, rz=-0.30),
    5: spec(torso_pitch=-11, torso_twist=-5, head_pitch=-9, head_yaw=4, root_dz=-0.05, lx=0.42, ly=-0.05, lz=-0.44, rx=-0.55, ry=0.18, rz=-0.40),
    10: spec(torso_pitch=2, torso_twist=0, head_pitch=0, root_dz=-0.02),
    13: spec(),
}
# Dodge: sink into a low crouch with the weight forward, sickles tucked, then rise out of it.
DODGE = {
    0: spec(),
    3: spec(torso_pitch=32, torso_twist=-14, head_pitch=-6, root_dz=-0.30, lx=0.24, ly=-0.12, lz=-0.40, rx=-0.34, ry=-0.02, rz=-0.34),
    8: spec(torso_pitch=36, torso_twist=-22, head_pitch=-8, root_dz=-0.34, lx=0.22, ly=-0.10, lz=-0.38, rx=-0.32, ry=0.0, rz=-0.32),
    12: spec(torso_pitch=14, torso_twist=-6, root_dz=-0.12),
    15: spec(),
}
CLIPS = {"Hero_HitReact": (HURT, 13), "Hero_Dodge": (DODGE, 15), "Hero_Parry": (PARRY, 16), "Hero_Block_Enter": (BLOCK_ENTER, 8), "Hero_Block_Hold": (BLOCK_HOLD, 24), "Hero_Block_Hit": (BLOCK_HIT, 9)}


# ------------------------------------------------------------------------------------------ checks
def blade_points(s):
    n = s + "Hand"
    R = rot3_w(n)
    h = head_w(n)
    return [h + R @ p for p in SICKLE[s]["pts_local"]]


def metrics():
    chest = head_w("Spine2")
    head = head_w("Head")
    lp, rp = blade_points("Left"), blade_points("Right")
    d_head = min(min((p - head).length for p in lp), min((p - head).length for p in rp))
    d_blades = min((a - b).length for a in lp[::6] for b in rp[::6])
    grip = max((head_w("LeftHand") - (head_w("LeftForeArm") + (head_w("LeftHand") - head_w("LeftForeArm")))).length, 0)
    return d_head, d_blades


# ------------------------------------------------------------------------------------------ render setup
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'SINGLE'
sc.display.shading.single_color = (0.82, 0.82, 0.84)
sc.render.resolution_x = 520
sc.render.resolution_y = 640
sc.render.film_transparent = False
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 2.0
VIEWS = {"front": ((0, -6, 1.05), (90, 0, 0)), "side": ((-6, 0, 1.05), (90, 0, -90)), "q": ((-4.2, -4.2, 1.05), (90, 0, -45))}


def render(name):
    for vn, (loc, rot) in VIEWS.items():
        cam.location = loc
        cam.rotation_euler = [math.radians(x) for x in rot]
        sc.render.filepath = "%s/prev_%s_%s.png" % (OUT, name, vn)
        bpy.ops.render.render(write_still=True)


def key_all(frame):
    for b in PB:
        b.keyframe_insert("location", frame=frame)
        b.keyframe_insert("rotation_quaternion", frame=frame)
    arm.keyframe_insert("location", frame=frame)
    arm.keyframe_insert("rotation_euler", frame=frame)


if PREVIEW:
    which = [a for a in ARGS if a.startswith("clip=")]
    clip = which[0][5:] if which else "Hero_Parry"
    frames = [int(x) for x in [a for a in ARGS if a.startswith("frames=")][0][7:].split(",")] if any(a.startswith("frames=") for a in ARGS) else [0, 5, 9]
    keys, n = CLIPS[clip]
    for f in frames:
        pose_from(sample(keys, f))
        dh, db = metrics()
        print("METRIC %s f%d blade-to-head %.3f m, blade-to-blade %.3f m" % (clip, f, dh, db))
        render("%s_f%02d" % (clip, f))
else:
    import os
    for clip, (keys, n) in CLIPS.items():
        act = bpy.data.actions.new(clip)
        arm.animation_data_create()
        arm.animation_data.action = act
        worst_head, worst_blade = 9.0, 9.0
        for f in range(0, n + 1):
            pose_from(sample(keys, f))
            dh, db = metrics()
            worst_head = min(worst_head, dh)
            worst_blade = min(worst_blade, db)
            key_all(f + 1)
        sc.frame_start, sc.frame_end = 1, n + 1
        print("CLIP %s frames=%d closest blade-to-head %.3f m, closest blade-to-blade %.3f m" % (clip, n + 1, worst_head, worst_blade))
        bpy.ops.object.mode_set(mode='OBJECT')
        bpy.ops.object.select_all(action='DESELECT')
        arm.select_set(True)
        bpy.ops.export_scene.fbx(filepath="%s/%s.fbx" % (OUT, clip), object_types={'ARMATURE'}, use_selection=True, add_leaf_bones=False,
                                 bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                                 bake_anim_simplify_factor=0.0, use_armature_deform_only=False)
        bpy.ops.object.mode_set(mode='POSE')
        arm.animation_data.action = None
        for c in list(act.fcurves) if hasattr(act, "fcurves") else []:
            pass
print("AUTHOR done")
