# make parity: the reverb and what surrounds it against VibeReverb, compiled from its own sources (build/vibereverb, or VIBEREVERB=DIR).
# VibeReverb sets the SSE flags of its processors; on an ARM machine sse2neon.h (MIT) stands for them.
REF = AttenuationEq DesignWorker EarlyDiffuse EarlyReflections Fdn ParametricEq ReflectionEq ReverbEngine
PARITYFLAGS = -std=c++20 -O1 -ffp-contract=off -I build/parity/shim -I $(VIBEREVERB)/src -I build/parity
SSE2NEON = 92f6de174717aef09033ad21568d5bb9e5470404
REVERBS = reverb_parts reverb_parts_surround reverb_parts_binaural
# The programs that have an original to be compared with
PORTED = vibereverb vibereverb_surround vibereverb_binaural
HEARD = $(REVERBS) reverb_parts_ambisonics
FORMAT_reverb_parts = 0
FORMAT_reverb_parts_surround = 1
FORMAT_reverb_parts_binaural = 2
FORMAT_vibereverb = 0
FORMAT_vibereverb_surround = 1
FORMAT_vibereverb_binaural = 2
.PHONY: parity

# Every control at a random bound: the loop of the late field stays under 0 dB, and the sound dies away.
stability: build/parity/loop_gain $(HEARD:%=build/parity/stability_%)
	printf '%s\n' 44100 48000 96000 192000 | xargs -P 4 -I{} build/parity/loop_gain 400 {}
	printf '%s\n' $(HEARD) | xargs -P 3 -I{} sh -c 'build/parity/stability_{} 180 48000 2'
build/parity/loop_filters_dsp.h: tests/loop_filters.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp
	@mkdir -p build/parity
	$(CPP) -cn Program $< -o $@
build/parity/loop_gain: tests/loop_gain.cpp build/parity/loop_filters_dsp.h
	$(CXX) -std=c++17 -O2 -I build/parity -DHEADER='"loop_filters_dsp.h"' $< -o $@
$(HEARD:%=build/parity/stability_%): build/parity/stability_%: tests/stability.cpp build/parity/%_dsp.h
	$(CXX) -std=c++17 -O1 -I build/parity -DHEADER='"$*_dsp.h"' $< -o $@

build/vibereverb:
	git init -q $@
	cd $@ && git fetch -q --depth 1 https://github.com/pemaceelectro-cmd/VibeReverb.git "$$(cat ../../reference/UPSTREAM_COMMIT)" && git checkout -q FETCH_HEAD

build/parity/shim/ready:
	@mkdir -p build/parity/shim
	case "$$(uname -m)" in arm64|aarch64) \
	  curl -fsSL -o build/parity/shim/sse2neon.h https://raw.githubusercontent.com/DLTcollab/sse2neon/$(SSE2NEON)/sse2neon.h && \
	  echo '#include "sse2neon.h"' > build/parity/shim/xmmintrin.h ;; esac
	touch $@

$(REF:%=build/parity/%.o): build/parity/%.o: build/parity/shim/ready | $(VIBEREVERB)
	$(CXX) $(PARITYFLAGS) -c $(VIBEREVERB)/src/dsp/$*.cpp -o $@

$(PORTED:%=build/parity/%_dsp.h): build/parity/%_dsp.h: dsp/%.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp build/parity/shim/ready
	$(CPP) -cn Program $< -o $@
$(HEARD:%=build/parity/%_dsp.h): build/parity/%_dsp.h: tests/%.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp build/parity/shim/ready
	$(CPP) -cn Program $< -o $@

$(REVERBS:%=build/parity/compare_%): build/parity/compare_%: tests/compare_reverb.cpp tests/settings.h tests/spaces.h build/parity/%_dsp.h $(REF:%=build/parity/%.o) | $(VIBEREVERB)
	$(CXX) $(PARITYFLAGS) -DFORMAT=$(FORMAT_$*) $< $(REF:%=build/parity/%.o) -o $@
$(PORTED:%=build/parity/compare_%): build/parity/compare_%: tests/compare_chain.cpp tests/settings.h build/parity/%_dsp.h $(REF:%=build/parity/%.o) | $(VIBEREVERB)
	$(CXX) $(PARITYFLAGS) -DFORMAT=$(FORMAT_$*) $< $(REF:%=build/parity/%.o) -o $@

# The WebAssembly of the page against the C++ of the plugin
$(PAGES:%=build/parity/render_%): build/parity/render_%: tests/render.cpp build/parity/%_dsp.h
	$(CXX) -std=c++17 -O1 -ffp-contract=off -I build/parity -DHEADER='"$*_dsp.h"' $< -o $@

# The worst accepted: of the direct sound, of the reflections, of the late field; then of the whole without its late field.
parity: $(REVERBS:%=build/parity/compare_%) $(PORTED:%=build/parity/compare_%) $(PAGES:%=build/parity/render_%)
	for f in $(REVERBS); do build/parity/compare_$$f -80 -62 -40 || exit 1; done
	for f in $(PORTED); do build/parity/compare_$$f -78 || exit 1; done
	for f in $(PAGES); do build/parity/render_$$f build/parity/$$f.f64 && $(NODE) tests/web_parity.mjs $$f build/parity/$$f.f64 || exit 1; done
	build/parity/render_vibereverb_surround build/parity/vibereverb_7.1.f64 7.1=1 LFE=1 && $(NODE) tests/web_parity.mjs vibereverb_surround build/parity/vibereverb_7.1.f64 7.1=1 LFE=1
	FAUSTPROBE="$(FAUSTPROBE)" $(NODE) tests/eq_curve.mjs
