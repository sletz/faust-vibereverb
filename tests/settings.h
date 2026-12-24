// The controls of dsp/vibereverb.dsp, by name, and the same values in the settings of VibeReverb.
#pragma once
#include "dsp/ReverbEngine.h"
#include "spatial/MicArray.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

using Values = std::map<std::string, double>;

// Collects the controls of a Faust program.
struct Controls : public UI {
    struct Control { FAUSTFLOAT* zone; double init, low, high; };
    std::map<std::string, Control> all;
    void add(const char* label, FAUSTFLOAT* zone, double init, double low, double high) { all[label] = { zone, init, low, high }; }
    void openTabBox(const char*) override {}
    void openHorizontalBox(const char*) override {}
    void openVerticalBox(const char*) override {}
    void closeBox() override {}
    void addButton(const char* l, FAUSTFLOAT* z) override { add(l, z, 0, 0, 1); }
    void addCheckButton(const char* l, FAUSTFLOAT* z) override { add(l, z, 0, 0, 1); }
    void addVerticalSlider(const char* l, FAUSTFLOAT* z, FAUSTFLOAT i, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT) override { add(l, z, i, a, b); }
    void addHorizontalSlider(const char* l, FAUSTFLOAT* z, FAUSTFLOAT i, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT) override { add(l, z, i, a, b); }
    void addNumEntry(const char* l, FAUSTFLOAT* z, FAUSTFLOAT i, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT) override { add(l, z, i, a, b); }
    void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
    void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
    void addSoundfile(const char*, const char*, Soundfile**) override {}
    void declare(FAUSTFLOAT*, const char*, const char*) override {}
    void set(const Values& values) {
        for (auto& c : all) *c.second.zone = FAUSTFLOAT(c.second.init);
        for (auto& v : values) {
            auto c = all.find(v.first);
            if (c == all.end()) { std::fprintf(stderr, "no control named %s\n", v.first.c_str()); std::exit(1); }
            *c->second.zone = FAUSTFLOAT(v.second);
        }
    }
    double operator()(const std::string& label) const {
        auto c = all.find(label);
        if (c == all.end()) { std::fprintf(stderr, "no control named %s\n", label.c_str()); std::exit(1); }
        return *c->second.zone;
    }
};

inline vr::dsp::ReverbSettings settingsOf(const Controls& c) {
    using namespace vr;
    vr::dsp::ReverbSettings s;
    auto db = [](double x) { return x <= -69.95 ? 0. : std::pow(10., x / 20.); };
    auto band = [&](const char* format, int k) { char name[64]; std::snprintf(name, sizeof(name), format, k + 1); return c(name); };
    const int orders[] = { 4, 8, 12, 16, 24, 32 };
    s.order = orders[int(c("FDN order"))];
    s.matrix = vr::dsp::MatrixType(int(c("Matrix")));
    s.diffusion = c("Diffusion") / 100; s.modRateHz = c("Mod rate"); s.modDepthMs = c("Mod depth");
    s.matrixModRateHz = c("Matrix rate"); s.matrixModRad = 1.5 * c("Matrix mod") / 100; s.lineAllpassGain = 0.6 * c("Line diffusion") / 100;
    for (int k = 0; k < 12; ++k) {
        s.bandFreqs[k] = band("Band %2d freq", k); s.rt60[k] = band("Band %2d RT60", k); s.trims[k] = band("Band %2d trim", k);
        s.room.absorption[0][k] = band("Walls absorption %2d", k);
        s.room.absorption[1][k] = band("Ceiling absorption %2d", k);
        s.room.absorption[2][k] = band("Floor absorption %2d", k);
    }
    s.decayMode = acoustics::DecayMode(int(c("Decay mode"))); s.decayScale = c("Decay");
    s.room.formula = acoustics::Rt60Formula(int(c("RT60 formula")));
    s.room.width = c("Room width"); s.room.length = c("Room length"); s.room.height = c("Room height"); s.room.scale = c("Size");
    auto& shape = s.room.shape;
    shape.shape = acoustics::RoomShape(int(c("Room shape"))); shape.naveWidth = c("Nave width"); shape.transeptWidth = c("Transept depth");
    shape.rotundaSides = int(c("Rotunda sides")); shape.vaultRise = c("Vault rise"); shape.polygonCount = int(c("Polygon corners"));
    for (int k = 0; k < 16; ++k) { shape.polygon[2 * k] = band("Corner %2d X", k) / 100; shape.polygon[2 * k + 1] = band("Corner %2d Y", k) / 100; }
    s.room.temperatureC = c("Temperature"); s.room.humidityPct = c("Humidity");
    s.room.source = { c("Source X"), c("Source Y"), c("Source height") }; s.room.sourceWidth = c("Source width");
    s.room.sourceYawDeg = c("Source angle"); s.room.sourceDirectivity = c("Source directivity") / 100;
    s.stereoSource = c("Mono source") == 0;
    s.room.listener = { c("Listener X"), c("Listener Y"), c("Listener height") }; s.room.listenerYawDeg = c("Listener angle");
    s.mics.format = spatial::OutputFormat::Stereo;
#if FORMAT == 1
    s.mics.format = c("7.1") > 0 ? spatial::OutputFormat::Surround71 : spatial::OutputFormat::Surround51;
    s.mics.frontSpacingM = c("Front spacing") / 100; s.mics.frontCentreM = c("Front centre forward") / 100;
    s.mics.sideSpacingM = c("Side spacing") / 100; s.mics.rearSpacingM = c("Rear spacing") / 100;
    s.mics.rearDistanceM = c("Rear distance") / 100; s.mics.rearPattern = c("Rear pattern"); s.mics.rearAngleDeg = c("Rear angle");
#elif FORMAT == 2
    s.mics.format = spatial::OutputFormat::Binaural;
    s.mics.headRadiusM = c("Head radius") / 100; s.mics.torsoEcho = c("No torso echo") == 0; s.mics.pinna = c("Pinna echoes") > 0;
    s.mics.pinnaSize = c("Pinna size") / 100; s.mics.pinnaAmount = c("Pinna amount") / 100;
#else
    s.mics.type = spatial::ArrayType(int(c("Mic array"))); s.mics.spacingM = c("Mic spacing") / 100; s.mics.angleDeg = c("Mic angle");
    s.mics.pattern = c("Mic pattern"); s.mics.centreOffsetM = c("Centre mic forward") / 100; s.mics.centreLevelDb = c("Centre mic level");
#endif
    s.preDelayMs = c("Pre-delay"); s.earlyGain = db(c("Early")); s.lateGain = db(c("Late")); s.diffuseGain = db(c("Diffuse"));
    s.scattering = c("Scattering") / 100; s.width = c("Width") / 100; s.spatialization = c("Spatialization") / 100;
    return s;
}
