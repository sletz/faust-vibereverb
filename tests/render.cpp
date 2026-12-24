// Two seconds of noise through a program, as raw doubles, for tests/web_parity.mjs:  render_PROGRAM raw.f64 [LABEL=VALUE]...
#define FAUSTFLOAT double
#include HEADER
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
struct Set : public UI { // the control of this label
    std::string label; double value; bool found = false;
    void add(const char *l, double *z) { if (label == l) { *z = value; found = true; } }
    void openTabBox(const char *) override {}
    void openHorizontalBox(const char *) override {}
    void openVerticalBox(const char *) override {}
    void closeBox() override {}
    void addButton(const char *l, double *z) override { add(l, z); }
    void addCheckButton(const char *l, double *z) override { add(l, z); }
    void addVerticalSlider(const char *l, double *z, double, double, double, double) override { add(l, z); }
    void addHorizontalSlider(const char *l, double *z, double, double, double, double) override { add(l, z); }
    void addNumEntry(const char *l, double *z, double, double, double, double) override { add(l, z); }
    void addHorizontalBargraph(const char *, double *, double, double) override {}
    void addVerticalBargraph(const char *, double *, double, double) override {}
    void addSoundfile(const char *, const char *, Soundfile **) override {}
};
int main(int argc, char **argv) {
    constexpr int block = 128, blocks = 96000 / block * 2;
    const std::unique_ptr<Program> dsp(new Program);
    dsp->init(48000);
    for (int a = 2; a < argc; ++a) {
        const std::string text = argv[a];
        Set set;
        set.label = text.substr(0, text.find('='));
        set.value = std::stod(text.substr(text.find('=') + 1));
        dsp->buildUserInterface(&set);
        if (!set.found) { std::fprintf(stderr, "no control %s\n", set.label.c_str()); return 1; }
    }
    std::uint32_t seed = 1;
    std::vector<double> out;
    double x[2][block], y[8][block], *in[2] = {x[0], x[1]}, *outs[8];
    for (int o = 0; o < 8; ++o) outs[o] = y[o];
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) for (int c = 0; c < 2; ++c) { seed = seed * 1664525u + 1013904223u; x[c][i] = .2 * (seed / 2147483648. - 1); }
        dsp->compute(block, in, outs);
        for (int i = 0; i < block; ++i) { for (int o = 0; o < dsp->getNumOutputs(); ++o) out.push_back(y[o][i]); }
    }
    std::FILE *f = std::fopen(argv[1], "wb");
    if (!f) return 1;
    std::fwrite(out.data(), sizeof(double), out.size(), f);
    return std::fclose(f);
}
