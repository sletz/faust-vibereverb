// The Faust reverb against VibeReverb, part by part, on settings that do not move: noise bursts, then their tail.
// Compiled once for each output format (FORMAT: 0 stereo, 1 surround, 2 binaural).
//   compare_reverb_FORMAT [worst accepted: dry, early, late (dB)] [cases whose name holds this text]
#include <atomic>
#include <cstring>
#include <memory>
#include <random>
#include <thread>
#include <vector>
#define FAUSTFLOAT float
#ifndef FORMAT
#define FORMAT 0
#endif
#if FORMAT == 1
#include "reverb_parts_surround_dsp.h"
#elif FORMAT == 2
#include "reverb_parts_binaural_dsp.h"
#else
#include "reverb_parts_dsp.h"
#endif
#include "settings.h"
#include "acoustics/Materials.h"
#include "spaces.h"

struct Case { std::string name; Values values; double rate = 48000; };
static const int outs = FORMAT == 1 ? 8 : 2;

static std::vector<Case> allCases() {
    const Values large = { { "Room shape", 3 }, { "Room width", 40 }, { "Room length", 60 }, { "Source X", 20 }, { "Listener X", 20 }, { "Listener Y", 35 } };
    std::vector<Case> c = {
        { "defaults", {} },
        { "44.1 kHz", {}, 44100 }, { "96 kHz", {}, 96000 },
        { "mono source", { { "Mono source", 1 } } },
        { "turned", { { "Listener angle", 40 }, { "Source angle", -30 }, { "Source directivity", 80 }, { "Source X", 7 }, { "Listener Y", 22 } } },
        { "spatialized", { { "Spatialization", 100 } } },
        { "polygon", { { "Room shape", 1 } } },
        { "basilica", { { "Room shape", 2 } } },
        { "Latin cross", large },
        { "rotunda", { { "Room shape", 4 }, { "Rotunda sides", 16 }, { "Room width", 30 }, { "Source X", 15 }, { "Listener X", 14 } } },
#if FORMAT == 0
        { "half spatialized", { { "Spatialization", 50 }, { "Pre-delay", 35 } } },
        { "192 kHz", {}, 192000 },
        { "diffuse field alone", { { "Late", -70 } } },
        { "network alone", { { "Diffuse", -70 } } },
        { "plain network", { { "Diffuse", -70 }, { "Matrix mod", 0 }, { "Mod depth", 0 }, { "Line diffusion", 0 } } },
        { "all-pass lines", { { "Diffuse", -70 }, { "Matrix mod", 0 }, { "Mod depth", 0 } } },
        { "moving lines", { { "Diffuse", -70 }, { "Matrix mod", 0 }, { "Line diffusion", 0 } } },
        { "moving matrix", { { "Diffuse", -70 }, { "Mod depth", 0 }, { "Line diffusion", 0 } } },
        { "manual decay", { { "Decay mode", 1 } } },
        { "hybrid decay", { { "Decay mode", 2 }, { "Band  1 trim", 2 }, { "Band 10 trim", 0.5 }, { "Decay", 1.5 } } },
        { "Sabine", { { "RT60 formula", 1 } } },
        { "small", { { "Size", 0.3 } } }, { "big", { { "Size", 3 } } },
        { "hot and dry", { { "Temperature", 38 }, { "Humidity", 15 } } },
        { "levels", { { "Early", -6 }, { "Late", 3 }, { "Diffuse", -9 }, { "Width", 150 }, { "Diffusion", 20 } } },
        { "scattering", { { "Scattering", 90 } } }, { "no scattering", { { "Scattering", 0 } } },
        { "moved bands", { { "Band  3 freq", 200 }, { "Band  4 freq", 220 }, { "Band  7 freq", 700 } } },
        { "A/B", { { "Mic array", 0 }, { "Mic spacing", 60 }, { "Mic angle", 0 }, { "Mic pattern", 1 } } },
        { "XY", { { "Mic array", 1 }, { "Mic spacing", 0 }, { "Mic angle", 90 }, { "Mic pattern", 0.5 } } },
        { "NOS", { { "Mic array", 3 }, { "Mic spacing", 30 }, { "Mic angle", 90 }, { "Mic pattern", 0.5 } } },
        { "Blumlein", { { "Mic array", 4 }, { "Mic spacing", 0 }, { "Mic angle", 90 }, { "Mic pattern", 0 } } },
        { "Decca tree", { { "Mic array", 5 }, { "Mic spacing", 200 }, { "Mic angle", 0 }, { "Mic pattern", 1 } } },
        { "Mid-Side", { { "Mic array", 6 }, { "Mic spacing", 0 }, { "Mic angle", 0 } } },
#elif FORMAT == 1
        { "7.1", { { "7.1", 1 } } },
        { "7.1, moved", { { "7.1", 1 }, { "Front spacing", 120 }, { "Front centre forward", 40 }, { "Side spacing", 500 }, { "Rear spacing", 100 }, { "Rear distance", 700 }, { "Rear pattern", 0.2 }, { "Rear angle", 110 } } },
#else
        { "no torso", { { "No torso echo", 1 } } },
        { "pinna", { { "Pinna echoes", 1 } } },
        { "big pinna", { { "Pinna echoes", 1 }, { "Pinna size", 140 }, { "Pinna amount", 100 }, { "Head radius", 11 } } },
#endif
    };
#if FORMAT == 0
    for (int order = 0; order < 6; ++order)
        for (int matrix = 0; matrix < 3; ++matrix)
            c.push_back({ std::string("order ") + std::to_string(order) + ", matrix " + std::to_string(matrix), { { "FDN order", order }, { "Matrix", matrix } } });
#endif
    for (int space = 0; space < 10; ++space) c.push_back({ std::string(spaces[space].name) + ", warm", spaceValues(space, 1) });
    return c;
}

int main(int argc, char** argv) {
    const double worst[3] = { argc > 3 ? std::atof(argv[1]) : 0, argc > 3 ? std::atof(argv[2]) : 0, argc > 3 ? std::atof(argv[3]) : 0 };
    const char* only = argc > 4 ? argv[4] : "";
    const auto cases = allCases();
    std::vector<std::string> report(cases.size());
    std::atomic<int> next(0);
    std::atomic<bool> good(true);
    auto work = [&] {
        for (int n; (n = next++) < int(cases.size());) {
            if (!std::strstr(cases[n].name.c_str(), only)) continue;
            const double rate = cases[n].rate;
            const int block = 64, start = int(rate) / block * block, frames = int(2.5 * rate) / block * block;
            std::mt19937 random(1);
            std::normal_distribution<float> normal(0, .1f);
            std::vector<float> in[2] = { std::vector<float>(frames), std::vector<float>(frames) };
            for (int i = start; i < start + int(0.8 * rate); ++i)
                if ((i - start) % int(0.2 * rate) < 0.06 * rate) for (auto& x : in) x[i] = normal(random);
            std::unique_ptr<Program> dsp(new Program);
            dsp->init(int(rate));
            Controls controls;
            dsp->buildUserInterface(&controls);
            controls.set(cases[n].values);
            std::vector<std::vector<float>> ours(3 * outs, std::vector<float>(frames)), theirs = ours;
            for (int i = 0; i < frames; i += block) {
                float* inputs[2] = { &in[0][i], &in[1][i] };
                std::vector<float*> outputs(3 * outs);
                for (int c = 0; c < 3 * outs; ++c) outputs[c] = &ours[c][i];
                dsp->compute(block, inputs, outputs.data());
            }
            for (int part = 1; part < 3; ++part) {
                std::unique_ptr<vr::dsp::ReverbEngine> engine(new vr::dsp::ReverbEngine);
                engine->SetSettings(settingsOf(controls));
                engine->Prepare(rate);
                engine->SetPartsEnabled(part == 1, part == 2, part == 2);
                float wet[8][block], dry[8][block];
                float *w[8], *d[8];
                for (int c = 0; c < 8; ++c) { w[c] = wet[c]; d[c] = dry[c]; }
                for (int i = 0; i < frames; i += block) {
                    engine->Process(&in[0][i], &in[1][i], w, d, block);
                    for (int c = 0; c < outs; ++c) {
                        std::copy(wet[c], wet[c] + block, &theirs[outs * part + c][i]);
                        std::copy(dry[c], dry[c] + block, &theirs[c][i]);
                    }
                }
            }
            char line[256];
            int at = std::snprintf(line, sizeof line, "%-22s", cases[n].name.c_str());
            const char* names[] = { "dry", "early", "late" };
            for (int part = 0; part < 3; ++part) {
                double e = 0, s = 0;
                for (int c = outs * part; c < outs * part + outs; ++c)
                    for (int i = start; i < frames; ++i) {
                        s += double(theirs[c][i]) * theirs[c][i];
                        e += std::pow(double(ours[c][i]) - theirs[c][i], 2);
                    }
                const double db = 10 * std::log10((e + 1e-30) / (s + 1e-30));
                const bool ok = db <= worst[part];
                if (!ok) good = false;
                at += std::snprintf(line + at, sizeof line - at, "  %s %6.1f dB%s", names[part], db, ok ? " " : "!");
            }
            report[n] = line;
        }
    };
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) threads.emplace_back(work);
    for (auto& t : threads) t.join();
    for (auto& line : report) if (!line.empty()) std::puts(line.c_str());
    return good ? 0 : 1;
}
