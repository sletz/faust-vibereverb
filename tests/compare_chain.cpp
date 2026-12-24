// What surrounds the reverb (levels, equalizers, low frequencies channel, fewer channels, bypass) against the blocks of
// VibeReverb, put together as in its ProcessBlock. Late sounds are off: compare_reverb looks at them.
//   compare_chain_FORMAT [worst accepted (dB)]
#include <memory>
#include <random>
#include <vector>
#define FAUSTFLOAT float
#ifndef FORMAT
#define FORMAT 0
#endif
#if FORMAT == 1
#include "vibereverb_surround_dsp.h"
#elif FORMAT == 2
#include "vibereverb_binaural_dsp.h"
#else
#include "vibereverb_dsp.h"
#endif
#include "settings.h"
#include "dsp/ParametricEq.h"
#include "dsp/Smoother.h"
#include "dsp/Surround.h"

struct Case { std::string name; Values values; };

static std::vector<Case> allCases() {
    std::vector<Case> c = {
        { "levels", { { "Input", 3 }, { "Output", -5 }, { "Dry", -3 }, { "Wet", -2 } } },
        { "raw dry", { { "Dry signal", 1 } } },
        { "direct in wet", { { "Direct in wet", 1 }, { "Dry", -70 }, { "Wet", 0 } } },
        { "bypass", { { "Bypass", 1 } } },
    };
#if FORMAT == 1
    for (double channels : { 8., 6., 2., 1. })
        for (double seven : { 0., 1. })
            c.push_back({ (seven > 0 ? "7.1 to " : "5.1 to ") + std::to_string(int(channels)), { { "7.1", seven }, { "Output channels", channels }, { "LFE", 1 }, { "LFE low-pass", 90 }, { "LFE level", 4 }, { "Wet", 0 } } });
#elif FORMAT == 0
    const char* kinds[] = { "Bell", "Low shelf", "High shelf", "High-pass", "Low-pass", "Notch", "Band-pass", "Tilt" };
    for (int kind = 0; kind < 8; ++kind)
        for (int slope = 0; slope < 4; slope += kind == 3 || kind == 4 ? 1 : 4)
            c.push_back({ std::string(kinds[kind]) + " " + std::to_string(slope), { { "Dry EQ  3 On", 1 }, { "Dry EQ  3 Type", double(kind) }, { "Dry EQ  3 Freq", 900 }, { "Dry EQ  3 Gain", 8 }, { "Dry EQ  3 Q", 1.7 }, { "Dry EQ  3 Slope", double(slope) },
                { "Wet EQ 12 On", 1 }, { "Wet EQ 12 Type", double(kind) }, { "Wet EQ 12 Freq", 9000 }, { "Wet EQ 12 Gain", -8 }, { "Wet EQ 12 Slope", double(slope) } } });
#endif
    return c;
}

int main(int argc, char** argv) {
    const double worst = argc > 1 ? std::atof(argv[1]) : 0;
    const int block = 64, frames = 1200 * block, start = 48000;
    std::mt19937 random(1);
    std::normal_distribution<float> normal(0, .1f);
    std::vector<float> in[2] = { std::vector<float>(frames), std::vector<float>(frames) };
    for (int i = start / 2; i < start + 12000; ++i) for (auto& x : in) x[i] = normal(random);
    bool good = true;
    for (auto& one : allCases()) {
        Values values = one.values;
        values["Late"] = -70; values["Diffuse"] = -70;
        std::unique_ptr<Program> dsp(new Program);
        dsp->init(48000);
        Controls c;
        dsp->buildUserInterface(&c);
        c.set(values);
        auto db = [](double x) { return x <= -69.95 ? 0. : std::pow(10., x / 20.); };
        std::unique_ptr<vr::dsp::ReverbEngine> engine(new vr::dsp::ReverbEngine);
        auto settings = settingsOf(c);
        engine->SetSettings(settings);
        engine->Prepare(48000);
        vr::dsp::ParametricEq eq[2][4];
        for (int e = 0; e < 2; ++e) {
            vr::dsp::EqSettings s;
            for (int b = 0; b < 12; ++b) {
                auto field = [&](const char* f) { char name[32]; std::snprintf(name, sizeof name, "%s EQ %2d %s", e ? "Wet" : "Dry", b + 1, f); return c(name); };
                s.bands[b].on = field("On") > 0; s.bands[b].type = vr::dsp::EqType(int(field("Type"))); s.bands[b].freqHz = field("Freq");
                s.bands[b].gainDb = field("Gain"); s.bands[b].q = field("Q"); s.bands[b].slope = int(field("Slope"));
            }
            for (auto& q : eq[e]) { q.SetSettings(s); q.Prepare(48000); }
        }
        const int channels = vr::spatial::FormatChannels(settings.mics.format), work = channels;
        int outs = channels;
        double lfeGain = 0;
        vr::dsp::LfeFilter lfe;
#if FORMAT == 1
        outs = std::min(channels, int(c("Output channels")));
        lfeGain = c("LFE") * db(c("LFE level"));
        lfe.SetCutoff(c("LFE low-pass"), 48000);
#endif
        const float gi = db(c("Input")), go = db(c("Output")), gd = db(c("Dry")), gw = db(c("Wet"));
        double e = 0, s = 0;
        for (int i = 0; i < frames; i += block) {
            float ours[8][block], wet[8][block], dry[8][block], a[2][block];
            float *w[8], *d[8], *o[8], *x[2] = { &in[0][i], &in[1][i] };
            for (int k = 0; k < 8; ++k) { w[k] = wet[k]; d[k] = dry[k]; o[k] = ours[k]; }
            dsp->compute(block, x, o);
            for (int k = 0; k < 2; ++k) for (int n = 0; n < block; ++n) a[k][n] = in[k][i + n] * gi;
            engine->Process(a[0], a[1], w, d, block);
            if (c("Direct in wet") > 0) for (int k = 0; k < work; ++k) for (int n = 0; n < block; ++n) wet[k][n] += dry[k][n];
            if (c("Dry signal") > 0) for (int k = 0; k < work; ++k) for (int n = 0; n < block; ++n) dry[k][n] = k < 2 ? a[k][n] : 0;
            for (int p = 0; 2 * p < work; ++p) { eq[0][p].Process(dry[2 * p], dry[2 * p + 1], block); eq[1][p].Process(wet[2 * p], wet[2 * p + 1], block); }
            for (int n = 0; n < block; ++n) {
                float frame[8] = {};
                for (int k = 0; k < work; ++k) frame[k] = (gd * dry[k][n] + gw * wet[k][n]) * go;
                if (channels > 2) {
                    float sum = 0;
                    for (int k = 0; k < channels; ++k) if (k != 3) sum += frame[k];
                    frame[3] = lfeGain * lfe.Process(sum / (channels - 1));
                }
                vr::dsp::FoldDown(frame, channels, outs);
                for (int k = 0; k < outs && i >= start; ++k) {
                    const double y = c("Bypass") > 0 ? (k < 2 ? in[k][i + n] : 0) : frame[k];
                    s += y * y; e += std::pow(y - ours[k][n], 2);
                }
            }
        }
        const double error = 10 * std::log10((e + 1e-30) / (s + 1e-30));
        if (!(error <= worst)) good = false;
        std::printf("%-18s %6.1f dB%s\n", one.name.c_str(), error, error <= worst ? "" : " !");
    }
    return good ? 0 : 1;
}
