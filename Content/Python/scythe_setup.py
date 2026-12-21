"""Creates the generated materials used by the Blood Devil Arena code.

  /Game/Materials/M_Blood        - dark glossy blood (drops + floor splats)
  /Game/Materials/M_BloodDecal   - ragged blood splat decal
  /Game/Materials/PP_InkOutline  - thin ink outline post-process (depth + normal edges)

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


def make_rain():
    """Translucent unlit streaks: they never write depth or normals, so the ink pass ignores them."""
    mat = _new_material("M_Rain")
    if not mat:
        return
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = _node(mat, unreal.MaterialExpressionConstant3Vector, -500, 0)
    col.set_editor_property("constant", unreal.LinearColor(0.75, 0.85, 1.0, 1.0))
    lib.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(_const(mat, 0.16, -500, 200), "", unreal.MaterialProperty.MP_OPACITY)
    _finish(mat, "M_Rain")


def make_blood_fluid():
    """Wet dark-red liquid for flying droplets: glossy, only a faint self-glow so it never reads as pink."""
    mat = _new_material("M_BloodFluid")
    if not mat:
        return
    c = _node(mat, unreal.MaterialExpressionConstant3Vector, -600, 0)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    c.set_editor_property("constant", unreal.LinearColor(0.42, 0.0, 0.015, 1.0))
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    e = _node(mat, unreal.MaterialExpressionConstant3Vector, -600, 200)
    e.set_editor_property("constant", unreal.LinearColor(0.30, 0.0, 0.01, 1.0))
    lib.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(_const(mat, 0.1, -600, 360), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(_const(mat, 0.5, -600, 460), "", unreal.MaterialProperty.MP_SPECULAR)
    _finish(mat, "M_BloodFluid")


def make_shock():
    """Unlit hot-white ring for the charge shockwave (instanced slabs)."""
    mat = _new_material("M_Shock")
    if not mat:
        return
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    col = _node(mat, unreal.MaterialExpressionConstant3Vector, -500, 0)
    col.set_editor_property("constant", unreal.LinearColor(4.0, 1.6, 1.6, 1.0))
    lib.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, "M_Shock")


def _cdepth_at(mat, uv, probe, offset, x, y):
    off = _node(mat, unreal.MaterialExpressionMultiply, x, y)
    _link(probe, "InvSize", off, "A")
    _link(_const2(mat, offset[0], offset[1], x - 200, y + 40), "", off, "B")
    add = _node(mat, unreal.MaterialExpressionAdd, x + 160, y)
    _link(uv, "", add, "A")
    _link(off, "", add, "B")
    st = _node(mat, unreal.MaterialExpressionSceneTexture, x + 320, y)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
    _link(add, "", st, "Coordinates")
    mask = _node(mat, unreal.MaterialExpressionComponentMask, x + 480, y)
    mask.set_editor_property("r", True)
    for ch in ("g", "b", "a"):
        mask.set_editor_property(ch, False)
    _link(st, "Color", mask, "")
    return mask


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
    d_r = _depth_at(mat, uv, probe, (1.0, 0.0), -1500, 500)
    d_l = _depth_at(mat, uv, probe, (-1.0, 0.0), -1500, 800)
    d_u = _depth_at(mat, uv, probe, (0.0, 1.0), -1500, 1100)
    d_d = _depth_at(mat, uv, probe, (0.0, -1.0), -1500, 1400)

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
    n_r = _normal_at(mat, uv, nprobe, (1.0, 0.0), -1500, 1700)
    n_l = _normal_at(mat, uv, nprobe, (-1.0, 0.0), -1500, 1950)
    n_u = _normal_at(mat, uv, nprobe, (0.0, 1.0), -1500, 2200)
    n_d = _normal_at(mat, uv, nprobe, (0.0, -1.0), -1500, 2450)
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
    _link(_const(mat, 1.35, -80, 2150), "", nthr, "B")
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
    _link(_const(mat, 0.009, -100, 560), "", thr, "B")
    gain = _node(mat, unreal.MaterialExpressionMultiply, 240, 450)
    _link(thr, "", gain, "A")
    _link(_const(mat, 60.0, 80, 560), "", gain, "B")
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
    _link(_const(mat, 0.0, -700, -380), "", cel, "Alpha")  # no posterize: clean colours, ink lines only

    # ink colour: near-black red
    ink_col = _node(mat, unreal.MaterialExpressionConstant3Vector, -200, -300)
    ink_col.set_editor_property("constant", unreal.LinearColor(0.012, 0.006, 0.025, 1.0))
    final = _node(mat, unreal.MaterialExpressionLinearInterpolate, 650, -100)
    _link(cel, "", final, "A")
    _link(ink_col, "", final, "B")
    soft = _node(mat, unreal.MaterialExpressionMultiply, 800, 500)
    _link(ink, "", soft, "A")
    _link(_const(mat, 0.7, 650, 620), "", soft, "B")  # soft: lines never reach full black

    # only fighters get outlines: the mask is on where custom depth (hero, enemies, bosses) is within 4 px
    cprobe = _node(mat, unreal.MaterialExpressionSceneTexture, -1800, 2700)
    cprobe.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
    cmin = None
    for i, off in enumerate(((0.0, 0.0), (4.0, 0.0), (-4.0, 0.0), (0.0, 4.0), (0.0, -4.0), (3.0, 3.0), (-3.0, -3.0), (3.0, -3.0), (-3.0, 3.0))):
        c = _cdepth_at(mat, uv, cprobe, off, -1500, 2700 + i * 260)
        if cmin is None:
            cmin = c
        else:
            m = _node(mat, unreal.MaterialExpressionMin, -900, 2700 + i * 260)
            _link(cmin, "", m, "A")
            _link(c, "", m, "B")
            cmin = m
    cm1 = _node(mat, unreal.MaterialExpressionSubtract, -700, 2700)
    _link(_const(mat, 20000.0, -900, 2600), "", cm1, "A")
    _link(cmin, "", cm1, "B")
    cm2 = _node(mat, unreal.MaterialExpressionSaturate, -500, 2700)
    _link(cm1, "", cm2, "")
    cm3 = _node(mat, unreal.MaterialExpressionSaturate, -300, 2700)
    cm4 = _node(mat, unreal.MaterialExpressionMultiply, -500, 2900)
    _link(cm1, "", cm4, "A")
    _link(_const(mat, 0.01, -700, 2900), "", cm4, "B")
    _link(cm4, "", cm3, "")
    gated = _node(mat, unreal.MaterialExpressionMultiply, 950, 500)
    _link(soft, "", gated, "A")
    _link(cm3, "", gated, "B")
    _link(gated, "", final, "Alpha")
    lib.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _finish(mat, "PP_InkOutline")


def make_blood_decal():
    """Deferred decal: a ragged blood blob (radial falloff + noise edge), deep red, slightly wet."""
    mat = _new_material("M_BloodDecal")
    if not mat:
        return
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    for prop, val in (("decal_blend_mode", "DBM_TRANSLUCENT"),):
        try:
            mat.set_editor_property(prop, getattr(unreal.DecalBlendMode, val))
        except Exception as exc:
            _log("decal blend mode not set (%s)" % exc)

    uv = _node(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    dist = _node(mat, unreal.MaterialExpressionDistance, -980, 0)
    _link(uv, "", dist, "A")
    _link(_const2(mat, 0.5, 0.5, -1200, 120), "", dist, "B")

    noise = _node(mat, unreal.MaterialExpressionNoise, -980, 220)
    noise.set_editor_property("scale", 7.0)
    noise.set_editor_property("quality", 1)
    noise.set_editor_property("levels", 3)
    noise.set_editor_property("output_min", -1.0)
    noise.set_editor_property("output_max", 1.0)
    _link(uv, "", noise, "Position")

    # blob = (0.34 - dist) * 2.2 + noise * 0.25
    rad = _node(mat, unreal.MaterialExpressionOneMinus, -760, 0)  # 1 - dist, remapped below
    _link(dist, "", rad, "")
    base = _node(mat, unreal.MaterialExpressionSubtract, -560, 0)
    _link(rad, "", base, "A")
    _link(_const(mat, 0.66, -760, 120), "", base, "B")        # (1 - dist) - 0.66 == 0.34 - dist
    scaled = _node(mat, unreal.MaterialExpressionMultiply, -380, 0)
    _link(base, "", scaled, "A")
    _link(_const(mat, 2.2, -560, 120), "", scaled, "B")
    nz = _node(mat, unreal.MaterialExpressionMultiply, -760, 240)
    _link(noise, "", nz, "A")
    _link(_const(mat, 0.25, -980, 340), "", nz, "B")
    summ = _node(mat, unreal.MaterialExpressionAdd, -200, 80)
    _link(scaled, "", summ, "A")
    _link(nz, "", summ, "B")
    crisp = _node(mat, unreal.MaterialExpressionMultiply, -20, 80)
    _link(summ, "", crisp, "A")
    _link(_const(mat, 10.0, -200, 200), "", crisp, "B")
    sat = _node(mat, unreal.MaterialExpressionSaturate, 160, 80)
    _link(crisp, "", sat, "")
    lib.connect_material_property(sat, "", unreal.MaterialProperty.MP_OPACITY)

    # colour: deep red, a touch brighter in the middle so puddles have body
    centre = _node(mat, unreal.MaterialExpressionLinearInterpolate, -200, -240)
    c1 = _node(mat, unreal.MaterialExpressionConstant3Vector, -420, -300)
    c1.set_editor_property("constant", unreal.LinearColor(0.15, 0.0, 0.01, 1.0))
    c2 = _node(mat, unreal.MaterialExpressionConstant3Vector, -420, -180)
    c2.set_editor_property("constant", unreal.LinearColor(0.34, 0.004, 0.022, 1.0))
    _link(c1, "", centre, "A")
    _link(c2, "", centre, "B")
    _link(rad, "", centre, "Alpha")
    lib.connect_material_property(centre, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(_const(mat, 0.06, -420, -60), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(_const(mat, 0.9, -420, 60), "", unreal.MaterialProperty.MP_SPECULAR)
    _finish(mat, "M_BloodDecal")


def run():
    if not unreal.EditorAssetLibrary.does_directory_exist(MAT_DIR):
        unreal.EditorAssetLibrary.make_directory(MAT_DIR)
    for fn in (make_blood, make_blood_decal, make_ink_outline):
        try:
            fn()
        except Exception as exc:
            unreal.log_warning("[Scythe] %s failed: %s" % (fn.__name__, exc))
