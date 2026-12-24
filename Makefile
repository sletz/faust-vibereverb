.DEFAULT_GOAL := help

FAUSTRS ?= faust-rs
FAUSTPROBE ?= faustprobe
FAUST ?= faust
PYTHON ?= python3
NODE ?= node
CMAKE ?= cmake
WASMOPT ?= wasm-opt -O3 -imcbs 100000000 --enable-bulk-memory --enable-nontrapping-float-to-int --enable-sign-ext
PORT ?= 8090
JOBS ?= 6
# The folders of faust that have faust/gui/UI.h, faust/gui/meta.h and faust/dsp/dsp.h
FAUST_INC_DIR ?= $(shell $(FAUST) --includedir)
FAUST_ARCH_DIR ?= $(shell $(FAUST) --archdir)
# A checkout of VibeReverb at the commit of reference/UPSTREAM_COMMIT, for parity
VIBEREVERB ?= build/vibereverb

PROGRAMS = vibereverb vibereverb_surround vibereverb_binaural vibereverb_ambisonics
PAGES = $(PROGRAMS)
LIBS = dsp/roomreverb.lib dsp/roomtables.lib
CPP = $(FAUSTRS) -lang cpp -double -i --timeout 0 -A "$(FAUST_ARCH_DIR)" -I "$(FAUST_INC_DIR)" -I dsp -a plugin/faust-class.cpp

.PHONY: help check check-lib lib-doc check-robust stability ambisonics tables cpp web web-serve web-test iplug2 plugin
.DELETE_ON_ERROR:

help:
	@printf '%s\n' \
	  'Faust VibeReverb: the Faust port of VibeReverb, a reverb computed from a room, its walls and the microphones' '' \
	  '  make check         The version, every program of dsp/ compiled, the library (check-lib)' \
	  '  make check-lib     dsp/roomreverb.lib: every public function documented, its Usage, Example and Test compiled and run' \
	  '  make lib-doc       Rewrite docs/roomreverb.md and tests/roomreverb_tests.dsp from the documentation of the library' \
	  '  make check-robust  faustcheck: extremes, jumps, reinit, long, sr, precision, clicks (faustcheck.json); then every control at its bounds' \
	  '  make web           Compile the programs of the page to web/wasm (committed)' \
	  '  make web-serve     Serve the page on http://127.0.0.1:$(PORT)/web/' \
	  '  make web-test      The Ambisonics of the page: its decoder, the loudspeakers of a file, its AudioWorklet' \
  '  make cpp           Write the C++ of the programs and the presets to generated/' \
	  '  make iplug2        Download iPlug2 and the VST3 and CLAP SDKs to build/iPlug2, at pinned versions' \
	  '  make plugin        Build the plugin: build/plugin/out/FaustVibeReverb.{app,vst3,clap,component}' \
	  '  make parity        The reverb and what surrounds it, in the three formats, against VibeReverb' \
	  '  make ambisonics    The Ambisonic format against the theory and against the stereo format (needs numpy)' \
	  '  make tables        Rewrite dsp/roomtables.lib' '' \
	  'VIBEREVERB=DIR for parity: a checkout of VibeReverb (default: downloaded to build/vibereverb).' \
	  'Needs faust-rs 0.10 (the designs use ondemand), faustprobe, Node 18; for make web wasm-opt (binaryen); for make cpp the headers of faust;' \
	  'for the plugin CMake and a C++20 compiler; for check-robust: python3 -m pip install faustcheck'

check:
	$(PYTHON) scripts/version.py
	ls dsp/*.dsp | xargs -P 4 -I{} $(FAUSTRS) --timeout 0 -double -I dsp {} -o /dev/null
	$(MAKE) check-lib

check-lib:
	FAUSTRS="$(FAUSTRS)" FAUSTPROBE="$(FAUSTPROBE)" FAUST="$(FAUST)" $(PYTHON) scripts/check_lib.py

lib-doc:
	FAUSTRS="$(FAUSTRS)" FAUSTPROBE="$(FAUSTPROBE)" FAUST="$(FAUST)" $(PYTHON) scripts/check_lib.py --write

# A render of the whole program takes 3.3 GB to compile: three at a time
check-robust:
	for s in extremes jumps reinit long sr precision clicks; do $(PYTHON) -m faustcheck $$s faustcheck.json -j 3 || exit 1; done
	$(PYTHON) tests/extremes.py
	$(MAKE) stability

ambisonics:
	FAUSTPROBE="$(FAUSTPROBE)" $(PYTHON) tests/ambisonics.py

tables:
	$(PYTHON) scripts/gen_tables.py > dsp/roomtables.lib

# ---- C++
cpp: $(PROGRAMS:%=generated/%.cpp) $(PROGRAMS:%=generated/%_dsp.h) generated/Presets.h

generated/%_dsp.h: dsp/%.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp
	@mkdir -p generated
	$(CPP) -cn $*_dsp $< -o $@

generated/%.cpp: Makefile
	@mkdir -p generated
	@printf '#define FAUSTFLOAT double\n#include "$*_dsp.h"\nnamespace rooms { dsp *new_$*() { return new $*_dsp; } }\n' > $@

generated/Presets.h web/presets.js: %: scripts/embed_presets.py presets/spaces.json dsp/roomreverb.lib
	$(PYTHON) scripts/embed_presets.py $@

# ---- Web
web: $(PAGES:%=web/wasm/%.wasm) web/wasm/ambisonics_decoder.wasm web/wasm/demo.wasm web/presets.js

web/wasm/%.wasm: dsp/%.dsp dsp/vibereverb.dsp $(LIBS)
	@mkdir -p web/wasm
	$(FAUSTRS) -lang wasm -double --timeout 0 -I dsp $< -o $@
	$(WASMOPT) $@ -o $@

web-test:
	$(NODE) tests/layout.mjs
	$(NODE) tests/processor.mjs
	FAUSTPROBE="$(FAUSTPROBE)" $(NODE) tests/layout_decoder.mjs

web-serve:
	$(PYTHON) scripts/web_serve.py $(PORT)

# ---- Plugin
iplug2:
	scripts/fetch_iplug2.sh

plugin: cpp
	$(CMAKE) -S plugin -B build/plugin -DCMAKE_BUILD_TYPE=Release -DFAUST_INCLUDE_DIR="$(FAUST_INC_DIR)" $(CMAKE_FLAGS)
	$(CMAKE) --build build/plugin --config Release --parallel $(JOBS)

include tests/parity.mk
