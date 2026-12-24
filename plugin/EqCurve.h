// The response of a band of the equalizers, to draw it: the formulas of equalizerBand in dsp/roomreverb.lib (Bristow-Johnson).
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>

struct EqBand { bool on; int kind; double freq, gain, q; int slope; };

inline double eqDecibels(const EqBand &b, double at, double sampleRate) {
    if (!b.on) return 0;
    const double pi = 3.14159265358979323846, w = 2 * pi * std::min(b.freq, .49 * sampleRate) / sampleRate, s = std::sin(w), c = std::cos(w);
    const std::complex<double> z = std::polar(1., -2 * pi * std::min(at, .499 * sampleRate) / sampleRate);
    const auto ratio = [&](double b0, double b1, double b2, double a0, double a1, double a2) { return std::norm((b0 + z * (b1 + z * b2)) / (a0 + z * (a1 + z * a2))); };
    const auto shelf = [&](double gain, int side) { // side: 1 low, -1 high
        const double A = std::pow(10, gain / 40), k = 2 * std::sqrt(A) * s / (2 * b.q), d = side * c;
        return ratio(A * ((A + 1) - (A - 1) * d + k), side * 2 * A * ((A - 1) - (A + 1) * d), A * ((A + 1) - (A - 1) * d - k),
                     (A + 1) + (A - 1) * d + k, side * -2 * ((A - 1) + (A + 1) * d), (A + 1) + (A - 1) * d - k);
    };
    // Bell, notch and band-pass keep their width in octaves near the top of the band
    const double wide = s * std::sinh(std::asinh(1 / (2 * b.q)) * w / s);
    double power = 1;
    switch (b.kind) {
    case 0: { const double A = std::pow(10, b.gain / 40); power = ratio(1 + wide * A, -2 * c, 1 - wide * A, 1 + wide / A, -2 * c, 1 - wide / A); break; }
    case 1: power = shelf(b.gain, 1); break;
    case 2: power = shelf(b.gain, -1); break;
    case 3:
    case 4:
        for (int i = 0; i <= b.slope; ++i) {
            const double q = b.slope < 1 ? b.q : 1 / (2 * std::sin((2 * i + 1) * pi / (4 * (b.slope + 1)))), a = s / (2 * q), m = b.kind == 3 ? 1 + c : 1 - c;
            power *= ratio(m / 2, b.kind == 3 ? -m : m, m / 2, 1 + a, -2 * c, 1 - a);
        }
        break;
    case 5: power = ratio(1, -2 * c, 1, 1 + wide, -2 * c, 1 - wide); break;
    case 6: power = ratio(wide, 0, -wide, 1 + wide, -2 * c, 1 - wide); break;
    default: power = shelf(-b.gain / 2, 1) * shelf(b.gain / 2, -1); break;
    }
    return 10 * std::log10(std::max(1e-12, power));
}
