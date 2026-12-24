// Every control at a random bound: the filter of each line of the late field stays under 0 dB at every frequency, seen on
// 4000 of them. Half of the settings leave the frequencies of the bands where they are.
//   loop_gain [settings] [sample rate]
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <vector>
#define FAUSTFLOAT double
#include HEADER

struct Controls : public UI {
    struct Control { std::string name; double *zone, usual, low, high; };
    std::vector<Control> all;
    void openTabBox(const char*) override {}
    void openHorizontalBox(const char*) override {}
    void openVerticalBox(const char*) override {}
    void closeBox() override {}
    void addButton(const char* l, double* z) override { all.push_back({ l, z, 0, 0, 1 }); }
    void addCheckButton(const char* l, double* z) override { all.push_back({ l, z, 0, 0, 1 }); }
    void addVerticalSlider(const char* l, double* z, double i, double a, double b, double) override { all.push_back({ l, z, i, a, b }); }
    void addHorizontalSlider(const char* l, double* z, double i, double a, double b, double) override { all.push_back({ l, z, i, a, b }); }
    void addNumEntry(const char* l, double* z, double i, double a, double b, double) override { all.push_back({ l, z, i, a, b }); }
    void addHorizontalBargraph(const char*, double*, double, double) override {}
    void addVerticalBargraph(const char*, double*, double, double) override {}
    void addSoundfile(const char*, const char*, Soundfile**) override {}
    void declare(double*, const char*, const char*) override {}
};

int main(int argc, char** argv) {
    const int settings = argc > 1 ? std::atoi(argv[1]) : 1000, rate = argc > 2 ? std::atoi(argv[2]) : 48000, points = 4000, block = 64;
    std::unique_ptr<Program> dsp(new Program);
    dsp->init(rate);
    Controls c;
    dsp->buildUserInterface(&c);
    const int outs = dsp->getNumOutputs(), coefs = 61;
    std::vector<std::vector<double>> y(outs, std::vector<double>(block));
    std::vector<double*> out;
    std::vector<std::vector<double>> lines(32, std::vector<double>(coefs));
    for (auto& v : y) out.push_back(v.data());
    std::vector<double> cosine(points), sine(points);
    for (int p = 0; p < points; ++p) {
        const double w = 2 * M_PI * 5 * std::pow(0.1 * rate, double(p) / (points - 1)) / rate; // from 5 Hz to the half of the rate
        cosine[p] = std::cos(w); sine[p] = std::sin(w);
    }
    int failed = 0;
    double highest = -1e99;
    for (int k = 0; k < settings; ++k) {
        std::mt19937 bound(1000 + k / 2);
        dsp->instanceClear();
        for (auto& e : c.all) {
            const bool high = bound() & 1, place = e.name.rfind("Band", 0) == 0 && e.name.find("freq") != std::string::npos;
            *e.zone = k % 2 && place ? e.usual : high ? e.high : e.low;
        }
        for (int i = 0; i < rate / 10; i += block) {
            dsp->compute(block, nullptr, out.data());
            for (int s = 0; s < block; ++s)
                if (y[0][s] >= 0) for (int f = 0; f < coefs; ++f) lines[int(y[0][s])][f] = y[1 + f][s];
        }
        double top = -1e99, at = 0;
        for (int line = 0; line < 32; ++line) {
            const auto coef = [&](int f) { return lines[line][f]; };
            for (int p = 0; p < points; ++p) {
                const double c1 = cosine[p], s1 = sine[p], c2 = c1 * c1 - s1 * s1, s2 = 2 * s1 * c1;
                const auto power = [&](double a0, double a1, double a2) { return std::pow(a0 + a1 * c1 + a2 * c2, 2) + std::pow(a1 * s1 + a2 * s2, 2); };
                double db = 20 * std::log10(std::fabs(coef(60)) + 1e-300);
                double ratio = 1;
                for (int q = 0; q < 12; ++q) ratio *= power(coef(5 * q), coef(5 * q + 1), coef(5 * q + 2)) / power(1, coef(5 * q + 3), coef(5 * q + 4));
                db += 10 * std::log10(ratio);
                if (!(db <= top)) { top = std::isfinite(db) ? db : 1e99; at = std::atan2(s1, c1) * rate / 2 / M_PI; }
            }
        }
        highest = std::max(highest, top);
        if (top >= 0) { ++failed; if (failed < 13) std::printf("setting %d: %+.4f dB at %.0f Hz\n", k, top, at); }
    }
    std::printf("loop filters, %d settings at %d Hz: %d over 0 dB, the highest %+.4f dB\n", settings, rate, failed, highest);
    return failed > 0;
}
