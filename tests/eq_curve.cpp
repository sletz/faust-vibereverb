// One point of the curve of the plugin, for tests/eq_curve.mjs.
#include "EqCurve.h"
#include <cstdio>
#include <cstdlib>
int main(int, char **v) { std::printf("%.12g\n", eqDecibels({true, std::atoi(v[1]), std::atof(v[2]), std::atof(v[3]), std::atof(v[4]), std::atoi(v[5])}, std::atof(v[6]), 48000)); }
