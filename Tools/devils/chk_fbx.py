import bpy, sys
for p in sys.argv[sys.argv.index("--")+1:]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=p)
    for o in bpy.data.objects:
        if o.type=='MESH': print("FBX", p.split('/')[-1], o.name, len(o.data.vertices), [m.name for m in o.data.materials], o.data.uv_layers.keys())
