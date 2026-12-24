// Every control of the reverb at a random bound: each part of the sound stays at a sane level, and dies away once the input
// stops. Half of the settings leave the frequencies of the bands and the corners of the polygon where they are.
//   stability [settings] [sample rate] [threads]
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>
#define FAUSTFLOAT float
#include HEADER

struct Controls : public UI {
    struct Control { std::string name; float *zone, usual, low, high; };
    std::vector<Control> all;
    void openTabBox(const char*) override {}
    void openHorizontalBox(const char*) override {}
    void openVerticalBox(const char*) override {}
    void closeBox() override {}
    void addButton(const char* l, float* z) override { all.push_back({ l, z, 0, 0, 1 }); }
    void addCheckButton(const char* l, float* z) override { all.push_back({ l, z, 0, 0, 1 }); }
    void addVerticalSlider(const char* l, float* z, float i, float a, float b, float) override { all.push_back({ l, z, i, a, b }); }
    void addHorizontalSlider(const char* l, float* z, float i, float a, float b, float) override { all.push_back({ l, z, i, a, b }); }
    void addNumEntry(const char* l, float* z, float i, float a, float b, float) override { all.push_back({ l, z, i, a, b }); }
    void addHorizontalBargraph(const char*, float*, float, float) override {}
    void addVerticalBargraph(const char*, float*, float, float) override {}
    void addSoundfile(const char*, const char*, Soundfile**) override {}
    void declare(float*, const char*, const char*) override {}
};

int main(int argc, char** argv) {
    const int settings = argc > 1 ? std::atoi(argv[1]) : 180, rate = argc > 2 ? std::atoi(argv[2]) : 48000, workers = argc > 3 ? std::atoi(argv[3]) : 4;
    // The loudest rooms, of 1 m with a decay of 30 s and +6 dB, reach some 3000 for a noise of 0.3, as the original does.
    const double sane = 2e4;
    std::atomic<int> next(0), failed(0);
    std::vector<double> loudest(workers);
    auto work = [&](int w) {
        const int block = rate / 100;
        std::unique_ptr<Program> dsp(new Program);
        dsp->init(rate);
        Controls c;
        dsp->buildUserInterface(&c);
        const int ins = dsp->getNumInputs(), outs = dsp->getNumOutputs();
        std::vector<std::vector<float>> x(ins, std::vector<float>(block)), y(outs, std::vector<float>(block));
        std::vector<float*> in, out;
        for (auto& v : x) in.push_back(v.data());
        for (auto& v : y) out.push_back(v.data());
        for (int k; (k = next++) < settings;) {
            std::mt19937 bound(1000 + k / 2), random(1);
            std::normal_distribution<float> normal(0, .3f);
            dsp->instanceClear();
            for (auto& e : c.all) {
                const bool high = bound() & 1, place = (e.name.rfind("Band", 0) == 0 && e.name.find("freq") != std::string::npos) || e.name.rfind("Corner", 0) == 0;
                *e.zone = k % 2 && place ? e.usual : high ? e.high : e.low;
            }
            double top = 0, middle = 0, end = 0;
            for (int b = 0; b < 400; ++b) {
                for (auto& v : x) for (float& s : v) s = b >= 60 && b < 90 ? normal(random) : 0;
                dsp->compute(block, in.data(), out.data());
                double now = 0;
                for (auto& v : y) for (float s : v) now = std::max(now, std::isfinite(s) ? double(std::fabs(s)) : 1e99);
                top = std::max(top, now);
                if (b >= 200 && b < 300) middle = std::max(middle, now);
                if (b >= 300) end = std::max(end, now);
            }
            loudest[w] = std::max(loudest[w], top);
            // A loop close to 0 dB may beat slowly: 10 % more from a second to the next, for a sound that dies within a minute.
            // tests/loop_gain.cpp is the exact judge.
            if (top > sane || (end > 0.01 && end > 1.2 * middle)) {
                ++failed;
                std::printf("setting %d: peak %.3g, then %.3g, then %.3g\n", k, top, middle, end);
            }
        }
    };
    std::vector<std::thread> threads;
    for (int w = 0; w < workers; ++w) threads.emplace_back(work, w);
    for (auto& t : threads) t.join();
    std::printf("%d settings at %d Hz, %d failed; highest peak %.3g\n", settings, rate, int(failed), *std::max_element(loudest.begin(), loudest.end()));
    return failed > 0;
}
