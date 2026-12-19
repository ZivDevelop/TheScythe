# Runs automatically when the editor starts (Content/Python/init_unreal.py).
# Generates the creepy-aesthetic assets once; safe to run repeatedly.
import unreal

_state = {"done": False, "handle": None}


def _tick(delta_time):
    if _state["done"]:
        return
    _state["done"] = True
    try:
        unreal.unregister_slate_post_tick_callback(_state["handle"])
    except Exception:
        pass
    try:
        import scythe_setup
        scythe_setup.run()
    except Exception as exc:  # never break editor startup
        unreal.log_warning("[Scythe] setup script failed: %s" % exc)
    try:
        import import_audio
        import_audio.run()
    except Exception as exc:
        unreal.log_warning("[Scythe] audio import failed: %s" % exc)


_state["handle"] = unreal.register_slate_post_tick_callback(_tick)
