// Two seconds of noise through a program, as raw doubles, for tests/web_parity.mjs:  render_PROGRAM raw.f64
#define FAUSTFLOAT double
#include HEADER
#include <cstdio>
#include <memory>
#include <vector>
int main(int, char **argv) {
    constexpr int block = 128, blocks = 96000 / block * 2;
    const std::unique_ptr<Program> dsp(new Program);
    dsp->init(48000);
    std::uint32_t seed = 1;
    std::vector<double> out;
    double x[2][block], y[8][block], *in[2] = {x[0], x[1]}, *outs[8];
    for (int o = 0; o < 8; ++o) outs[o] = y[o];
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) for (int c = 0; c < 2; ++c) { seed = seed * 1664525u + 1013904223u; x[c][i] = .2 * (seed / 2147483648. - 1); }
        dsp->compute(block, in, outs);
        for (int i = 0; i < block; ++i) { out.push_back(y[0][i]); out.push_back(y[1][i]); }
    }
    std::FILE *f = std::fopen(argv[1], "wb");
    if (!f) return 1;
    std::fwrite(out.data(), sizeof(double), out.size(), f);
    return std::fclose(f);
}
