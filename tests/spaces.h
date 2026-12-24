// The 10 factory spaces of VibeReverb, as controls of dsp/vibereverb.dsp (from state/FactoryPresets.h).
#pragma once
struct Space {
    const char* name; double w, l, h; int material[3]; double srcX, srcY, srcZ, srcWidth, lisX, lisY, lisZ, preDelay;
    int shape = 0; double nave = 10, transept = 10; int sides = 12; double vault = 0;
};
static const Space spaces[10] = {
    { "Room", 5., 6., 2.6, { 4, 3, 20 }, 2.5, 1.5, 1.2, 1.0, 2.5, 4.2, 1.2, 0. },
    { "Studio", 8., 10., 3.5, { 17, 7, 11 }, 4.0, 3.0, 1.5, 1.5, 4.0, 6.5, 1.5, 3. },
    { "Stage", 20., 28., 12., { 17, 13, 8 }, 10.0, 6.0, 1.6, 4.0, 10.0, 14.0, 3.0, 8. },
    { "Chamber hall", 12.3, 22.9, 10.2, { 4, 3, 21 }, 6.15, 3.5, 1.5, 3.0, 6.15, 13.0, 1.2, 10. },
    { "Hall", 19.1, 48.9, 17.75, { 16, 3, 14 }, 9.55, 6.0, 1.6, 8.0, 9.55, 24.0, 1.2, 15. },
    { "Church", 14., 35., 15., { 5, 7, 18 }, 7.0, 5.0, 1.8, 3.0, 7.0, 22.0, 1.2, 15. },
    { "Cathedral", 35., 100., 30., { 19, 5, 5 }, 17.5, 12.0, 2.0, 6.0, 17.5, 55.0, 1.2, 25. },
    { "Basilica", 30., 70., 18., { 19, 7, 6 }, 15.0, 9.0, 1.8, 4.0, 15.0, 40.0, 1.2, 20., 2, 14., 10., 12, 6. },
    { "Baroque church", 34., 60., 16., { 3, 4, 18 }, 17.0, 8.0, 1.8, 3.0, 17.0, 38.0, 1.2, 18., 3, 14., 14., 12, 7. },
    { "Rotunda", 43.3, 43.3, 21.7, { 19, 0, 6 }, 21.65, 12.0, 1.6, 2.0, 21.65, 28.0, 1.6, 20., 4, 14., 10., 16, 21.65 },
};
static const double tones[3][12] = {
    { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1.4, 1.35, 1.3, 1.22, 1.15, 1.08, 1.0, 0.95, 0.9, 0.85, 0.8, 0.75 },
    { 0.9, 0.9, 0.92, 0.95, 0.98, 1.0, 1.0, 1.08, 1.15, 1.25, 1.35, 1.45 },
};
inline Values spaceValues(int space, int tone) {
    const Space& s = spaces[space];
    Values v = {
        { "Decay mode", 2 }, { "Room shape", double(s.shape) }, { "Nave width", s.nave }, { "Transept depth", s.transept },
        { "Rotunda sides", double(s.sides) }, { "Vault rise", s.vault }, { "Room width", s.w }, { "Room length", s.l }, { "Room height", s.h },
        { "Source X", s.srcX }, { "Source Y", s.srcY }, { "Source height", s.srcZ }, { "Source width", s.srcWidth },
        { "Listener X", s.lisX }, { "Listener Y", s.lisY }, { "Listener height", s.lisZ }, { "Pre-delay", s.preDelay },
    };
    const char* surfaces[3] = { "Walls absorption %2d", "Ceiling absorption %2d", "Floor absorption %2d" };
    const auto freqs = vr::dsp::DefaultBandFreqs();
    for (int k = 0; k < 12; ++k) {
        char name[64];
        std::snprintf(name, sizeof name, "Band %2d trim", k + 1); v[name] = tones[tone][k];
        for (int i = 0; i < 3; ++i) {
            std::snprintf(name, sizeof name, surfaces[i], k + 1);
            v[name] = vr::acoustics::MaterialAbsorptionAt(vr::acoustics::MaterialLibrary()[s.material[i]], freqs[k]);
        }
    }
    return v;
}
