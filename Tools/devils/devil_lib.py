# Shared helpers for turning a CC0 base monster into one of OUR devils (run inside Blender).
# Nothing here ships a base model unchanged: bodies are reshaped by bone weights, eyes and faces are re-cut, new parts
# (horns, blades, teeth, ribs, tendrils, armor, stitches) are built as tapered tubes / shells and rigidly weighted to
# bones, and the whole thing gets its own palette atlas.
import bpy, bmesh, math, random
import numpy as np
from mathutils import Vector, Matrix

ROOT = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/ThirdParty/quaternius_ultimate_monsters/dl/"
ATLAS_SRC = ROOT + "Atlas_Monsters.png"
CELL = 32
UV_NAME = "UVMap"
EXTRA_ROW = 31
FLIP_V = False  # UE samples the PNG top-down while Blender stores it bottom-up


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_base(rel):
    bpy.ops.import_scene.fbx(filepath=ROOT + rel)
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    return arm, meshes


def drop(obj):
    bpy.data.objects.remove(obj, do_unlink=True)


def group_weight(me, vg_names, v):
    return sum(g.weight for g in v.groups if vg_names.get(g.group) in vg_names_cache.get(me, ()))


vg_names_cache = {}


def weights_for(body, bone_names):
    """per-vertex summed weight over the given bone names (list), clamped to 1."""
    idx = {g.index for g in body.vertex_groups if g.name in bone_names}
    out = np.zeros(len(body.data.vertices))
    for v in body.data.vertices:
        out[v.index] = min(1.0, sum(g.weight for g in v.groups if g.group in idx))
    return out


def side_names(prefixes, sides=("L", "R")):
    return [p + "." + s for p in prefixes for s in sides]


ARM_BONES = ["UpperArm", "LowerArm", "Pinky1", "Pinky2", "Pinky3", "Middle1", "Middle2", "Middle3", "Index1", "Index2", "Index3", "Thumb1", "Thumb2"]
HAND_BONES = ["Pinky1", "Pinky2", "Pinky3", "Middle1", "Middle2", "Middle3", "Index1", "Index2", "Index3", "Thumb1", "Thumb2"]


def grow(body, bones, scale, pivot):
    """scale (sx,sy,sz) about pivot, weighted per vertex by the bones' skin weight."""
    w = weights_for(body, bones)
    p = Vector(pivot)
    for v in body.data.vertices:
        k = w[v.index]
        if k <= 0: continue
        d = v.co - p
        v.co = p + Vector((d.x * (1 + k * (scale[0] - 1)), d.y * (1 + k * (scale[1] - 1)), d.z * (1 + k * (scale[2] - 1))))


def grow_arms(body, scale, shoulder_x=0.37, shoulder_z=1.82, y=0.17):
    # left arm is +X, right is -X; scale about each shoulder so the arm keeps its root
    for sgn, s in ((1, "L"), (-1, "R")):
        grow(body, [b + "." + s for b in ARM_BONES], scale, (sgn * shoulder_x, y, shoulder_z))


def shift(body, bones, vec):
    w = weights_for(body, bones)
    off = Vector(vec)
    for v in body.data.vertices:
        if w[v.index] > 0: v.co += off * w[v.index]


def collapse(body, bones, pivot, k=0.02):
    """squash the given bones' geometry onto a point (used to remove cartoon hands before adding blades)."""
    grow(body, bones, (k, k, k), pivot)


def cell_faces(body, cells_xy):
    me = body.data; uv = me.uv_layers[0].data
    out = []
    for p in me.polygons:
        u = sum(uv[l].uv.x for l in p.loop_indices) / p.loop_total
        v = sum(uv[l].uv.y for l in p.loop_indices) / p.loop_total
        if (int(u * 32), int(v * 32)) in cells_xy: out.append(p)
    return out


def reshape_eyes(body, eye_cells, sz=0.5, sx=0.85, tilt=0.0):
    """squash the cartoon googly eyes into narrow slits, one island per side, with an angry tilt (tilt>0 raises the outer end)."""
    me = body.data
    faces = cell_faces(body, eye_cells)
    for side in (1, -1):
        vs = {i for p in faces for i in p.vertices if (me.vertices[i].co.x * side) > 0}
        if not vs: continue
        c = sum((me.vertices[i].co for i in vs), Vector()) / len(vs)
        for i in vs:
            d = me.vertices[i].co - c
            d.z *= sz; d.x *= sx
            d.z += d.x * side * tilt * -1.0
            me.vertices[i].co = c + d
    return


def make_cell_uv_setter(obj, cell_xy):
    me = obj.data
    if not me.uv_layers: me.uv_layers.new(name=UV_NAME)
    u = (cell_xy[0] + 0.5) / 32.0; v = (cell_xy[1] + 0.5) / 32.0
    for d in me.uv_layers[0].data: d.uv = (u, v)


def _new_obj(name, bm, bone, cell, mat):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    make_cell_uv_setter(ob, cell)
    vg = ob.vertex_groups.new(name=bone); vg.add(list(range(len(me.vertices))), 1.0, 'REPLACE')
    me.materials.append(mat)
    return ob


def bez(p0, p1, p2, n=10):
    p0, p1, p2 = Vector(p0), Vector(p1), Vector(p2)
    return [((1 - t) ** 2) * p0 + 2 * (1 - t) * t * p1 + t * t * p2 for t in [i / (n - 1) for i in range(n)]]


def tube(name, pts, radii, bone, cell, mat, sides=8, flat=1.0, cap_end=True, up=Vector((0, 0, 1))):
    """tapered tube along pts; flat<1 squashes the 2nd axis to make blades."""
    pts = [Vector(p) for p in pts]
    bm = bmesh.new(); rings = []
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        n = t.cross(up)
        if n.length < 1e-4: n = t.cross(Vector((1, 0, 0)))
        n.normalize(); b = t.cross(n).normalized()
        if isinstance(radii, (list, tuple)):
            f = i / max(1, len(pts) - 1) * (len(radii) - 1); a = int(f); b2 = min(a + 1, len(radii) - 1)
            r = radii[a] * (1 - (f - a)) + radii[b2] * (f - a)
        else:
            r = radii
        ring = [bm.verts.new(p + n * r * math.cos(2 * math.pi * k / sides) + b * r * flat * math.sin(2 * math.pi * k / sides)) for k in range(sides)]
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(sides):
            bm.faces.new((rings[i][k], rings[i][(k + 1) % sides], rings[i + 1][(k + 1) % sides], rings[i + 1][k]))
    bm.faces.new(rings[0][::-1])
    if cap_end: bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return _new_obj(name, bm, bone, cell, mat)


def shell(name, center, radii, bone, cell, mat, cut_z=0.0, rot=(0, 0, 0), jitter=0.0, seg=10, rings=6):
    """half-ellipsoid armour shell (pauldron/plate); jitter makes the rim ragged."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=1.0)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < cut_z], context='VERTS')
    bmesh.ops.scale(bm, vec=Vector(radii), verts=bm.verts)
    rnd = random.Random(7)
    for v in bm.verts:
        if jitter and abs(v.co.z) < radii[2] * 0.4: v.co += Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * jitter
    bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(rot[2], 3, 'Z') @ Matrix.Rotation(rot[1], 3, 'Y') @ Matrix.Rotation(rot[0], 3, 'X'), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(center), verts=bm.verts)
    open_edges = [e for e in bm.edges if len(e.link_faces) == 1]
    if open_edges: bmesh.ops.holes_fill(bm, edges=open_edges)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return _new_obj(name, bm, bone, cell, mat)


def bell(name, base_center, height, radius, bone, cell, mat, sides=14):
    prof = [(0.0, 1.0), (0.1, 1.08), (0.25, 0.9), (0.5, 0.7), (0.75, 0.48), (0.92, 0.28), (1.0, 0.12)]
    pts = [Vector(base_center) + Vector((0, 0, h * height)) for h, _ in prof]
    return tube(name, pts, [r * radius for _, r in prof], bone, cell, mat, sides=sides)


def join_into(body, objs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    body.select_set(True); bpy.context.view_layer.objects.active = body
    bpy.ops.object.join()


# ---------- palette atlas ----------
def build_atlas(path, row_cells, recolor, extra_cells, base_row):
    """copy the source atlas, recolor the base monster's own row (cell index -> rgb) and paint extra cells into row 31.
    row_cells: list of cell x positions used by the base. recolor: {x: (r,g,b)} linear; extra_cells {x:(r,g,b)} for row 31."""
    img = bpy.data.images.load(ATLAS_SRC)
    W = img.size[0]
    px = np.array(img.pixels[:], dtype=np.float32).reshape(W, W, 4)
    out = np.ones_like(px)
    for x, col in recolor.items():
        out[base_row * CELL:(base_row + 1) * CELL, x * CELL:(x + 1) * CELL, :3] = col
    for x, col in extra_cells.items():
        out[EXTRA_ROW * CELL:(EXTRA_ROW + 1) * CELL, x * CELL:(x + 1) * CELL, :3] = col
    new = bpy.data.images.new("atlas_" + path.split("/")[-1], W, W, alpha=False)
    if FLIP_V: out = out[::-1].copy()
    new.pixels.foreach_set(out.ravel()); new.filepath_raw = path; new.file_format = 'PNG'; new.save()
    return new


def srgb(h):
    h = h.lstrip('#')
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def make_material(name, image):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; bsdf = nt.nodes["Principled BSDF"]
    tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = image; tex.interpolation = 'Closest'
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.9
    return m


def horn(name, pts, r0, bone, cell, mat, ridges=6, sides=10, flat=0.85, collar=1.5):
    """ridged, tapering horn: growth rings along the path and a fat collar at the root so it grows OUT of the skull."""
    n = len(pts)
    radii = []
    for i in range(n):
        t = i / (n - 1)
        base = r0 * (1.0 - t) ** 0.85 + r0 * 0.04
        ring = 1.0 + 0.16 * (1 if (i % 2 == 0) else -1) * (1 - t) if ridges else 1.0
        coll = 1.0 + (collar - 1.0) * max(0.0, 1.0 - t * 6.0)
        radii.append(max(0.004, base * ring * coll))
    return tube(name, pts, radii, bone, cell, mat, sides=sides, flat=flat)


def blob(name, center, radii, bone, cell, mat, rot=(0, 0, 0)):
    return shell(name, center, radii, bone, cell, mat, cut_z=-2.0, rot=rot, seg=10, rings=7)


def fang(name, base, tip, r, bone, cell, mat):
    mid = (Vector(base) + Vector(tip)) * 0.5
    mid.y += 0.0
    return tube(name, [base, mid, tip], [r, r * 0.65, r * 0.05], bone, cell, mat, sides=5)


def melt_cell(body, cell_xy, toward, k=0.04):
    """collapse every vertex of the faces that use a palette cell toward a point (removes cartoon tongues, etc)."""
    me = body.data
    faces = cell_faces(body, {cell_xy})
    vs = {i for p in faces for i in p.vertices}
    t = Vector(toward)
    for i in vs:
        me.vertices[i].co = t + (me.vertices[i].co - t) * k


def centroid(body, cells, side=None):
    """centroid of the vertices of faces painted with the given palette cells (optionally only x>0 / x<0)."""
    me = body.data
    vs = {i for p in cell_faces(body, set(cells)) for i in p.vertices}
    if side: vs = {i for i in vs if me.vertices[i].co.x * side > 0}
    return sum((me.vertices[i].co for i in vs), Vector()) / max(1, len(vs))


def head_top(body, bones=("Head",)):
    w = weights_for(body, list(bones))
    return max(v.co.z for v in body.data.vertices if w[v.index] > 0.5)


def dent(body, center, radius, vec):
    """smooth push of every vertex inside radius by vec (flatten a cartoon nose, deepen eye sockets)."""
    c = Vector(center); o = Vector(vec)
    for v in body.data.vertices:
        d = (v.co - c).length
        if d < radius:
            k = (1 - d / radius) ** 2
            v.co += o * k
