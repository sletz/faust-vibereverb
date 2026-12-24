// The four Faust programs (dsp/vibereverb*.dsp) seen from the plugin: their controls, by name, become its parameters.
#pragma once
#ifndef FAUSTFLOAT
#define FAUSTFLOAT double
#endif
#include "faust/gui/UI.h"
#include "faust/gui/meta.h"
#include "faust/dsp/dsp.h"
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rooms {
dsp *new_vibereverb();
dsp *new_vibereverb_surround();
dsp *new_vibereverb_binaural();
dsp *new_vibereverb_ambisonics();
constexpr int kinds = 4; // 0: stereo, 1: 5.1 and 7.1, 2: binaural, 3: Ambisonics
inline dsp *make(int kind) { return kind == 0 ? new_vibereverb() : kind == 1 ? new_vibereverb_surround() : kind == 2 ? new_vibereverb_binaural() : new_vibereverb_ambisonics(); }

struct Control {
    std::string name, group, unit;
    std::vector<std::string> choices; // of a menu
    double init = 0, min = 0, max = 1, step = 1;
    bool toggle = false, log = false, shown = false; // shown: written by the program
    FAUSTFLOAT *zone = nullptr;
};

// The controls of a program, in the order of its interface.
class Controls final : public UI {
public:
    std::vector<Control> list;
    void openTabBox(const char *label) override { groups.push_back(label); }
    void openHorizontalBox(const char *label) override { groups.push_back(label); }
    void openVerticalBox(const char *label) override { groups.push_back(label); }
    void closeBox() override { groups.pop_back(); }
    void addButton(const char *label, FAUSTFLOAT *zone) override { add(label, zone, 0, 0, 1, 1).toggle = true; }
    void addCheckButton(const char *label, FAUSTFLOAT *zone) override { add(label, zone, 0, 0, 1, 1).toggle = true; }
    void addVerticalSlider(const char *label, FAUSTFLOAT *zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override { add(label, zone, init, min, max, step); }
    void addHorizontalSlider(const char *label, FAUSTFLOAT *zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override { add(label, zone, init, min, max, step); }
    void addNumEntry(const char *label, FAUSTFLOAT *zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override { add(label, zone, init, min, max, step); }
    void addHorizontalBargraph(const char *label, FAUSTFLOAT *zone, FAUSTFLOAT min, FAUSTFLOAT max) override { add(label, zone, 0, min, max, 0).shown = true; }
    void addVerticalBargraph(const char *label, FAUSTFLOAT *zone, FAUSTFLOAT min, FAUSTFLOAT max) override { add(label, zone, 0, min, max, 0).shown = true; }
    void addSoundfile(const char *, const char *, Soundfile **) override {}
    void declare(FAUSTFLOAT *zone, const char *key, const char *value) override { if (zone) meta[zone][key] = value; }

private:
    std::vector<std::string> groups;
    std::map<FAUSTFLOAT *, std::map<std::string, std::string>> meta;
    Control &add(const char *label, FAUSTFLOAT *zone, double init, double min, double max, double step) {
        Control c;
        c.name = label; c.zone = zone; c.init = init; c.min = min; c.max = max; c.step = step;
        if (groups.size() > 1) c.group = groups[1];
        auto &m = meta[zone];
        c.unit = m["unit"];
        c.log = m["scale"] == "log";
        const std::string &style = m["style"]; // menu{'A':0;'B':1}
        if (style.compare(0, 5, "menu{") == 0)
            for (std::size_t from = style.find('\''); from != std::string::npos;) {
                const std::size_t to = style.find('\'', from + 1);
                if (to == std::string::npos) break;
                c.choices.push_back(style.substr(from + 1, to - from - 1));
                from = style.find('\'', to + 1);
            }
        list.push_back(c);
        return list.back();
    }
};

// Every control of the programs, once: the parameters of the plugin. The plugin sets "7.1" and "Output channels" itself.
inline const std::vector<Control> &parameters() {
    static const std::vector<Control> all = [] {
        std::vector<Control> out;
        for (int kind = 0; kind < kinds; ++kind) {
            const std::unique_ptr<dsp> program(make(kind));
            Controls controls;
            program->buildUserInterface(&controls);
            for (auto &c : controls.list) {
                if (c.shown || c.name == "7.1" || c.name == "Output channels") continue;
                bool known = false;
                for (const auto &o : out) known = known || o.name == c.name;
                c.zone = nullptr;
                if (!known) out.push_back(c);
            }
        }
        return out;
    }();
    return all;
}

inline int indexOf(const std::string &name) { // -1 if there is none
    const auto &all = parameters();
    for (std::size_t i = 0; i < all.size(); ++i) if (all[i].name == name) return int(i);
    return -1;
}
inline std::string numbered(const char *format, int n) {
    char text[64];
    std::snprintf(text, sizeof text, format, n);
    return text;
}

// A program at work.
struct Room {
    int kind;
    std::unique_ptr<dsp> program;
    std::vector<std::pair<int, FAUSTFLOAT *>> links; // parameter, control
    FAUSTFLOAT *sevenOne = nullptr, *channels = nullptr, *monoSource = nullptr, *bypass = nullptr;
    const FAUSTFLOAT *decay[12]{};
    Room(int which, int sampleRate) : kind(which), program(make(which)) {
        program->init(sampleRate);
        Controls controls;
        program->buildUserInterface(&controls);
        int bands = 0;
        for (const auto &c : controls.list) {
            if (c.shown) { if (bands < 12) decay[bands++] = c.zone; continue; }
            if (c.name == "7.1") sevenOne = c.zone;
            else if (c.name == "Output channels") channels = c.zone;
            else links.push_back({indexOf(c.name), c.zone});
            if (c.name == "Mono source") monoSource = c.zone;
            if (c.name == "Bypass") bypass = c.zone;
        }
    }
};
}
