# blender -b -P build_devil.py -- <devil> <out_dir> [preview]
# devils: stitchmouth (base Yeti), hookcrawler (base Dino), bellbrute (base Orc)
import bpy, sys, os, math
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import devil_lib as L

argv = sys.argv[sys.argv.index("--") + 1:]
NAME, OUT = argv[0], argv[1]
PREVIEW = "preview" in argv
os.makedirs(OUT, exist_ok=True)

EXTRA = {0: L.srgb("#e7dcc4"), 1: L.srgb("#2a2830"), 2: L.srgb("#a3112a"), 3: L.srgb("#0b0b0d"), 4: L.srgb("#8a4a22"), 5: L.srgb("#c2b04e"), 6: L.srgb("#5d5560"), 7: L.srgb("#ff3b2f")}
BONE, IRON, BLOOD, INK, RUST, SICK, ASH, GLOW = [(i, 31) for i in range(8)]


def mirror(p):
    return Vector((-p[0], p[1], p[2]))


def build_stitchmouth():
    L.reset()
    arm, meshes = L.import_base("Big/FBX/Yeti.fbx")
    body = meshes[0]
    L.UV_NAME = body.data.uv_layers[0].name
    pal = {0: L.srgb("#0b0b0d"), 1: L.srgb("#ffd21a"), 2: L.srgb("#4a2f4d"), 3: L.srgb("#9a8090"), 4: L.srgb("#9a8090"), 5: L.srgb("#240710")}
    img = L.build_atlas(OUT + "/T_StitchMouth.png", None, pal, EXTRA, 17)
    mat = L.make_material("M_StitchMouth", img)
    body.data.materials.clear(); body.data.materials.append(mat)
    # --- reshape: long dangling arms, narrower ribcage and waist, head pushed forward and down (a stoop)
    L.grow_arms(body, (1.32, 0.92, 0.92))
    L.grow(body, ["Abdomen", "Hips", "Torso"], (0.86, 0.9, 1.0), (0, 0.25, 1.4))
    L.shift(body, ["Head", "Neck"], (0, -0.14, -0.12))
    L.grow(body, ["Head"], (0.9, 1.0, 1.12), (0, -0.2, 2.1))
    L.reshape_eyes(body, {(0, 17), (1, 17)}, sz=0.32, sx=0.9, tilt=0.55)
    L.melt_cell(body, (5, 17), L.centroid(body, [(5, 17)]), 0.03)   # lolling tongue and the friendly mouth interior
    E = L.centroid(body, [(1, 17)], 1); M = L.centroid(body, [(4, 17)])
    L.dent(body, (0, E.y - 0.08, E.z - 0.05), 0.26, (0, 0.17, 0))   # flatten the big round nose
    for s in (1, -1):
        L.dent(body, (s * E.x, E.y - 0.02, E.z), 0.2, (0, 0.05, 0))    # sunken sockets
    ex, ey, ez = abs(E.x), E.y - 0.03, E.z
    top = L.head_top(body)
    parts = []
    # --- heavy brow, slanted hard toward the nose
    for s in (1, -1):
        parts.append(L.tube("brow", [(s * (ex + 0.22), ey, ez + 0.20), (s * ex, ey - 0.06, ez + 0.13), (s * (ex - 0.22), ey - 0.08, ez + 0.05)], [0.05, 0.075, 0.05], "Head", INK, mat, flat=0.8))
    # --- sewn-shut grin: wide thread, ladder stitches, torn cheek scars
    mz, my = M.z - 0.16, M.y - 0.1
    parts.append(L.tube("thread", L.bez((-0.40, my + 0.06, mz + 0.03), (0, my - 0.07, mz - 0.03), (0.40, my + 0.06, mz + 0.03), 16), 0.022, "Head", INK, mat, sides=6))
    for i in range(11):
        x = -0.36 + i * 0.072
        yy = my - 0.065 * (1 - (x / 0.4) ** 2) + 0.06 * (x / 0.4) ** 2
        parts.append(L.tube("st", [(x - 0.015, yy, mz + 0.065), (x + 0.015, yy - 0.01, mz - 0.065)], 0.014, "Head", INK, mat, sides=5))
        parts.append(L.blob("knot", (x, yy - 0.012, mz + 0.07), (0.022, 0.022, 0.018), "Head", INK, mat))
    for s in (1, -1):
        parts.append(L.tube("scar", L.bez((s * 0.42, my + 0.08, mz + 0.03), (s * 0.58, my + 0.05, mz + 0.2), (s * 0.60, ey + 0.05, ez - 0.14), 10), [0.03, 0.026, 0.016], "Head", BLOOD, mat, sides=5))
    # --- horns: ridged, uneven, growing out of torn skin
    parts.append(L.horn("horn", L.bez((0.30, ey + 0.38, top - 0.14), (0.54, ey + 0.30, top + 0.28), (0.40, ey + 0.05, top + 0.55), 16), 0.10, "Head", BONE, mat))
    parts.append(L.horn("horn", L.bez((-0.30, ey + 0.38, top - 0.14), (-0.44, ey + 0.34, top + 0.12), (-0.52, ey + 0.25, top + 0.26), 12), 0.09, "Head", BONE, mat))
    for s in (1, -1):
        parts.append(L.blob("hornroot", (s * 0.30, ey + 0.38, top - 0.12), (0.14, 0.14, 0.05), "Head", ASH, mat))
    # --- exposed ribs, stuck through the skin
    for k, z in enumerate((1.34, 1.48, 1.62)):
        for s in (1, -1):
            w = 0.34 - 0.03 * k
            parts.append(L.tube("rib", L.bez((s * 0.05, -0.22, z), (s * w * 0.9, -0.20, z + 0.02), (s * (w + 0.1), 0.12, z - 0.04), 14), [0.036, 0.028, 0.026, 0.028, 0.025, 0.024, 0.026, 0.023, 0.022, 0.024, 0.02, 0.02, 0.024, 0.028], "Torso", BONE, mat, sides=7, flat=0.8))
    parts.append(L.tube("sternum", [(0, -0.24, 1.28), (0, -0.25, 1.52), (0, -0.24, 1.70)], [0.03, 0.04, 0.03], "Torso", BONE, mat, sides=6, flat=0.7))
    # --- spine blades down the back
    for i, z in enumerate((1.5, 1.68, 1.86, 2.04)):
        parts.append(L.tube("spine", [(0, 0.60 - 0.01 * i, z), (0, 0.72 - 0.01 * i, z + 0.12), (0, 0.80, z + 0.30 + 0.02 * i)], [0.05, 0.04, 0.008], "Torso", BONE, mat, sides=6, flat=0.55))
    # --- shoulder bone spurs
    for s in (1, -1):
        parts.append(L.horn("spur", [(s * 0.46, 0.12, 1.98), (s * 0.58, 0.10, 2.18), (s * 0.54, 0.0, 2.42)], 0.09, "Torso", BONE, mat, ridges=0))
    # --- tendrils: long ropes of flesh with hooked tips hanging off the back
    for i, (x, z) in enumerate(((0.16, 1.9), (-0.2, 1.75), (0.28, 1.55), (-0.1, 1.5))):
        sx = 1 if x > 0 else -1
        parts.append(L.tube("tendril", [(x, 0.62, z), (x + 0.1 * sx, 0.78, z - 0.35), (x + 0.2 * sx, 0.72, z - 0.75), (x + 0.15 * sx, 0.55, z - 1.12), (x + 0.28 * sx, 0.42, z - 1.32)], [0.045, 0.04, 0.03, 0.022, 0.006], "Torso", BLOOD, mat, sides=6))
    # --- claw tips on the hands
    for s in (1, -1):
        parts.append(L.tube("claw", L.bez((s * 2.1, 0.18, 1.78), (s * 2.35, 0.16, 1.7), (s * 2.5, 0.16, 1.5), 8), [0.045, 0.035, 0.006], "LowerArm." + ("L" if s > 0 else "R"), BONE, mat, sides=6, flat=0.6))
    return arm, body, parts, mat


def build_hookcrawler():
    L.reset()
    arm, meshes = L.import_base("Big/FBX/Dino.fbx")
    body = meshes[0]
    L.UV_NAME = body.data.uv_layers[0].name
    pal = {0: L.srgb("#0b0b0d"), 1: L.srgb("#ff3a1a"), 2: L.srgb("#2a2326"), 3: L.srgb("#4a2a30"), 4: L.srgb("#ff3a1a"), 5: L.srgb("#240710")}
    img = L.build_atlas(OUT + "/T_HookCrawler.png", None, pal, EXTRA, 25)
    mat = L.make_material("M_HookCrawler", img)
    body.data.materials.clear(); body.data.materials.append(mat)
    # --- reshape: lean predatory lunge, thin torso, long forearms, stretched snout
    L.shift(body, ["Torso", "Neck", "Head", "Abdomen"], (0, -0.22, -0.05))
    L.grow(body, ["Abdomen", "Hips", "Torso"], (0.8, 0.85, 1.0), (0, 0.25, 1.4))
    L.grow(body, ["Head"], (0.95, 1.12, 0.9), (0, 0.1, 2.3))  # a shorter, heavier head instead of a long reptile snout
    L.grow_arms(body, (1.15, 0.8, 0.8))
    L.collapse(body, [b + "." + s for b in L.HAND_BONES for s in "LR"], (0, 0, 1.8), 0.02)  # hands are replaced by blades
    L.reshape_eyes(body, {(0, 25), (1, 25)}, sz=0.35, sx=0.85, tilt=0.7)
    L.melt_cell(body, (5, 25), (0, -0.55, 1.95), 0.02)  # the cartoon tongue
    parts = []
    # --- hard brow over the eyes, bone mask over the snout, long uneven fangs: no friendly face left
    for s in (1, -1):
        parts.append(L.tube("brow", [(s * 0.46, -0.50, 2.58), (s * 0.30, -0.66, 2.50), (s * 0.08, -0.74, 2.42)], [0.07, 0.085, 0.05], "Head", INK, mat, flat=0.7))
        parts.append(L.horn("cheekspike", [(s * 0.55, -0.35, 2.15), (s * 0.78, -0.30, 2.05), (s * 0.95, -0.28, 1.8)], 0.07, "Head", BONE, mat, ridges=0))
    parts.append(L.shell("snoutplate", (0, -0.72, 2.12), (0.30, 0.52, 0.17), "Head", BONE, mat, cut_z=0.0, rot=(0, 0, 0), jitter=0.015))
    # --- blade arms: a long curved hook on each forearm
    for s in (1, -1):
        b = "LowerArm." + ("L" if s > 0 else "R")
        parts.append(L.tube("hook", L.bez((s * 1.6, 0.17, 1.84), (s * 2.5, 0.17, 1.9), (s * 2.7, 0.17, 1.2), 14), [0.07, 0.06, 0.05, 0.045, 0.04, 0.035, 0.03, 0.026, 0.022, 0.018, 0.014, 0.01, 0.007, 0.004], b, BONE, mat, sides=6, flat=0.28))
        parts.append(L.tube("hookedge", L.bez((s * 1.7, 0.17, 1.78), (s * 2.55, 0.17, 1.82), (s * 2.7, 0.17, 1.2), 14), [0.035] * 13 + [0.003], b, BLOOD, mat, sides=4, flat=0.4))
    # --- swept horns and a razor crest
    for s in (1, -1):
        parts.append(L.horn("horn", L.bez((s * 0.30, 0.05, 2.78), (s * 0.55, 0.62, 3.12), (s * 0.34, 1.25, 2.86), 18), 0.11, "Head", BONE, mat))
    for i in range(7):
        t = i / 6.0
        parts.append(L.tube("crest", [(0, 0.15 + 0.5 * t, 3.0 - 0.15 * t), (0, 0.2 + 0.55 * t, 3.18 - 0.1 * t + 0.05 * (1 - abs(t - 0.5) * 2)), (0, 0.28 + 0.6 * t, 3.12 - 0.15 * t)], [0.05, 0.05, 0.006], "Torso" if t > 0.4 else "Head", BONE, mat, sides=4, flat=0.35))
    # --- fangs: jagged upper and lower rows, alternating long and short
    for i in range(9):
        x = -0.30 + i * 0.075
        ln = 0.20 if i % 2 == 0 else 0.11
        parts.append(L.fang("fang", (x, -0.93, 1.97), (x, -0.97, 1.97 - ln), 0.026, "Head", BONE, mat))
        parts.append(L.fang("fang", (x + 0.03, -0.93, 1.78), (x + 0.03, -0.97, 1.78 + ln * 0.9), 0.022, "Head", BONE, mat))
    # --- long whip tail ending in a blade
    # a short bony stub with a blade instead of the long lizard tail, and an exposed spine of knuckled vertebrae down the stooped back
    parts.append(L.tube("tail", L.bez((0, 0.55, 1.0), (0, 0.95, 0.85), (0, 1.2, 1.05), 10), [0.15, 0.13, 0.11, 0.09, 0.08, 0.07, 0.06, 0.05, 0.04, 0.03], "Hips", ASH, mat, sides=7))
    parts.append(L.tube("tailblade", L.bez((0, 1.2, 1.05), (0, 1.35, 1.3), (0, 1.3, 1.6), 8), [0.05] * 6 + [0.025, 0.004], "Hips", BONE, mat, sides=4, flat=0.3))
    for i in range(6):
        z = 1.25 + 0.17 * i
        parts.append(L.tube("vertebra", [(0, 0.40 + 0.01 * i, z), (0, 0.55 + 0.01 * i, z + 0.05)], [0.07, 0.04], "Torso", BONE, mat, sides=5, flat=0.6))
    return arm, body, parts, mat


def build_bellbrute():
    L.reset()
    arm, meshes = L.import_base("Big/FBX/Orc.fbx")
    body = [m for m in meshes if "Weapon" not in m.name][0]
    L.UV_NAME = body.data.uv_layers[0].name
    for m in meshes:
        if m is not body: L.drop(m)
    pal = {0: L.srgb("#0b0b0d"), 1: L.srgb("#ff6a1f"), 2: L.srgb("#5c1c27"), 3: L.srgb("#6e2f2c"), 4: L.srgb("#3a2d3a"), 5: L.srgb("#b01a2a"), 6: L.srgb("#3a2d3a"), 7: L.srgb("#d9c27a"), 8: L.srgb("#6e2f2c")}
    img = L.build_atlas(OUT + "/T_BellBrute.png", None, pal, EXTRA, 19)
    mat = L.make_material("M_BellBrute", img)
    body.data.materials.clear(); body.data.materials.append(mat)
    # --- reshape: barrel chest and massive arms, tiny sunk head, heavy legs
    L.grow(body, ["Torso", "Abdomen"], (1.3, 1.25, 1.1), (0, 0.25, 1.4))
    L.grow_arms(body, (1.0, 1.55, 1.55))
    L.grow(body, ["Head"], (0.92, 0.92, 0.92), (0, -0.1, 2.2))
    L.shift(body, ["Head", "Neck"], (0, -0.1, -0.2))
    L.grow(body, ["UpperLeg.L", "UpperLeg.R", "LowerLeg.L", "LowerLeg.R", "Foot.L", "Foot.R"], (1.2, 1.2, 1.0), (0, 0.2, 0.8))
    L.reshape_eyes(body, {(0, 19), (1, 19)}, sz=0.45, sx=0.8, tilt=0.45)
    parts = []
    # --- horn crown (5 uneven horns)
    for i, (x, y, h, lean) in enumerate(((0.0, 0.0, 0.7, 0.0), (0.28, 0.02, 0.5, 0.25), (-0.28, 0.02, 0.5, -0.25), (0.42, 0.1, 0.3, 0.38), (-0.42, 0.1, 0.34, -0.38))):
        z0 = 2.75
        parts.append(L.horn("horn", L.bez((x, y - 0.05, z0), (x + lean * 0.5, y - 0.1, z0 + h * 0.7), (x + lean, y - 0.28, z0 + h), 16), 0.09, "Head", BONE, mat))
    # --- pauldrons with spikes
    for s in (1, -1):
        b = "UpperArm." + ("L" if s > 0 else "R")
        parts.append(L.shell("pauldron", (s * 0.78, 0.2, 2.0), (0.46, 0.46, 0.34), "Torso", IRON, mat, rot=(0, s * 0.35, 0), jitter=0.03))
        for j in range(3):
            parts.append(L.tube("pspike", [(s * (0.62 + 0.14 * j), 0.2 + 0.1 * (j - 1), 2.1 + 0.08 * (1 - abs(j - 1))), (s * (0.66 + 0.16 * j), 0.2 + 0.12 * (j - 1), 2.38 + 0.1 * (1 - abs(j - 1)))], [0.06, 0.006], "Torso", RUST, mat, sides=5))
    # --- iron chest plate, iron bell hanging from a chain, belly gash stitched with wire
    parts.append(L.shell("chestplate", (0, -0.12, 1.62), (0.52, 0.34, 0.5), "Torso", IRON, mat, cut_z=-0.2, rot=(-math.pi / 2 + 0.15, 0, 0), jitter=0.0))
    parts.append(L.tube("chain", L.bez((-0.36, -0.30, 2.0), (0, -0.5, 1.7), (0.36, -0.30, 2.0), 12), 0.02, "Torso", BONE, mat, sides=5))
    parts.append(L.bell("bell", (0, -0.52, 1.18), 0.36, 0.17, "Torso", RUST, mat))
    parts.append(L.tube("clapper", [(0, -0.52, 1.2), (0, -0.52, 1.08)], [0.03, 0.05], "Torso", BONE, mat, sides=6))
    # --- spiked knuckle gauntlets
    for s in (1, -1):
        b = "LowerArm." + ("L" if s > 0 else "R")
        parts.append(L.tube("gauntlet", [(s * 1.52, 0.17, 1.85), (s * 1.9, 0.17, 1.88)], [0.24, 0.26], b, IRON, mat, sides=8))
        for j in range(4):
            a = j / 4.0 * 2 * math.pi
            parts.append(L.tube("kspike", [(s * 1.9, 0.17 + 0.25 * math.cos(a), 1.88 + 0.25 * math.sin(a)), (s * 2.0, 0.17 + 0.34 * math.cos(a), 1.88 + 0.34 * math.sin(a))], [0.05, 0.006], b, BONE, mat, sides=5))
    # --- back: bone plates
    for i, z in enumerate((1.5, 1.8, 2.1)):
        parts.append(L.tube("bplate", [(0, 0.65, z), (0, 0.85, z + 0.14), (0, 0.78, z + 0.38)], [0.12, 0.09, 0.01], "Torso", ASH, mat, sides=5, flat=0.35))
    return arm, body, parts, mat


def build_leechqueen():
    L.reset(); L.EXTRA_ROW = 30
    Q = [(i, 30) for i in range(8)]
    BN, IR, BL, IK, RU, SK, AS, GL = Q
    arm, meshes = L.import_base("Big/FBX/Alien.fbx")
    body = [m for m in meshes if "Weapon" not in m.name][0]
    L.UV_NAME = body.data.uv_layers[0].name
    pal = {0: L.srgb("#0b0b0d"), 1: L.srgb("#c9a9a0"), 2: L.srgb("#5a1426"), 3: L.srgb("#1c0a14"), 4: L.srgb("#0d0306")}
    img = L.build_atlas(OUT + "/T_LeechQueen.png", None, pal, EXTRA, 31)
    mat = L.make_material("M_LeechQueen", img)
    body.data.materials.clear(); body.data.materials.append(mat)
    me = body.data
    # ---- reshape: tall, narrow, far-too-long arms, small skull-like head on a long neck
    L.shift(body, ["Head", "Neck"], (0, 0.0, 0.42))
    L.grow(body, ["Head"], (0.80, 0.9, 1.12), (0, -0.2, 2.9))
    L.grow(body, ["Abdomen", "Hips", "Torso"], (0.78, 0.82, 1.18), (0, 0.2, 1.3))
    L.grow_arms(body, (2.0, 0.85, 0.85))
    L.reshape_eyes(body, {(0, 31)}, sz=0.5, sx=1.1, tilt=0.5)
    wv = lambda names, side: [v for v in me.vertices if L.weights_for(body, names)[v.index] > 0.3 and (v.co.x * side > 0)]
    def centre(names, side):
        w = L.weights_for(body, names)
        vs = [v.co for v in me.vertices if w[v.index] > 0.3 and v.co.x * side > 0]
        return sum(vs, Vector()) / max(1, len(vs))
    hands = {s: centre([b_ + "." + ("L" if s > 0 else "R") for b_ in L.HAND_BONES], s) for s in (1, -1)}
    elbows = {s: centre(["LowerArm." + ("L" if s > 0 else "R")], s) for s in (1, -1)}
    tw = L.weights_for(body, ["Torso"])
    tv = [v.co for v in me.vertices if tw[v.index] > 0.5]
    front_y = min(c.y for c in tv); back_y = max(c.y for c in tv)
    head_w = L.weights_for(body, ["Head"])
    hv = [v.co for v in me.vertices if head_w[v.index] > 0.5]
    top_z = max(c.z for c in hv); head_cx = sum(c.x for c in hv) / len(hv)
    print("LQ landmarks front", front_y, "back", back_y, "top", top_z, "hand+", hands[1], "elbow+", elbows[1])
    L.collapse(body, [b_ + "." + s for b_ in L.HAND_BONES for s in "LR"], None, 0.0) if False else None
    parts = []

    def lamprey(c, d, r, bone, n=14):
        d = Vector(d).normalized()
        side = d.cross(Vector((0, 0, 1)))
        if side.length < 1e-3: side = Vector((1, 0, 0))
        side.normalize(); up = d.cross(side).normalized()
        c = Vector(c)
        parts.append(L.tube("maw", [c - d * r * 0.2, c + d * r * 0.55], [r * 0.95, r * 1.05], bone, BL, mat, sides=14))
        parts.append(L.tube("throat", [c + d * r * 0.5, c + d * r * 0.62], [r * 0.7, r * 0.5], bone, IK, mat, sides=12))
        for i in range(n):
            a = 2 * math.pi * i / n
            p = c + d * r * 0.55 + (side * math.cos(a) + up * math.sin(a)) * r * 0.82
            q = c + d * r * 0.95 + (side * math.cos(a) + up * math.sin(a)) * r * 0.30
            parts.append(L.tube("tooth", [p, (p + q) * 0.5, q], [r * 0.085, r * 0.06, r * 0.004], bone, BN, mat, sides=4))
        for i in range(n // 2):
            a = 2 * math.pi * (i + 0.5) / (n // 2)
            p = c + d * r * 0.6 + (side * math.cos(a) + up * math.sin(a)) * r * 0.5
            q = c + d * r * 0.85 + (side * math.cos(a) + up * math.sin(a)) * r * 0.18
            parts.append(L.tube("tooth2", [p, q], [r * 0.06, r * 0.004], bone, BN, mat, sides=4))

    # ---- hands become lamprey mouths on the arm ends (the original fingers are folded away into the mouth)
    for s in (1, -1):
        sn = "L" if s > 0 else "R"
        hc = hands[s]; el = elbows[s]
        L.collapse(body, [b_ + "." + sn for b_ in L.HAND_BONES], hc, 0.05)
        d = (hc - el).normalized()
        lamprey(hc + d * 0.1, d, 0.30, "LowerArm." + sn, 16)
    # ---- face: brow, extra eyes, split grin that opens up the cheeks
    ey = front_y - 0.12
    for s in (1, -1):
        parts.append(L.tube("brow", [(s * 0.62, ey + 0.1, top_z - 0.62), (s * 0.40, ey, top_z - 0.72), (s * 0.12, ey - 0.02, top_z - 0.78)], [0.05, 0.07, 0.05], "Head", IK, mat, flat=0.7))
        for k, (x, z) in enumerate(((0.30, top_z - 0.38), (0.52, top_z - 0.5))):
            parts.append(L.blob("eye", (s * x, ey + 0.02, z), (0.07, 0.04, 0.045), "Head", GL, mat))
    parts.append(L.blob("eye3", (0, ey + 0.02, top_z - 0.28), (0.06, 0.04, 0.05), "Head", GL, mat))
    mz = top_z - 1.28
    parts.append(L.tube("grin", L.bez((-0.55, ey + 0.26, mz + 0.1), (0, ey - 0.06, mz - 0.14), (0.55, ey + 0.26, mz + 0.1), 14), [0.035] * 14, "Head", IK, mat, sides=6))
    for i in range(15):
        t = i / 14.0; x = -0.5 + t
        yy = ey - 0.02 + 0.22 * (x / 0.55) ** 2
        zz = mz - 0.1 + 0.2 * (x / 0.55) ** 2
        ln = 0.16 if i % 2 == 0 else 0.09
        parts.append(L.fang("ft", (x, yy, zz + 0.02), (x, yy - 0.01, zz + 0.02 - ln), 0.02, "Head", BN, mat))
        parts.append(L.fang("fb", (x + 0.03, yy, zz - 0.07), (x + 0.03, yy - 0.01, zz - 0.07 + ln * 0.8), 0.018, "Head", BN, mat))
    # ---- crown: five bone spikes rising out of the skull, the swirled antennae stay as ram-horns
    for i, (x, h, lean) in enumerate(((0, 0.7, 0), (0.28, 0.55, 0.12), (-0.28, 0.55, -0.12), (0.52, 0.38, 0.22), (-0.52, 0.38, -0.22))):
        parts.append(L.horn("crown", L.bez((x, ey + 0.5, top_z - 0.85), (x + lean * 0.5, ey + 0.5, top_z - 0.85 + h * 0.6), (x + lean, ey + 0.45, top_z - 0.85 + h), 14), 0.085, "Head", BN, mat))
    # ---- hair: a mass of long wet tendrils falling down the back
    for i in range(11):
        x = (i - 5) * 0.085
        z0 = top_z - 0.5 - 0.04 * abs(i - 5)
        sway = ((i * 37) % 11 - 5) * 0.03
        pts = L.bez((x, back_y - 0.5, z0), (x * 1.8 + sway, back_y + 0.35, z0 - 0.9), (x * 2.2 + sway * 2, back_y + 0.1, 0.5 + (i % 3) * 0.25), 18)
        parts.append(L.tube("hair", pts, [0.055, 0.05, 0.045, 0.04, 0.038, 0.034, 0.03, 0.026, 0.02, 0.012, 0.004], "Head", BL if i % 3 == 0 else IK, mat, sides=6))
    # ---- belly maw and ribs
    bz = 1.5
    parts.append(L.tube("slit", [(0, front_y + 0.04, bz - 0.5), (0, front_y - 0.02, bz), (0, front_y + 0.04, bz + 0.5)], [0.07, 0.11, 0.07], "Torso", IK, mat, sides=8, flat=0.9))
    for i in range(10):
        t = i / 9.0; z = bz - 0.42 + 0.84 * t
        ln = 0.13 if i % 2 == 0 else 0.08
        parts.append(L.fang("bt", (-0.05, front_y - 0.02, z), (-0.05 + ln * 0.2, front_y - 0.04, z - ln * 0.2), 0.016, "Torso", BN, mat))
        parts.append(L.fang("bt", (0.05, front_y - 0.02, z + 0.03), (0.05 - ln * 0.2, front_y - 0.04, z + 0.03 - ln * 0.2), 0.016, "Torso", BN, mat))
    # ---- flesh gown: a bell skirt over the legs with ragged hanging strips
    parts.append(L.bell("gown", (0, 0.05, 0.02), 1.25, 0.85, "Hips", BL, mat, 16))
    for i in range(16):
        a = 2 * math.pi * i / 16
        x, y = math.cos(a) * 0.83, math.sin(a) * 0.83 + 0.05
        parts.append(L.tube("strip", [(x, y, 0.5), (x * 1.08, y * 1.08, 0.25 + (i % 3) * 0.05), (x * 1.14, y * 1.14, 0.02)], [0.06, 0.05, 0.004], "Hips", IK if i % 2 else BL, mat, sides=4, flat=0.4))
    # ---- back tendrils ending in small mouths
    for i in range(6):
        s = 1 if i % 2 == 0 else -1
        x0 = s * (0.12 + 0.08 * (i // 2))
        z0 = 2.5 - 0.15 * (i // 2)
        pts = L.bez((x0, back_y - 0.05, z0), (s * (0.7 + 0.35 * (i // 2)), back_y + 1.0, z0 + 0.5 - 0.3 * (i // 2)), (s * (1.5 + 0.35 * (i // 2)), back_y + 0.9, 0.35), 18)
        parts.append(L.tube("btend", pts, [0.075, 0.07, 0.062, 0.055, 0.05, 0.046, 0.042, 0.04, 0.038, 0.036, 0.034], "Torso", BL, mat, sides=7))
        dd = (pts[-1] - pts[-3]).normalized()
        lamprey(pts[-1] + dd * 0.05, dd, 0.14, "Torso", 10)
    # ---- shoulder spurs and spine blades
    for s in (1, -1):
        parts.append(L.horn("spur", [(s * 0.48, back_y - 0.2, 2.75), (s * 0.66, back_y - 0.2, 2.95), (s * 0.62, back_y - 0.3, 3.3)], 0.1, "Torso", BN, mat, ridges=0))
    for i, z in enumerate((2.0, 2.25, 2.5, 2.75)):
        parts.append(L.tube("spine", [(0, back_y - 0.02, z), (0, back_y + 0.14, z + 0.1), (0, back_y + 0.3, z + 0.32 + 0.03 * i)], [0.06, 0.045, 0.008], "Torso", BN, mat, sides=6, flat=0.55))
    return arm, body, parts, mat


def build_gallows():
    """4th devil: a plank-masked executioner. Base Tribal (row 18); mask nailed shut, hooked hands, noose."""
    L.reset()
    arm, meshes = L.import_base("Big/FBX/Tribal.fbx")
    body = max(meshes, key=lambda m: len(m.data.vertices))
    L.UV_NAME = body.data.uv_layers[0].name
    for m in meshes:
        if m is not body: L.drop(m)
    pal = {0: L.srgb("#0b0b0d"), 1: L.srgb("#cfc6b2"), 2: L.srgb("#2a1a26"), 3: L.srgb("#14090d"), 4: L.srgb("#7d1d22")}
    img = L.build_atlas(OUT + "/T_Gallows.png", None, pal, EXTRA, 18)
    mat = L.make_material("M_Gallows", img)
    body.data.materials.clear(); body.data.materials.append(mat)
    me = body.data
    # --- reshape: taller, narrower torso, long arms, mask stretched into a plank
    L.grow(body, ["UpperLeg.L", "UpperLeg.R", "LowerLeg.L", "LowerLeg.R"], (0.9, 0.9, 1.25), (0, 0, 0.0))
    L.grow(body, ["Torso", "Abdomen"], (0.85, 0.8, 1.2), (0, 0.1, 1.3))
    L.shift(body, ["Head", "Neck"], (0, 0, 0.35))
    L.grow(body, ["Head"], (0.85, 0.8, 1.05), (0, -0.2, 2.6))
    L.grow_arms(body, (1.35, 0.85, 0.85))
    L.reshape_eyes(body, {(0, 18)}, sz=0.35, sx=0.55, tilt=0.35)
    def centre(names, side):
        w = L.weights_for(body, names)
        vs = [v.co for v in me.vertices if w[v.index] > 0.3 and v.co.x * side > 0]
        return sum(vs, Vector()) / max(1, len(vs))
    hw = L.weights_for(body, ["Head"])
    hv = [v.co for v in me.vertices if hw[v.index] > 0.6]
    top = max(c.z for c in hv); bot = min(c.z for c in hv); front = min(c.y for c in hv)
    print("GALLOWS head z", round(bot, 2), round(top, 2), "front", round(front, 2))
    parts = []
    zc = (top + bot) / 2
    # --- nails and cracks across the mask: a ring of rusted nail heads, two long splits, a barred mouth
    for k in range(7):
        a = k / 6.0
        parts.append(L.tube("nail", [(-0.5 + a * 1.0, front - 0.02, top - 0.16), (-0.5 + a * 1.0, front - 0.17, top - 0.16 + 0.03 * math.sin(k))], [0.045, 0.01], "Head", RUST, mat, sides=5))
    for k in range(5):
        z = zc - 0.55 - 0.1 * k
        parts.append(L.tube("bar", [(-0.4, front - 0.03, z), (0.4, front - 0.03, z + 0.02 * (k % 2))], [0.035, 0.035], "Head", IRON, mat, sides=5))
    parts.append(L.tube("split_a", [(0.0, front - 0.02, top - 0.05), (-0.08, front - 0.03, zc + 0.3), (0.05, front - 0.03, zc - 0.05)], [0.03, 0.025, 0.012], "Head", INK, mat, sides=4))
    parts.append(L.tube("split_b", [(0.38, front - 0.02, zc + 0.5), (0.25, front - 0.03, zc + 0.2)], [0.025, 0.01], "Head", INK, mat, sides=4))
    for sx in (-1, 1):
        parts.append(L.blob("eyeglow", (sx * 0.27, front - 0.04, zc + 0.12), (0.17, 0.04, 0.06), "Head", GLOW, mat, rot=(0, sx * -0.45, 0)))
    # --- horn-like iron spikes crowning the plank and a hanging noose
    for i, x in enumerate((-0.45, -0.2, 0.0, 0.2, 0.45)):
        h = 0.55 if i == 2 else (0.35 if i % 2 else 0.45)
        parts.append(L.horn("crown", L.bez((x, -0.1, top - 0.05), (x * 1.2, -0.12, top + h * 0.6), (x * 1.5, -0.08, top + h), 10), 0.07, "Head", IRON, mat, ridges=4))
    parts.append(L.tube("noose", L.bez((-0.58, -0.05, bot + 0.1), (0, -0.68, bot - 0.15), (0.58, -0.05, bot + 0.1), 14), 0.085, "Head", RUST, mat, sides=6))
    parts.append(L.tube("rope_down", [(0.5, -0.2, bot), (0.78, -0.25, bot - 0.9), (0.62, -0.3, bot - 1.7)], [0.06, 0.055, 0.04], "Torso", RUST, mat, sides=6))
    # --- hooks for hands, chained shackles
    for s in (1, -1):
        sd = "L" if s > 0 else "R"
        b = "LowerArm." + sd
        h = centre([n + "." + sd for n in L.HAND_BONES], s)
        print("GALLOWS hand", s, tuple(round(c, 2) for c in h))
        parts.append(L.tube("hook", L.bez((h.x, h.y, h.z + 0.1), (h.x + s * 0.32, h.y, h.z - 0.45), (h.x + s * 0.02, h.y, h.z - 0.95), 14), 0.12, b, IRON, mat, sides=6))
        parts.append(L.tube("hooktip", [(h.x + s * 0.02, h.y, h.z - 0.95), (h.x - s * 0.14, h.y, h.z - 1.25)], [0.065, 0.004], b, BONE, mat, sides=5))
        parts.append(L.tube("shackle", [(h.x - s * 0.3, h.y, h.z + 0.1), (h.x - s * 0.05, h.y, h.z + 0.1)], [0.22, 0.22], b, IRON, mat, sides=10))
        parts.append(L.tube("chain", L.bez((h.x - s * 0.15, h.y, h.z - 0.1), (h.x - s * 0.15, h.y + 0.25, h.z - 0.7), (h.x - s * 0.4, h.y, h.z - 1.2), 8), 0.04, b, IRON, mat, sides=4))
    # --- exposed ribs and spine blades
    for z in (1.5, 1.68, 1.86):
        parts.append(L.tube("rib", L.bez((-0.3, -0.4, z), (0, -0.56, z - 0.04), (0.3, -0.4, z), 10), 0.04, "Torso", BONE, mat, sides=5))
    for k, x in enumerate((-0.22, 0.0, 0.22)):
        parts.append(L.tube("spikeback", [(x, 0.56, 1.3 + 0.3 * k), (x, 0.95, 1.4 + 0.33 * k)], [0.08, 0.006], "Torso", BONE, mat, sides=5))
    return arm, body, parts, mat


BUILDERS = {"gallows": build_gallows, "leechqueen": build_leechqueen, "stitchmouth": build_stitchmouth, "hookcrawler": build_hookcrawler, "bellbrute": build_bellbrute}
arm, body, parts, mat = BUILDERS[NAME]()
L.join_into(body, parts)
body.name = NAME + "_body"

# ------------- preview ------------
def render_views(tag):
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    w = bpy.data.worlds.new('w'); w.color = (0.80, 0.78, 0.74); sc.world = w; sc.display.shading.background_type = 'WORLD'
    sc.display.shading.show_cavity = False; sc.display.shading.show_object_outline = True; sc.display.shading.object_outline_color = (0, 0, 0)
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'TEXTURE'
    sc.render.resolution_x = 520; sc.render.resolution_y = 620
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = 4.4
    BIG = NAME == "leechqueen"
    FS = 6.4 if BIG else 4.4
    zc = 2.3 if BIG else 1.7
    hz = 3.5 if BIG else 2.45
    for vn, loc, rot, osc in (("f", (0, -9, zc), (90, 0, 0), FS), ("s", (9, 0, zc), (90, 0, 90), FS), ("q", (6.4, -6.4, zc + 0.9), (75, 0, 45), FS), ("hf", (0, -9, hz), (90, 0, 0), 2.2 if BIG else 1.7), ("hq", (4.5, -6.5, hz), (82, 0, 35), 2.2 if BIG else 1.7)):
        cam.data.ortho_scale = osc
        cam.location = loc; cam.rotation_euler = [math.radians(x) for x in rot]
        sc.render.filepath = "%s/%s_%s_%s.png" % (OUT, "prev", tag, vn)
        bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)

if PREVIEW:
    render_views(NAME)
    sys.exit(0)

# ------------- export: one FBX with the mesh + one per action ------------
bpy.ops.object.select_all(action='DESELECT')
arm.select_set(True); body.select_set(True); bpy.context.view_layer.objects.active = arm
KEEP = ["Idle", "Walk", "Run", "Punch", "HitReact", "Death", "Jump", "Duck"]
acts = {a.name.split("|")[-1]: a for a in bpy.data.actions}
print("DEVIL actions", list(acts))
for key in KEEP:
    a = acts.get(key)
    if not a: continue
    arm.animation_data.action = a
    bpy.context.scene.frame_start = int(a.frame_range[0]); bpy.context.scene.frame_end = int(a.frame_range[1])
    bpy.ops.export_scene.fbx(filepath="%s/%s_%s.fbx" % (OUT, NAME, key), use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0.0,
                             path_mode='COPY', embed_textures=False)
    print("DEVIL exported", key, int(a.frame_range[1] - a.frame_range[0]) + 1, "frames")
