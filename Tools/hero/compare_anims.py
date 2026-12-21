import unreal
pairs = [("/Game/Characters/scythehybrid/Standing_Idle_Anim", "/Game/Characters/scythehybrid/Moves/rt_idle")]
bones = ["Hips","Spine","Spine2","Head","LeftArm","LeftForeArm","LeftHand","RightArm","RightForeArm","RightHand","LeftUpLeg","RightFoot"]
for a, b in pairs:
    A = unreal.load_asset(a); B = unreal.load_asset(b)
    unreal.log("HERO cmp lens %s %s" % (A.get_play_length() if A else None, B.get_play_length() if B else None))
    if not (A and B): continue
    for t in (0.0, 0.5, 1.0):
        for bn in bones:
            ta = unreal.AnimationLibrary.get_bone_pose_for_time(A, bn, t, False) if hasattr(unreal.AnimationLibrary, "get_bone_pose_for_time") else None
            tb = unreal.AnimationLibrary.get_bone_pose_for_time(B, bn, t, False) if hasattr(unreal.AnimationLibrary, "get_bone_pose_for_time") else None
            if ta is None: unreal.log("HERO no get_bone_pose_for_time"); break
            qa, qb = ta.rotation, tb.rotation
            d = abs(qa.x*qb.x+qa.y*qb.y+qa.z*qb.z+qa.w*qb.w)
            unreal.log("HERO cmp t=%.1f %s rotdot=%.5f posdiff=%.3f" % (t, bn, d, (ta.translation - tb.translation).length()))
