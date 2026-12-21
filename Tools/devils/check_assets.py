import unreal
for n in ("StitchMouth","HookCrawler","BellBrute"):
    d="/Game/Devils/%s/"%n
    for a in ("SK_%s"%n,"SK_%s_Anim"%n,"A_%s_Run"%n,"A_%s_Punch"%n,"A_%s_HitReact"%n,"A_%s_Death"%n,"M_%s"%n,"T_%s"%n):
        o=unreal.load_asset(d+a)
        extra=""
        if isinstance(o,unreal.AnimSequence):
            extra="len=%.2f skel=%s"%(o.get_editor_property("sequence_length"), o.get_editor_property("skeleton").get_name())
        if isinstance(o,unreal.SkeletalMesh):
            extra="skel=%s mats=%s"%(o.skeleton.get_name(), [m.get_editor_property("material_interface").get_name() if m.get_editor_property("material_interface") else None for m in o.get_editor_property("materials")])
        unreal.log("CHK %s %s %s"%(a, o.get_class().get_name() if o else None, extra))
