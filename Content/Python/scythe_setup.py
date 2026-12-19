"""Creates the generated materials used by the Blood Devil Arena code.

  /Game/Materials/M_Blood        - dark glossy blood (drops + floor splats)
  /Game/Materials/PP_InkOutline  - cel-shade posterize + ink outline post-process

The C++ side loads these by path and falls back gracefully if they are missing.
Re-running is harmless: existing assets are skipped.
"""
import unreal

MAT_DIR = "/Game/Materials"
lib = unreal.MaterialEditingLibrary


def _log(msg):
    unreal.log("[Scythe] " + msg)


def _node(mat, cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)


def _link(a, a_out, b, b_in):
    lib.connect_material_expressions(a, a_out, b, b_in)


def _const(mat, value, x, y):
    n = _node(mat, unreal.MaterialExpressionConstant, x, y)
    n.set_editor_property("r", value)
    return n


def _const2(mat, vx, vy, x, y):
    n = _node(mat, unreal.MaterialExpressionConstant2Vector, x, y)
    n.set_editor_property("r", vx)
    n.set_editor_property("g", vy)
    return n


def _new_material(name):
    path = "%s/%s" % (MAT_DIR, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        _log("%s already exists - skipping" % name)
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())


def _finish(mat, name):
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset("%s/%s" % (MAT_DIR, name))
    _log("created %s" % name)


def make_blood():
    mat = _new_material("M_Blood")
    if not mat:
        return
    color = _node(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.26, 0.0, 0.012, 1.0))
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)

    glow = _node(mat, unreal.MaterialExpressionMultiply, -420, 220)
    _link(color, "", glow, "A")
    _link(_const(mat, 0.7, -700, 260), "", glow, "B")
    lib.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    lib.connect_material_property(_const(mat, 0.12, -700, 360), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, "M_Blood")


def _depth_at(mat, uv, inv_size_src, offset, x, y):
    """SceneDepth sampled at uv + inv_size * offset (offset is a 2-vector const)."""
    off = _node(mat, unreal.MaterialExpressionMultiply, x, y)
    _link(inv_size_src, "InvSize", off, "A")
    _link(_const2(mat, offset[0], offset[1], x - 200, y + 40), "", off, "B")
    add = _node(mat, unreal.MaterialExpressionAdd, x + 160, y)
    _link(uv, "", add, "A")
    _link(off, "", add, "B")
    st = _node(mat, unreal.MaterialExpressionSceneTexture, x + 320, y)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    _link(add, "", st, "Coordinates")
    mask = _node(mat, unreal.MaterialExpressionComponentMask, x + 480, y)
    for ch in ("r",):
        mask.set_editor_property(ch, True)
    for ch in ("g", "b", "a"):
        mask.set_editor_property(ch, False)
    _link(st, "Color", mask, "")
    return mask


def _normal_at(mat, uv, probe, offset, x, y):
    """World normal (rgb) sampled at uv + inv_size * offset."""
    off = _node(mat, unreal.MaterialExpressionMultiply, x, y)
    _link(probe, "InvSize", off, "A")
    _link(_const2(mat, offset[0], offset[1], x - 200, y + 40), "", off, "B")
    add = _node(mat, unreal.MaterialExpressionAdd, x + 160, y)
    _link(uv, "", add, "A")
    _link(off, "", add, "B")
    st = _node(mat, unreal.MaterialExpressionSceneTexture, x + 320, y)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_WORLD_NORMAL)
    _link(add, "", st, "Coordinates")
    mask = _node(mat, unreal.MaterialExpressionComponentMask, x + 480, y)
    for ch in ("r", "g", "b"):
        mask.set_editor_property(ch, True)
    mask.set_editor_property("a", False)
    _link(st, "Color", mask, "")
    return mask


def _after_tonemap_location():
    names = [n for n in dir(unreal.BlendableLocation) if "AFTER" in n.upper() and "TONEMAP" in n.upper()]
    if not names:
        unreal.log_warning("[Scythe] no 'after tonemapping' member in BlendableLocation: " + ", ".join(
            n for n in dir(unreal.BlendableLocation) if not n.startswith("_")))
        return None
    return getattr(unreal.BlendableLocation, names[0])


def make_screentone():
    """Comic halftone dots in the shadows + a hard vignette, as a post-process material."""
    mat = _new_material("PP_Screentone")
    if not mat:
        return
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    loc = _after_tonemap_location()
    if loc is None:
        return
    mat.set_editor_property("blendable_location", loc)

    uv = _node(mat, unreal.MaterialExpressionTextureCoordinate, -1600, 0)

    scene = _node(mat, unreal.MaterialExpressionSceneTexture, -1600, -400)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    rgb = _node(mat, unreal.MaterialExpressionComponentMask, -1360, -400)
    for ch in ("r", "g", "b"):
        rgb.set_editor_property(ch, True)
    rgb.set_editor_property("a", False)
    _link(scene, "Color", rgb, "")

    # luminance
    lum_w = _node(mat, unreal.MaterialExpressionConstant3Vector, -1360, -150)
    lum_w.set_editor_property("constant", unreal.LinearColor(0.30, 0.59, 0.11, 1.0))
    lum = _node(mat, unreal.MaterialExpressionDotProduct, -1120, -300)
    _link(rgb, "", lum, "A")
    _link(lum_w, "", lum, "B")

    # halftone grid: 16:9 aspect, ~6 px cells at 1280x720
    cells = _node(mat, unreal.MaterialExpressionMultiply, -1360, 200)
    _link(uv, "", cells, "A")
    grid = _const2(mat, 213.0, 120.0, -1600, 260)
    _link(grid, "", cells, "B")
    frac = _node(mat, unreal.MaterialExpressionFrac, -1120, 200)
    _link(cells, "", frac, "")
    dist = _node(mat, unreal.MaterialExpressionDistance, -880, 200)
    _link(frac, "", dist, "A")
    _link(_const2(mat, 0.5, 0.5, -1120, 320), "", dist, "B")

    # darkness drives dot radius: dark areas -> big dots
    inv = _node(mat, unreal.MaterialExpressionOneMinus, -880, -300)
    _link(lum, "", inv, "")
    shade = _node(mat, unreal.MaterialExpressionSubtract, -640, -300)
    _link(inv, "", shade, "A")
    _link(_const(mat, 0.80, -880, -180), "", shade, "B")      # only the darkest ~20% gets dots
    radius = _node(mat, unreal.MaterialExpressionMultiply, -400, -300)
    _link(shade, "", radius, "A")
    _link(_const(mat, 1.4, -640, -180), "", radius, "B")
    rd = _node(mat, unreal.MaterialExpressionSubtract, -160, 0)
    _link(radius, "", rd, "A")
    _link(dist, "", rd, "B")
    sharp = _node(mat, unreal.MaterialExpressionMultiply, 80, 0)
    _link(rd, "", sharp, "A")
    _link(_const(mat, 30.0, -160, 120), "", sharp, "B")
    dots = _node(mat, unreal.MaterialExpressionSaturate, 320, 0)
    _link(sharp, "", dots, "")

    strength = _node(mat, unreal.MaterialExpressionScalarParameter, 80, 200)
    strength.set_editor_property("parameter_name", "Strength")
    strength.set_editor_property("default_value", 0.38)
    amount = _node(mat, unreal.MaterialExpressionMultiply, 560, 100)
    _link(dots, "", amount, "A")
    _link(strength, "", amount, "B")

    ink_col = _node(mat, unreal.MaterialExpressionConstant3Vector, 320, -300)
    ink_col.set_editor_property("constant", unreal.LinearColor(0.02, 0.0, 0.005, 1.0))
    toned = _node(mat, unreal.MaterialExpressionLinearInterpolate, 800, -150)
    _link(rgb, "", toned, "A")
    _link(ink_col, "", toned, "B")
    _link(amount, "", toned, "Alpha")

    # hard vignette: darken beyond 0.55 of the centre distance
    vdist = _node(mat, unreal.MaterialExpressionDistance, -880, 600)
    _link(uv, "", vdist, "A")
    _link(_const2(mat, 0.5, 0.5, -1120, 700), "", vdist, "B")
    vth = _node(mat, unreal.MaterialExpressionSubtract, -640, 600)
    _link(vdist, "", vth, "A")
    _link(_const(mat, 0.36, -880, 720), "", vth, "B")
    vg = _node(mat, unreal.MaterialExpressionMultiply, -400, 600)
    _link(vth, "", vg, "A")
    _link(_const(mat, 1.1, -640, 720), "", vg, "B")
    vs = _node(mat, unreal.MaterialExpressionSaturate, -160, 600)
    _link(vg, "", vs, "")
    keep = _node(mat, unreal.MaterialExpressionOneMinus, 80, 600)
    _link(vs, "", keep, "")
    final = _node(mat, unreal.MaterialExpressionMultiply, 1040, -100)
    _link(toned, "", final, "A")
    _link(keep, "", final, "B")
    lib.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, "PP_Screentone")


def make_ink_outline():
    mat = _new_material("PP_InkOutline")
    if not mat:
        return
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    # The enum member name differs between engine versions (BL_AFTER_TONEMAPPING in 5.7, renamed since),
    # so look it up by meaning instead of by exact name.
    loc_names = [n for n in dir(unreal.BlendableLocation) if "AFTER" in n.upper() and "TONEMAP" in n.upper()]
    if not loc_names:
        unreal.log_warning("[Scythe] no 'after tonemapping' member in BlendableLocation: " + ", ".join(
            n for n in dir(unreal.BlendableLocation) if not n.startswith("_")))
        return
    mat.set_editor_property("blendable_location", getattr(unreal.BlendableLocation, loc_names[0]))

    uv = _node(mat, unreal.MaterialExpressionTextureCoordinate, -1800, 0)

    # scene colour (rgb)
    scene = _node(mat, unreal.MaterialExpressionSceneTexture, -1800, -500)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    rgb = _node(mat, unreal.MaterialExpressionComponentMask, -1560, -500)
    for ch in ("r", "g", "b"):
        rgb.set_editor_property(ch, True)
    rgb.set_editor_property("a", False)
    _link(scene, "Color", rgb, "")

    # depth neighbourhood for the edge filter (2 px reach)
    probe = _node(mat, unreal.MaterialExpressionSceneTexture, -1800, 300)
    probe.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    d_c = _depth_at(mat, uv, probe, (0.0, 0.0), -1500, 200)
    d_r = _depth_at(mat, uv, probe, (2.0, 0.0), -1500, 500)
    d_l = _depth_at(mat, uv, probe, (-2.0, 0.0), -1500, 800)
    d_u = _depth_at(mat, uv, probe, (0.0, 2.0), -1500, 1100)
    d_d = _depth_at(mat, uv, probe, (0.0, -2.0), -1500, 1400)

    def sub_abs(a, b, x, y):
        sub = _node(mat, unreal.MaterialExpressionSubtract, x, y)
        _link(a, "", sub, "A")
        _link(b, "", sub, "B")
        ab = _node(mat, unreal.MaterialExpressionAbs, x + 150, y)
        _link(sub, "", ab, "")
        return ab

    edge_x = sub_abs(d_r, d_l, -600, 400)
    edge_y = sub_abs(d_u, d_d, -600, 700)
    edge = _node(mat, unreal.MaterialExpressionAdd, -300, 550)
    _link(edge_x, "", edge, "A")
    _link(edge_y, "", edge, "B")

    # normal-discontinuity edges (creases inside a mesh, which depth alone misses)
    nprobe = _node(mat, unreal.MaterialExpressionSceneTexture, -1800, 1700)
    nprobe.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_WORLD_NORMAL)
    n_r = _normal_at(mat, uv, nprobe, (1.5, 0.0), -1500, 1700)
    n_l = _normal_at(mat, uv, nprobe, (-1.5, 0.0), -1500, 1950)
    n_u = _normal_at(mat, uv, nprobe, (0.0, 1.5), -1500, 2200)
    n_d = _normal_at(mat, uv, nprobe, (0.0, -1.5), -1500, 2450)
    nx = sub_abs(n_r, n_l, -600, 1800)
    ny = sub_abs(n_u, n_d, -600, 2100)
    nsum = _node(mat, unreal.MaterialExpressionAdd, -300, 1950)
    _link(nx, "", nsum, "A")
    _link(ny, "", nsum, "B")
    ones = _node(mat, unreal.MaterialExpressionConstant3Vector, -300, 2150)
    ones.set_editor_property("constant", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    ndot = _node(mat, unreal.MaterialExpressionDotProduct, -80, 2000)
    _link(nsum, "", ndot, "A")
    _link(ones, "", ndot, "B")
    nthr = _node(mat, unreal.MaterialExpressionSubtract, 100, 2000)
    _link(ndot, "", nthr, "A")
    _link(_const(mat, 0.55, -80, 2150), "", nthr, "B")
    ngain = _node(mat, unreal.MaterialExpressionMultiply, 260, 2000)
    _link(nthr, "", ngain, "A")
    _link(_const(mat, 4.0, 100, 2150), "", ngain, "B")
    nedge = _node(mat, unreal.MaterialExpressionSaturate, 420, 2000)
    _link(ngain, "", nedge, "")

    # relative edge strength: edge / (centre depth + 1)
    plus1 = _node(mat, unreal.MaterialExpressionAdd, -300, 250)
    _link(d_c, "", plus1, "A")
    _link(_const(mat, 1.0, -500, 300), "", plus1, "B")
    rel = _node(mat, unreal.MaterialExpressionDivide, -100, 450)
    _link(edge, "", rel, "A")
    _link(plus1, "", rel, "B")
    thr = _node(mat, unreal.MaterialExpressionSubtract, 80, 450)
    _link(rel, "", thr, "A")
    _link(_const(mat, 0.012, -100, 560), "", thr, "B")
    gain = _node(mat, unreal.MaterialExpressionMultiply, 240, 450)
    _link(thr, "", gain, "A")
    _link(_const(mat, 90.0, 80, 560), "", gain, "B")
    depth_ink = _node(mat, unreal.MaterialExpressionSaturate, 400, 450)
    _link(gain, "", depth_ink, "")
    both = _node(mat, unreal.MaterialExpressionAdd, 560, 500)
    _link(depth_ink, "", both, "A")
    _link(nedge, "", both, "B")
    ink = _node(mat, unreal.MaterialExpressionSaturate, 700, 500)
    _link(both, "", ink, "")

    # comic posterize: floor(c*5 + 0.5) / 5, blended 55%
    m5 = _node(mat, unreal.MaterialExpressionMultiply, -1300, -500)
    _link(rgb, "", m5, "A")
    _link(_const(mat, 5.0, -1500, -380), "", m5, "B")
    half = _node(mat, unreal.MaterialExpressionAdd, -1100, -500)
    _link(m5, "", half, "A")
    _link(_const(mat, 0.5, -1300, -380), "", half, "B")
    fl = _node(mat, unreal.MaterialExpressionFloor, -900, -500)
    _link(half, "", fl, "")
    d5 = _node(mat, unreal.MaterialExpressionDivide, -700, -500)
    _link(fl, "", d5, "A")
    _link(_const(mat, 5.0, -900, -380), "", d5, "B")
    cel = _node(mat, unreal.MaterialExpressionLinearInterpolate, -450, -500)
    _link(rgb, "", cel, "A")
    _link(d5, "", cel, "B")
    _link(_const(mat, 0.3, -700, -380), "", cel, "Alpha")

    # ink colour: near-black red
    ink_col = _node(mat, unreal.MaterialExpressionConstant3Vector, -200, -300)
    ink_col.set_editor_property("constant", unreal.LinearColor(0.025, 0.0, 0.006, 1.0))
    final = _node(mat, unreal.MaterialExpressionLinearInterpolate, 650, -100)
    _link(cel, "", final, "A")
    _link(ink_col, "", final, "B")
    _link(ink, "", final, "Alpha")
    lib.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _finish(mat, "PP_InkOutline")


def run():
    if not unreal.EditorAssetLibrary.does_directory_exist(MAT_DIR):
        unreal.EditorAssetLibrary.make_directory(MAT_DIR)
    for fn in (make_blood, make_ink_outline, make_screentone):
        try:
            fn()
        except Exception as exc:
            unreal.log_warning("[Scythe] %s failed: %s" % (fn.__name__, exc))
