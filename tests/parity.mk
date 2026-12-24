# make parity: the reverb and what surrounds it against VibeReverb, compiled from its own sources (build/vibereverb, or VIBEREVERB=DIR).
# VibeReverb sets the SSE flags of its processors; on an ARM machine sse2neon.h (MIT) stands for them.
REF = AttenuationEq DesignWorker EarlyDiffuse EarlyReflections Fdn ParametricEq ReflectionEq ReverbEngine
PARITYFLAGS = -std=c++20 -O1 -ffp-contract=off -I build/parity/shim -I $(VIBEREVERB)/src -I build/parity
SSE2NEON = 92f6de174717aef09033ad21568d5bb9e5470404
REVERBS = reverb_parts reverb_parts_surround reverb_parts_binaural
FORMAT_reverb_parts = 0
FORMAT_reverb_parts_surround = 1
FORMAT_reverb_parts_binaural = 2
FORMAT_vibereverb = 0
FORMAT_vibereverb_surround = 1
FORMAT_vibereverb_binaural = 2
.PHONY: parity
.SECONDARY:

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

$(PROGRAMS:%=build/parity/%_dsp.h): build/parity/%_dsp.h: dsp/%.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp build/parity/shim/ready
	$(CPP) -cn Program $< -o $@
$(REVERBS:%=build/parity/%_dsp.h): build/parity/%_dsp.h: tests/%.dsp dsp/vibereverb.dsp $(LIBS) plugin/faust-class.cpp build/parity/shim/ready
	$(CPP) -cn Program $< -o $@

$(REVERBS:%=build/parity/compare_%): build/parity/compare_%: tests/compare_reverb.cpp tests/settings.h tests/spaces.h build/parity/%_dsp.h $(REF:%=build/parity/%.o)
	$(CXX) $(PARITYFLAGS) -DFORMAT=$(FORMAT_$*) $< $(REF:%=build/parity/%.o) -o $@
$(PROGRAMS:%=build/parity/compare_%): build/parity/compare_%: tests/compare_chain.cpp tests/settings.h build/parity/%_dsp.h $(REF:%=build/parity/%.o)
	$(CXX) $(PARITYFLAGS) -DFORMAT=$(FORMAT_$*) $< $(REF:%=build/parity/%.o) -o $@

# The worst accepted: of the direct sound, of the reflections, of the late field; then of the whole without its late field.
parity: $(REVERBS:%=build/parity/compare_%) $(PROGRAMS:%=build/parity/compare_%)
	for f in $(REVERBS); do build/parity/compare_$$f -80 -62 -40 || exit 1; done
	for f in $(PROGRAMS); do build/parity/compare_$$f -78 || exit 1; done
