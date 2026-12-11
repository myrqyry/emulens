#!/usr/bin/env python3
"""Feedback must seed before reading, while scratch textures stay lazy."""
from pathlib import Path

core = (Path(__file__).resolve().parents[1] / "src/lens-core.c").read_text()
start = core.index("static bool clear_vidicon_history(")
body = core[start:core.index("static texrender_result_t", start)]
assert "filter->vidicon_history[i]" in body and "i < 2" in body
assert body.index("gs_texrender_reset") < body.index("gs_texrender_begin_with_color_space")
assert body.index("gs_clear") < body.index("gs_texrender_end")
assert "filter->history_needs_clear = false" in body
assert "filter->history_needs_clear = true" in core
render = core[core.index("static void lens_render("):]
assert render.index("!clear_vidicon_history(filter)") < render.index("strat->render(filter")
assert "mode == MODE_VIDICON && filter->history_needs_clear" in render
assert "mode != filter->allocated_mode" in render
assert "clear_all_shared_texrenders" not in core
print("PASS: lazy scratch targets and explicit pre-render feedback seeding")
