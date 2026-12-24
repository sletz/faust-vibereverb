#!/usr/bin/env python3
"""Write the presets (presets/spaces.json) and the materials (dsp/roomreverb.lib) for the plugin or for the page.

Usage: python3 scripts/embed_presets.py generated/Presets.h   (C++)
       python3 scripts/embed_presets.py web/presets.js        (JavaScript)
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
data = json.loads((ROOT / "presets/spaces.json").read_text())
materials = [{"name": name, "alpha": json.loads(f"[{values}]")} for values, name in
             re.findall(r"^_material\(\d+\) = \(([^)]*)\); // (.*)$", (ROOT / "dsp/roomreverb.lib").read_text(), re.M)]
out = Path(sys.argv[1])
if out.suffix == ".js":
    text = ("// Written by scripts/embed_presets.py (make web), do not edit.\n"
            + "".join(f"export const {name} = {json.dumps(value)};\n" for name, value in
                      (("BANDS", data["bands"]), ("EVERY", data["every"]), ("TONES", data["tones"]), ("SPACES", data["spaces"]), ("MATERIALS", materials))))
else:
    row = lambda values: "{" + ", ".join(repr(float(v)) for v in values) + "}"
    pairs = lambda controls: "{" + ", ".join(f'{{"{k}", {float(v)!r}}}' for k, v in controls.items()) + "}"
    text = f"""// Written by scripts/embed_presets.py (make cpp), do not edit.
#pragma once
#include <utility>
#include <vector>
namespace presets {{
struct Material {{ const char *name; double alpha[6]; }};
struct Tone {{ const char *name; double trim[12]; }};
struct Space {{ const char *name; int material[3]; std::vector<std::pair<const char *, double>> controls; }};
inline const double bands[12] = {row(data["bands"])};
inline const Material materials[] = {{
{"".join(f'    {{"{m["name"]}", {row(m["alpha"])}}},' + chr(10) for m in materials)}}};
inline const Tone tones[] = {{
{"".join(f'    {{"{name}", {row(trims)}}},' + chr(10) for name, trims in data["tones"].items())}}};
inline const std::vector<Space> spaces = {{
{"".join(f'    {{"{s["name"]}", {{{", ".join(map(str, s["materials"]))}}}, {pairs({**data["every"], **s["controls"]})}}},' + chr(10) for s in data["spaces"])}}};
}}
"""
out.parent.mkdir(exist_ok=True)
out.write_text(text)
