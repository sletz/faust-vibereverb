#include "FaustVibeReverb.h"
#include "IPlug_include_in_plug_src.h"
#include "Presets.h"
#include "third_party/vibeorgan/ScopedDenormals.h"
#if IPLUG_EDITOR
#include "RoomView.h"
#endif

using rooms::numbered;

#ifdef VST3_API
// The arrangement of each number of channels. Those of a whole Ambisonic order are in the AmbiX convention: ACN order, SN3D norm.
uint64_t GetAPIBusTypeForChannelIOConfig(int, iplug::ERoute dir, int bus, const iplug::IOConfig *config, WDL_TypedBuf<uint64_t> *) {
    namespace arrangement = Steinberg::Vst::SpeakerArr;
    switch (config->GetBusInfo(dir, bus)->NChans()) {
        case 1: return arrangement::kMono;
        case 2: return arrangement::kStereo;
        case 4: return arrangement::kAmbi1stOrderACN;
        case 6: return arrangement::k51;
        case 8: return arrangement::k71CineSideFill;
        case 9: return arrangement::kAmbi2cdOrderACN;
        case 16: return arrangement::kAmbi3rdOrderACN;
        case 25: return arrangement::kAmbi4thOrderACN;
        default: return arrangement::kEmpty;
    }
}
#endif

FaustVibeReverb::FaustVibeReverb(const InstanceInfo &info)
    : iplug::Plugin(info, MakeConfig(kFirstControl + int(rooms::parameters().size()), 1)) {
    GetParam(kFormat)->InitEnum("Output format", kStereo, {"Stereo", "5.1", "7.1", "Binaural", "Ambisonics"}, IParam::kFlagCannotAutomate);
    for (std::size_t i = 0; i < rooms::parameters().size(); ++i) {
        const auto &c = rooms::parameters()[i];
        IParam *p = GetParam(kFirstControl + int(i));
        if (c.toggle) p->InitBool(c.name.c_str(), c.init > 0, "", 0, c.group.c_str());
        else if (!c.choices.empty()) {
            p->InitEnum(c.name.c_str(), int(c.init), int(c.choices.size()), "", 0, c.group.c_str());
            for (std::size_t k = 0; k < c.choices.size(); ++k) p->SetDisplayText(double(k), c.choices[k].c_str());
        } else if (c.step == 1 && c.unit.empty() && c.max <= 32) p->InitInt(c.name.c_str(), int(c.init), int(c.min), int(c.max), "", 0, c.group.c_str());
        else if (c.log) p->InitDouble(c.name.c_str(), c.init, c.min, c.max, c.step, c.unit.c_str(), 0, c.group.c_str(), IParam::ShapeExp());
        else p->InitDouble(c.name.c_str(), c.init, c.min, c.max, c.step, c.unit.c_str(), 0, c.group.c_str());
        if (c.unit == "dB" && c.min == -70) p->SetDisplayText(-70, "off");
    }
#if IPLUG_EDITOR
    mMakeGraphicsFunc = [&] { return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT)); };
    mLayoutFunc = [&](IGraphics *g) { layoutView(*g, *this); };
#endif
}

// Main thread. A program of another format, or for another sample rate; those that the audio thread has left are freed.
void FaustVibeReverb::install() {
    const int kind = kindOf(int(value(kFormat))), now = rate;
    if (now <= 0) return;
    std::unique_ptr<rooms::Room> next;
    if (const rooms::Room *last = wanted; !last || last->kind != kind) next = std::make_unique<rooms::Room>(kind, now);
    std::lock_guard<std::mutex> lock(exchange);
    if (next) {
        wanted = next.get();
        alive.push_back(std::move(next));
    }
    alive.erase(std::remove_if(alive.begin(), alive.end(), [&](const auto &r) { return r.get() != wanted && r.get() != playing; }), alive.end());
}

void FaustVibeReverb::OnParamChange(int index) {
    if (index == kFormat) changed = true;
}

void FaustVibeReverb::OnIdle() {
    if (changed.exchange(false) || alive.size() > 1) install();
}

void FaustVibeReverb::change(int index, double v) {
    if (index < 0) return;
    const double normalized = GetParam(index)->ToNormalized(v);
    BeginInformHostOfParamChangeFromUI(index);
    SendParameterValueFromUI(index, normalized);
    EndInformHostOfParamChangeFromUI(index);
    SendParameterValueFromDelegate(index, normalized, true); // the other controls that show it
}

std::string FaustVibeReverb::presetName(int index) {
    const int tones = int(std::size(presets::tones));
    return std::string(presets::spaces[std::size_t(index / tones)].name) + " (" + presets::tones[index % tones].name + ")";
}

// The absorption of a material in the bands of the decay, as rr.materialAbsorption gives it.
void FaustVibeReverb::chooseMaterial(int surface, int material) {
    static const char *names[] = {"Walls absorption %2d", "Ceiling absorption %2d", "Floor absorption %2d"};
    const double *alpha = presets::materials[material].alpha;
    for (int b = 0; b < 12; ++b) {
        const double x = std::clamp(std::log2(value(find(numbered("Band %2d freq", b + 1))) / 125), 0., 5.);
        const int k = std::min(4, int(x));
        change(find(numbered(names[surface], b + 1)), alpha[k] + (x - k) * (alpha[k + 1] - alpha[k]));
    }
}

void FaustVibeReverb::choosePreset(int index) {
    const int tones = int(std::size(presets::tones));
    const auto &space = presets::spaces[std::size_t(index / tones)];
    for (int b = 0; b < 12; ++b) {
        change(find(numbered("Band %2d freq", b + 1)), presets::bands[b]);
        change(find(numbered("Band %2d trim", b + 1)), presets::tones[index % tones].trim[b]);
    }
    for (int s = 0; s < 3; ++s) chooseMaterial(s, space.material[s]);
    for (const auto &[name, v] : space.controls) change(find(name), v);
    preset = presetName(index);
}

// State: the preset, then every parameter by its name, so that a version with other controls can read it.
bool FaustVibeReverb::SerializeState(IByteChunk &chunk) const {
    const int version = 1, count = NParams();
    chunk.Put(&version);
    chunk.PutStr(preset.c_str());
    chunk.Put(&count);
    for (int i = 0; i < count; ++i) {
        const double v = GetParam(i)->Value();
        chunk.PutStr(GetParam(i)->GetName());
        chunk.Put(&v);
    }
    return true;
}

int FaustVibeReverb::UnserializeState(const IByteChunk &chunk, int pos) {
    int version = 0, count = 0;
    WDL_String name;
    if ((pos = chunk.Get(&version, pos)) < 0 || version != 1 || (pos = chunk.GetStr(name, pos)) < 0) return -1;
    preset = name.Get();
    if ((pos = chunk.Get(&count, pos)) < 0 || count < 0 || count > 4096) return -1;
    for (int i = 0; i < count; ++i) {
        double v = 0;
        if ((pos = chunk.GetStr(name, pos)) < 0 || (pos = chunk.Get(&v, pos)) < 0) return -1;
        const int index = std::string(name.Get()) == "Output format" ? kFormat : find(name.Get());
        if (index >= 0 && std::isfinite(v)) GetParam(index)->Set(GetParam(index)->Constrain(v));
    }
    changed = true;
    return pos;
}

#if IPLUG_DSP
void FaustVibeReverb::OnReset() {
    const int now = int(std::lround(GetSampleRate()));
    {
        std::lock_guard<std::mutex> lock(exchange);
        if (now != rate) {
            playing = nullptr;
            wanted = nullptr;
            alive.clear();
        } else if (playing) playing->program->instanceClear();
        rate = now;
    }
    install();
    SetTailSize(10 * now);
    restart = true;
}

void FaustVibeReverb::ProcessBlock(sample **in, sample **out, int frames) {
    const organ::ScopedDenormals flush;
    const int nIn = std::max(1, NInChansConnected()), nOut = NOutChansConnected();
    static const int bypassIndex = find("Bypass");
    if (restart.exchange(false)) { fade = 1; bypassed = value(bypassIndex); }
    const bool wide = nIn >= 6; // a surround input: its channels are heard as they are when bypassed
    const double step = 1 / (0.02 * std::max(1, rate)), follow = 1 - std::exp(-1 / (0.02 * std::max(1, rate)));
    const double bypass = value(bypassIndex);
    const auto adopt = [&] {
        std::unique_lock<std::mutex> lock(exchange, std::try_to_lock);
        if (lock.owns_lock()) playing = wanted;
    };
    const auto controls = [&] {
        if (!playing) return;
        for (const auto &[index, zone] : playing->links) *zone = value(index + kFirstControl);
        if (playing->sevenOne) *playing->sevenOne = value(kFormat) == kSevenOne;
        if (playing->channels) *playing->channels = std::min(nOut, playing->kind == 3 ? 25 : 8);
        if (playing->monoSource && nIn == 1) *playing->monoSource = 1;
        if (playing->bypass && wide) *playing->bypass = 0;
    };
    if (!playing) adopt();
    controls();
    constexpr int chunk = 256;
    double input[2][chunk], output[kMaxOutputs][chunk];
    for (int from = 0; from < frames; from += chunk) {
        const int n = std::min(chunk, frames - from);
        if (playing != wanted && fade <= 0) { adopt(); controls(); }
        for (int i = 0; i < n; ++i) {
            double l = in[0][from + i], r = nIn > 1 ? in[1][from + i] : l;
            if (wide) { // 5.1 or 7.1 to a stereo source, as ITU-R BS.775
                const double g = std::sqrt(.5), c = in[2][from + i];
                double bl = in[4][from + i], br = in[5][from + i];
                if (nIn >= 8) { bl = g * (bl + in[6][from + i]); br = g * (br + in[7][from + i]); }
                l += g * (c + bl); r += g * (c + br);
            }
            input[0][i] = l; input[1][i] = r;
        }
        int made = 0;
        if (playing) {
            FAUSTFLOAT *ins[2] = {input[0], input[1]}, *outs[kMaxOutputs];
            for (int o = 0; o < kMaxOutputs; ++o) outs[o] = output[o];
            playing->program->compute(n, ins, outs);
            made = std::min(nOut, playing->program->getNumOutputs());
            if (nOut == 1 && playing->kind != 1) // one loudspeaker: both sides
                for (int i = 0; i < n; ++i) output[0][i] = std::sqrt(.5) * (output[0][i] + output[1][i]);
            for (int b = 0; b < 12; ++b) if (playing->decay[b]) decay[b] = float(*playing->decay[b]);
        }
        const double way = playing != wanted ? -step : step;
        for (int i = 0; i < n; ++i) {
            fade = std::clamp(fade + way, 0., 1.);
            if (wide) bypassed += follow * (bypass - bypassed);
            for (int o = 0; o < nOut; ++o) {
                double y = o < made ? fade * output[o][i] : 0;
                if (wide) y += bypassed * ((o < nIn ? in[o][from + i] : 0) - y);
                out[o][from + i] = sample(y);
            }
        }
    }
    for (int o = 0; o < std::min(nOut, kMaxOutputs); ++o) {
        float peak = 0;
        for (int i = 0; i < frames; ++i) peak = std::max(peak, float(std::abs(out[o][i])));
        if (peak > peaks[o].load()) peaks[o] = peak;
    }
    outputs = std::min(nOut, kMaxOutputs);
}
#endif
