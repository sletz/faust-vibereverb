// The interface: a plan of the room, the materials, the microphones, the late field and the equalizers in five tabs, and the
// levels under them.
#pragma once
#include "EqCurve.h"
#include "FaustVibeReverb.h"
#include "IControls.h"
#include "Presets.h"
#include <array>
#include <functional>
#include <utility>

using namespace iplug;
using namespace igraphics;

namespace view {
const IColor paper{255, 245, 245, 243}, panel{255, 255, 255, 255}, line{255, 214, 214, 210}, text{255, 30, 30, 30}, soft{255, 96, 96, 96}, accent{255, 31, 47, 92}, tint{255, 226, 230, 240},
    warm{255, 176, 92, 40};
constexpr float margin = 14, tabsTop = 52, paneTop = 92, paneBottom = 540, cellW = 84, cellH = 88;

inline IText label(float size = 13, const IColor &color = soft, EAlign align = EAlign::Center) { return IText(size, color, "Roboto-Regular", align, EVAlign::Middle); }
inline std::string shown(double v, const char *unit = "") {
    char t[48];
    std::snprintf(t, sizeof t, std::abs(v) >= 100 ? "%.0f" : std::abs(v) >= 10 ? "%.1f" : "%.2f", v);
    std::string s = t;
    return *unit ? s + " " + unit : s;
}
inline float logPosition(double v, double lo, double hi) { return float(std::log(v / lo) / std::log(hi / lo)); }
}

class Knob final : public IKnobControlBase {
public:
    Knob(const IRECT &r, int param, const char *name) : IKnobControlBase(r, param), name(name) {}
    void Draw(IGraphics &g) override {
        using namespace view;
        const IParam *p = GetParam();
        if (!p) return;
        const float x = mRECT.MW(), y = mRECT.T + 40, r = 19, v = float(GetValue());
        const float from = -135, to = -135 + 270 * v, zero = p->GetMin() < 0 && p->GetMax() > 0 && p->GetMin() > -70 ? -135 + 270 * float(p->ToNormalized(0)) : from;
        g.DrawText(label(12), name, mRECT.GetFromTop(16));
        g.DrawArc(line, x, y, r, from, -from, nullptr, 4);
        g.DrawArc(accent, x, y, r, std::min(zero, to), std::max(zero, to), nullptr, 4);
        g.FillCircle(mMouseIsOver ? tint : panel, x, y, r - 5);
        g.DrawRadialLine(accent, x, y, to, 4, r - 5, nullptr, 2);
        WDL_String s;
        p->GetDisplay(s);
        const bool plain = p->GetDisplayText(p->Value())[0] == 0; // not a word such as "off"
        g.DrawText(label(12, text), (std::string(s.Get()) + (plain && p->GetLabel()[0] ? std::string(" ") + p->GetLabel() : "")).c_str(), valueArea());
    }
    void OnMouseDown(float x, float y, const IMouseMod &mod) override {
        if (valueArea().Contains(x, y)) PromptUserInput(valueArea());
        else IKnobControlBase::OnMouseDown(x, y, mod);
    }

private:
    IRECT valueArea() const { return {mRECT.L, mRECT.T + 62, mRECT.R, mRECT.T + 78}; }
    const char *name;
};

// A menu; `chosen` runs after the parameter has changed.
class Choice final : public IControl {
public:
    Choice(const IRECT &r, int param, const char *name, std::function<void(int)> chosen = nullptr) : IControl(r, param), name(name), chosen(std::move(chosen)) {}
    void Draw(IGraphics &g) override {
        using namespace view;
        const IRECT box = mRECT.GetFromTop(48).GetReducedFromTop(20).GetHPadded(-3);
        g.DrawText(label(12), name, mRECT.GetFromTop(16));
        g.FillRoundRect(mMouseIsOver ? tint : panel, box, 4);
        g.DrawRoundRect(line, box, 4);
        if (const IParam *p = GetParam()) g.DrawText(label(12.5f, text, EAlign::Near), p->GetDisplayText(p->Value()), box.GetHPadded(-8));
        g.FillTriangle(soft, box.R - 15, box.MH() - 2, box.R - 7, box.MH() - 2, box.R - 11, box.MH() + 3);
    }
    void OnMouseDown(float, float, const IMouseMod &) override { PromptUserInput(mRECT.GetFromTop(48).GetReducedFromTop(20)); }
    void OnPopupMenuSelection(IPopupMenu *selected, int valIdx) override {
        IControl::OnPopupMenuSelection(selected, valIdx);
        if (chosen && selected && selected->GetChosenItemIdx() >= 0) chosen(selected->GetChosenItemIdx());
    }

private:
    const char *name;
    std::function<void(int)> chosen;
};

class Switch final : public IControl {
public:
    Switch(const IRECT &r, int param, const char *name) : IControl(r, param), name(name) { mDblAsSingleClick = true; }
    void Draw(IGraphics &g) override {
        using namespace view;
        const bool on = GetValue() > .5;
        const float w = 34, h = 18;
        const IRECT box{mRECT.MW() - w / 2, mRECT.T + 25, mRECT.MW() + w / 2, mRECT.T + 25 + h};
        g.DrawText(label(12), name, mRECT.GetFromTop(16));
        g.FillRoundRect(on ? accent : line, box, h / 2);
        g.FillCircle(panel, on ? box.R - h / 2 : box.L + h / 2, box.MH(), h / 2 - 2.5f);
    }
    void OnMouseDown(float, float, const IMouseMod &) override { SetValue(GetValue() > .5 ? 0 : 1); SetDirty(true); }

private:
    const char *name;
};

// What the graphs share: they read the parameters and change them by index.
class Graph : public IControl {
public:
    Graph(const IRECT &r, FaustVibeReverb &p) : IControl(r), plug(p) {}
    bool IsDirty() override {
        const double before = std::exchange(last, signature());
        return IControl::IsDirty() || before != last;
    }

protected:
    FaustVibeReverb &plug;
    double get(int index) const { return index < 0 ? 0 : plug.value(index); }
    static std::array<int, 12> twelve(const char *format) {
        std::array<int, 12> out{};
        for (int b = 0; b < 12; ++b) out[std::size_t(b)] = FaustVibeReverb::find(rooms::numbered(format, b + 1));
        return out;
    }
    virtual double signature() const = 0;
    template <class List> double mix(const List &indices, double seed) const {
        for (const int i : indices) seed = seed * 1.000123 + get(i) * 1.37;
        return seed;
    }
    // Frequencies from left to right, 40 Hz to 16 kHz marked
    static float across(const IRECT &r, double f, double lo, double hi) { return r.L + r.W() * view::logPosition(f, lo, hi); }
    static double frequency(const IRECT &r, float x, double lo, double hi) { return lo * std::pow(hi / lo, std::clamp((x - r.L) / r.W(), 0.f, 1.f)); }
    void frequencies(IGraphics &g, const IRECT &r, double lo, double hi) const {
        for (const auto &[f, name] : {std::pair{50., "50"}, {100., "100"}, {200., "200"}, {500., "500"}, {1000., "1k"}, {2000., "2k"}, {5000., "5k"}, {10000., "10k"}}) {
            const float x = across(r, f, lo, hi);
            g.DrawLine(view::line.WithOpacity(.6f), x, r.T, x, r.B);
            g.DrawText(view::label(11), name, {x - 20, r.B + 2, x + 20, r.B + 16});
        }
    }
    void frame(IGraphics &g) const {
        g.FillRoundRect(view::panel, mRECT, 6);
        g.DrawRoundRect(view::line, mRECT, 6);
    }

private:
    double last = -1;
};

// The room from above, its front at the top. The source, the listener, their directions and the corners of a polygon are dragged.
class PlanView final : public Graph {
public:
    PlanView(const IRECT &r, FaustVibeReverb &p) : Graph(r, p) {
        const char *names[] = {"Room width", "Room length", "Source X", "Source Y", "Listener X", "Listener Y", "Source angle", "Listener angle", "Source width", "Room shape", "Nave width",
            "Transept depth", "Rotunda sides", "Polygon corners", "Source directivity", "Mono source"};
        for (int i = 0; i < 16; ++i) ids[i] = FaustVibeReverb::find(names[i]);
        for (int c = 0; c < 16; ++c) {
            corners[2 * c] = FaustVibeReverb::find(rooms::numbered("Corner %2d X", c + 1));
            corners[2 * c + 1] = FaustVibeReverb::find(rooms::numbered("Corner %2d Y", c + 1));
        }
    }
    void Draw(IGraphics &g) override {
        using namespace view;
        frame(g);
        place();
        const double w = at(kWidth), l = at(kLength);
        const IRECT box{X(0), Y(0), X(w), Y(l)};
        double step = 50;
        for (const double s : {.5, 1., 2., 5., 10., 20.}) if (s * scale >= 28) { step = s; break; }
        for (double x = step; x < w - 1e-6; x += step) g.DrawLine(line.WithOpacity(.55f), X(x), box.T, X(x), box.B);
        for (double y = step; y < l - 1e-6; y += step) g.DrawLine(line.WithOpacity(.55f), box.L, Y(y), box.R, Y(y));
        if (at(kShape) > 0) g.DrawRect(line, box);
        const auto points = outline();
        const auto path = [&] {
            for (std::size_t i = 0; i < points.size(); ++i) i ? g.PathLineTo(X(points[i].first), Y(points[i].second)) : g.PathMoveTo(X(points[i].first), Y(points[i].second));
            g.PathClose();
        };
        path(); g.PathFill(accent.WithOpacity(.06f));
        path(); g.PathStroke(soft, 2);
        if (at(kShape) == 1)
            for (const auto &p : points) { const IRECT r{X(p.first) - 4, Y(p.second) - 4, X(p.first) + 4, Y(p.second) + 4}; g.FillRect(panel, r); g.DrawRect(accent, r); }
        g.DrawText(label(11), "Front", {box.L, box.T + 2, box.R, box.T + 16});
        g.DrawText(label(11, soft, EAlign::Near), ("Room " + shown(w) + " x " + shown(l, "m") + ", grid " + shown(step, "m")).c_str(), mRECT.GetFromBottom(20).GetHPadded(-12));
        // The two sources of a stereo sound, across its direction
        const float sx = X(at(kSourceX)), sy = Y(at(kSourceY)), half = at(kMono) > 0 ? 0 : float(at(kSourceWidth) / 2 * scale);
        if (half > 0) {
            const float a = float(at(kSourceAngle) * PI / 180), dx = half * std::cos(a), dy = half * std::sin(a); // left to the listener's left
            g.DrawLine(warm, sx - dx, sy - dy, sx + dx, sy + dy);
            g.FillCircle(warm, sx - dx, sy - dy, 3); g.FillCircle(warm, sx + dx, sy + dy, 3);
        }
        marker(g, warm, "S", sx, sy, 180 + at(kSourceAngle), at(kDirectivity) > 0);
        marker(g, accent, "L", X(at(kListenerX)), Y(at(kListenerY)), at(kListenerAngle), true);
    }
    void OnMouseDown(float x, float y, const IMouseMod &) override {
        place();
        held = -1;
        double nearest = 14;
        const auto test = [&](int what, float px, float py) { const double d = std::hypot(x - px, y - py); if (d < nearest) { nearest = d; held = what; } };
        for (const int who : {0, 1}) {
            const float cx = X(at(who ? kListenerX : kSourceX)), cy = Y(at(who ? kListenerY : kSourceY));
            const double a = (who ? at(kListenerAngle) : 180 + at(kSourceAngle)) * PI / 180;
            test(who, cx, cy);
            test(2 + who, cx + float(reach * std::sin(a)), cy - float(reach * std::cos(a)));
        }
        if (at(kShape) == 1) { const auto p = outline(); for (std::size_t i = 0; i < p.size(); ++i) test(4 + int(i), X(p[i].first), Y(p[i].second)); }
    }
    void OnMouseDrag(float x, float y, float, float, const IMouseMod &) override {
        if (held < 0) return;
        const double w = at(kWidth), l = at(kLength), rx = std::clamp(double(x - left) / scale, 0., w), ry = std::clamp(double(y - top) / scale, 0., l);
        if (held < 2) { plug.change(ids[held ? kListenerX : kSourceX], rx); plug.change(ids[held ? kListenerY : kSourceY], ry); }
        else if (held < 4) {
            const bool listener = held == 3;
            double a = std::atan2(x - X(at(listener ? kListenerX : kSourceX)), Y(at(listener ? kListenerY : kSourceY)) - y) * 180 / PI;
            if (!listener) a += a > 0 ? -180 : 180;
            plug.change(ids[listener ? kListenerAngle : kSourceAngle], std::round(a));
        } else { plug.change(corners[2 * (held - 4)], 100 * rx / w); plug.change(corners[2 * (held - 4) + 1], 100 * ry / l); }
    }
    void OnMouseUp(float, float, const IMouseMod &) override { held = -1; }

protected:
    double signature() const override { return mix(corners, mix(ids, 0)); }

private:
    enum { kWidth, kLength, kSourceX, kSourceY, kListenerX, kListenerY, kSourceAngle, kListenerAngle, kSourceWidth, kShape, kNave, kTransept, kSides, kCorners, kDirectivity, kMono };
    static constexpr double reach = 26;
    int ids[16], corners[32], held = -1;
    float scale = 1, left = 0, top = 0;
    double at(int k) const { return get(ids[k]); }
    float X(double x) const { return left + float(x) * scale; }
    float Y(double y) const { return top + float(y) * scale; }
    void place() {
        const IRECT r = mRECT.GetPadded(-14).GetReducedFromBottom(14);
        scale = float(std::min(r.W() / at(kWidth), r.H() / at(kLength)));
        left = r.MW() - float(at(kWidth)) * scale / 2;
        top = r.T;
    }
    void marker(IGraphics &g, const IColor &c, const char *name, float x, float y, double degrees, bool directed) const {
        const double a = degrees * PI / 180;
        const float tx = x + float(reach * std::sin(a)), ty = y - float(reach * std::cos(a));
        g.DrawLine(directed ? c : c.WithOpacity(.35f), x, y, tx, ty, nullptr, 2);
        g.FillCircle(directed ? c : view::line, tx, ty, 3.5f);
        g.FillCircle(c, x, y, 10);
        g.DrawText(view::label(12, view::panel), name, {x - 10, y - 10, x + 10, y + 10});
    }
    // The plans of rr.reverb, before "Size"
    std::vector<std::pair<double, double>> outline() const {
        const double w = at(kWidth), l = at(kLength);
        std::vector<std::pair<double, double>> p;
        switch (int(at(kShape))) {
        case 1:
            for (int i = 0; i < int(at(kCorners)); ++i) p.push_back({get(corners[2 * i]) / 100 * w, get(corners[2 * i + 1]) / 100 * l});
            break;
        case 2: {
            const double r = std::clamp(at(kNave), 1., w) / 2, front = std::min(r, .45 * l);
            p = {{0, front}};
            for (int i = 0; i <= 5; ++i) p.push_back({w / 2 - r * std::cos(PI * i / 5), front - front * std::sin(PI * i / 5)});
            for (const auto &q : {std::pair{w, front}, {w, l}, {0., l}}) p.push_back(q);
            break;
        }
        case 3: {
            const double n = std::clamp(at(kNave), 1., w), t = std::clamp(at(kTransept), 1., std::max(1., .6 * l)), a = std::min(n, l - t - 1), x0 = (w - n) / 2, x1 = (w + n) / 2;
            p = {{x0, 0}, {x1, 0}, {x1, a}, {w, a}, {w, a + t}, {x1, a + t}, {x1, l}, {x0, l}, {x0, a + t}, {0, a + t}, {0, a}, {x0, a}};
            break;
        }
        case 4:
            for (int i = 0, n = int(at(kSides)); i < n; ++i) { const double a = 2 * PI * (i + .5) / n; p.push_back({w / 2 * (1 - std::sin(a)), l / 2 * (1 - std::cos(a))}); }
            break;
        default: p = {{0, 0}, {w, 0}, {w, l}, {0, l}};
        }
        return p;
    }
};

// The absorption of a surface: twelve bars, drawn with the mouse, and a menu of materials.
class MaterialView final : public Graph {
public:
    MaterialView(const IRECT &r, FaustVibeReverb &p, int surface, const char *name, const char *format) : Graph(r, p), surface(surface), name(name), ids(twelve(format)), freqs(twelve("Band %2d freq")) {}
    void Draw(IGraphics &g) override {
        using namespace view;
        frame(g);
        g.DrawText(label(15, text, EAlign::Near), name, mRECT.GetFromTop(34).GetHPadded(-14));
        const IRECT box = menuArea();
        g.FillRoundRect(paper, box, 4); g.DrawRoundRect(line, box, 4);
        const int m = material();
        g.DrawText(label(12.5f, text, EAlign::Near), m < 0 ? "Custom" : presets::materials[m].name, box.GetHPadded(-8));
        g.FillTriangle(soft, box.R - 15, box.MH() - 2, box.R - 7, box.MH() - 2, box.R - 11, box.MH() + 3);
        const IRECT r = bars();
        for (int k = 0; k <= 4; ++k) {
            const float y = r.B - r.H() * float(k) / 4;
            g.DrawLine(line, r.L, y, r.R, y);
            g.DrawText(label(11, soft, EAlign::Far), std::to_string(25 * k).c_str(), {r.L - 32, y - 7, r.L - 5, y + 7});
        }
        for (int b = 0; b < 12; ++b) {
            const float w = r.W() / 12, x = r.L + b * w, f = float(get(freqs[std::size_t(b)]));
            g.FillRect(accent.WithOpacity(b == hot ? 1.f : .75f), {x + 2, r.B - r.H() * float(get(ids[std::size_t(b)])), x + w - 2, r.B});
            char t[16];
            std::snprintf(t, sizeof t, f >= 1000 ? "%.3gk" : "%.0f", f >= 1000 ? f / 1000 : f);
            g.DrawText(label(9.5f), t, {x - 4, r.B + 3, x + w + 4, r.B + 16});
        }
        g.DrawText(label(11.5f), hot < 0 ? "Absorption (%) by frequency (Hz)" : ("Absorption: " + shown(100 * get(ids[std::size_t(hot)]), "%")).c_str(), mRECT.GetFromBottom(26));
    }
    void OnMouseDown(float x, float y, const IMouseMod &) override {
        if (menuArea().Contains(x, y)) {
            menu.Clear();
            const int m = material();
            for (int i = 0; i < int(std::size(presets::materials)); ++i) menu.AddItem(presets::materials[i].name, -1, i == m ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
            GetUI()->CreatePopupMenu(*this, menu, menuArea());
        } else paint(x, y);
    }
    void OnMouseDrag(float x, float y, float, float, const IMouseMod &) override { if (hot >= 0) paint(x, y); }
    void OnMouseUp(float, float, const IMouseMod &) override { hot = -1; SetDirty(false); }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override {
        if (selected && selected->GetChosenItemIdx() >= 0) plug.chooseMaterial(surface, selected->GetChosenItemIdx());
    }

protected:
    double signature() const override { return mix(freqs, mix(ids, 0)); }

private:
    int surface, hot = -1;
    const char *name;
    std::array<int, 12> ids, freqs;
    IPopupMenu menu;
    IRECT menuArea() const { return {mRECT.L + 14, mRECT.T + 36, mRECT.R - 14, mRECT.T + 64}; }
    IRECT bars() const { return {mRECT.L + 42, mRECT.T + 84, mRECT.R - 14, mRECT.B - 48}; }
    void paint(float x, float y) {
        const IRECT r = bars();
        if (!r.GetPadded(8).Contains(x, y) && hot < 0) return;
        hot = std::clamp(int((x - r.L) / r.W() * 12), 0, 11);
        plug.change(ids[std::size_t(hot)], std::clamp((r.B - y) / r.H(), 0.f, 1.f));
    }
    int material() const {
        for (int m = 0; m < int(std::size(presets::materials)); ++m) {
            bool same = true;
            for (int b = 0; b < 12 && same; ++b) {
                const double x = std::clamp(std::log2(get(freqs[std::size_t(b)]) / 125), 0., 5.);
                const int k = std::min(4, int(x));
                const double *a = presets::materials[m].alpha;
                same = std::abs(a[k] + (x - k) * (a[k + 1] - a[k]) - get(ids[std::size_t(b)])) < .005;
            }
            if (same) return m;
        }
        return -1;
    }
};

// The reverberation time that the program has reached in each band. Its points are dragged: across, their frequency; up and down,
// the time asked in manual mode, the trim of the room's in hybrid mode.
class DecayView final : public Graph {
public:
    DecayView(const IRECT &r, FaustVibeReverb &p) : Graph(r, p), freqs(twelve("Band %2d freq")), times(twelve("Band %2d RT60")), trims(twelve("Band %2d trim")), mode(FaustVibeReverb::find("Decay mode")) {}
    void Draw(IGraphics &g) override {
        using namespace view;
        frame(g);
        const IRECT r = area();
        frequencies(g, r, lo, hi);
        for (const double t : {.1, .2, .5, 1., 2., 5., 10., 20.}) {
            const float y = Y(t);
            g.DrawLine(line.WithOpacity(.6f), r.L, y, r.R, y);
            g.DrawText(label(11, soft, EAlign::Far), t < 1 ? shown(t).substr(0, 3).c_str() : std::to_string(int(t)).c_str(), {r.L - 34, y - 7, r.L - 6, y + 7});
        }
        for (int b = 0; b < 12; ++b) {
            const float x = across(r, get(freqs[std::size_t(b)]), lo, hi), y = Y(time(b));
            b ? g.PathLineTo(x, y) : g.PathMoveTo(x, y);
        }
        g.PathStroke(accent, 2);
        for (int b = 0; b < 12; ++b) {
            const float x = across(r, get(freqs[std::size_t(b)]), lo, hi), y = Y(time(b));
            g.FillCircle(b == held ? warm : panel, x, y, 5);
            g.DrawCircle(accent, x, y, 5, nullptr, 1.5f);
        }
        static const char *help[] = {"Physical: from the room, its materials and the air", "Manual: drag the points", "Hybrid: the time of the room, trimmed by dragging the points"};
        const std::string left = held < 0 ? help[std::clamp(int(get(mode)), 0, 2)] : shown(get(freqs[std::size_t(held)]), "Hz") + ", " + shown(time(held), "s");
        g.DrawText(label(13, text, EAlign::Near), "Reverberation time (s) by frequency (Hz)", mRECT.GetFromTop(30).GetHPadded(-14));
        g.DrawText(label(12, soft, EAlign::Near), left.c_str(), mRECT.GetFromBottom(24).GetHPadded(-14));
    }
    void OnMouseDown(float x, float y, const IMouseMod &) override {
        held = -1;
        double nearest = 16;
        for (int b = 0; b < 12; ++b) {
            const double d = std::hypot(x - across(area(), get(freqs[std::size_t(b)]), lo, hi), y - Y(time(b)));
            if (d < nearest) { nearest = d; held = b; }
        }
        if (held >= 0) { grab = y - Y(time(held)); start = time(held); startTrim = get(trims[std::size_t(held)]); }
        SetDirty(false);
    }
    void OnMouseDrag(float x, float y, float, float, const IMouseMod &) override {
        if (held < 0) return;
        const std::size_t b = std::size_t(held);
        plug.change(freqs[b], std::round(frequency(area(), x, lo, hi)));
        const double t = T(y - grab);
        if (get(mode) == 1) plug.change(times[b], t);
        if (get(mode) == 2) plug.change(trims[b], startTrim * t / std::max(.01, start));
    }
    void OnMouseUp(float, float, const IMouseMod &) override { held = -1; SetDirty(false); }

protected:
    double signature() const override {
        double s = mix(trims, mix(times, mix(freqs, get(mode))));
        for (const auto &d : plug.decay) s = s * 1.000123 + d;
        return s;
    }

private:
    static constexpr double lo = 30, hi = 16000, shortest = .1, longest = 30;
    std::array<int, 12> freqs, times, trims;
    int mode, held = -1;
    float grab = 0;
    double start = 1, startTrim = 1;
    IRECT area() const { return {mRECT.L + 46, mRECT.T + 34, mRECT.R - 16, mRECT.B - 46}; }
    float Y(double t) const { const IRECT r = area(); return r.B - r.H() * std::clamp(view::logPosition(std::max(t, .01), shortest, longest), 0.f, 1.f); }
    double T(float y) const { const IRECT r = area(); return shortest * std::pow(longest / shortest, std::clamp((r.B - y) / r.H(), 0.f, 1.f)); }
    double time(int b) const { return plug.decay[b].load(); }
};

// An equalizer: a double click adds a band or removes it, a drag moves it, the wheel changes its Q, a right click its type.
class EqView final : public Graph {
public:
    EqView(const IRECT &r, FaustVibeReverb &p, const char *title, const char *prefix) : Graph(r, p), title(title) {
        const char *fields[] = {"On", "Type", "Freq", "Gain", "Q", "Slope"};
        for (int b = 0; b < 12; ++b) for (int k = 0; k < 6; ++k) ids[std::size_t(6 * b + k)] = FaustVibeReverb::find(prefix + rooms::numbered(" EQ %2d ", b + 1) + fields[k]);
    }
    void Draw(IGraphics &g) override {
        using namespace view;
        frame(g);
        const IRECT r = area();
        frequencies(g, r, lo, hi);
        for (int d = -24; d <= 24; d += 6) {
            const float y = Y(d);
            g.DrawLine(d ? line.WithOpacity(.6f) : line, r.L, y, r.R, y);
            if (d % 12 == 0) g.DrawText(label(11, soft, EAlign::Far), std::to_string(d).c_str(), {r.L - 30, y - 7, r.L - 5, y + 7});
        }
        std::array<EqBand, 12> bands;
        for (int b = 0; b < 12; ++b) bands[std::size_t(b)] = band(b);
        const double rate = plug.GetSampleRate() > 0 ? plug.GetSampleRate() : 48000;
        for (int i = 0; i <= 160; ++i) {
            const float x = r.L + r.W() * float(i) / 160;
            double sum = 0;
            for (const auto &b : bands) sum += eqDecibels(b, frequency(r, x, lo, hi), rate);
            const float y = Y(std::clamp(sum, -27., 27.));
            i ? g.PathLineTo(x, y) : g.PathMoveTo(x, y);
        }
        g.PathStroke(accent, 2);
        for (int b = 0; b < 12; ++b)
            if (bands[std::size_t(b)].on) {
                const auto [x, y] = point(b);
                g.FillCircle(b == chosen ? warm : accent, x, y, 8);
                g.DrawText(label(10.5f, panel), std::to_string(b + 1).c_str(), {x - 8, y - 8, x + 8, y + 8});
            }
        g.DrawText(label(15, text, EAlign::Near), title, mRECT.GetFromTop(32).GetHPadded(-14));
        std::string info = "Double click: add or remove a band. Wheel: Q. Right click: type";
        if (chosen >= 0 && bands[std::size_t(chosen)].on) {
            const EqBand e = bands[std::size_t(chosen)];
            info = std::string(plug.GetParam(ids[std::size_t(6 * chosen + 1)])->GetDisplayText(e.kind)) + ", " + shown(e.freq, "Hz");
            if (e.kind < 3 || e.kind == 7) info += ", " + shown(e.gain, "dB");
            if ((e.kind == 3 || e.kind == 4) && e.slope) info += std::string(", ") + plug.GetParam(ids[std::size_t(6 * chosen + 5)])->GetDisplayText(e.slope);
            else info += ", Q " + shown(e.q);
        }
        g.DrawText(label(12, soft, EAlign::Near), info.c_str(), mRECT.GetFromBottom(24).GetHPadded(-14));
    }
    void OnMouseDown(float x, float y, const IMouseMod &mod) override {
        chosen = nearest(x, y);
        dragged = chosen >= 0 && !mod.R;
        if (chosen >= 0 && mod.R) {
            menu.Clear();
            const EqBand e = band(chosen);
            for (int k = 0; k < 8; ++k) menu.AddItem(plug.GetParam(ids[std::size_t(6 * chosen + 1)])->GetDisplayText(k), -1, k == e.kind ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
            menu.AddSeparator();
            for (int k = 0; k < 4; ++k) menu.AddItem(plug.GetParam(ids[std::size_t(6 * chosen + 5)])->GetDisplayText(k), -1, k == e.slope ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
            GetUI()->CreatePopupMenu(*this, menu, x, y);
        }
        SetDirty(false);
    }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override {
        const int i = selected ? selected->GetChosenItemIdx() : -1;
        if (i < 0 || chosen < 0) return;
        if (i < 8) set(chosen, 1, i); else if (i > 8) set(chosen, 5, i - 9);
    }
    void OnMouseDblClick(float x, float y, const IMouseMod &) override {
        const int there = nearest(x, y);
        if (there >= 0) { set(there, 0, 0); chosen = -1; return; }
        for (int b = 0; b < 12; ++b)
            if (!band(b).on) { set(b, 1, 0); set(b, 2, frequency(area(), x, lo, hi)); set(b, 3, D(y)); set(b, 4, .71); set(b, 0, 1); chosen = b; return; }
    }
    void OnMouseDrag(float x, float y, float, float, const IMouseMod &) override {
        if (!dragged || chosen < 0) return;
        set(chosen, 2, frequency(area(), x, lo, hi));
        const int kind = band(chosen).kind;
        if (kind < 3 || kind == 7) set(chosen, 3, D(y));
    }
    void OnMouseUp(float, float, const IMouseMod &) override { dragged = false; }
    void OnMouseWheel(float x, float y, const IMouseMod &, float d) override {
        const int there = nearest(x, y);
        if (there < 0) return;
        chosen = there;
        set(there, 4, std::clamp(band(there).q * std::pow(1.12, double(d)), .1, 18.));
    }

protected:
    double signature() const override { return mix(ids, chosen); }

private:
    static constexpr double lo = 20, hi = 20000;
    const char *title;
    std::array<int, 72> ids{};
    int chosen = -1;
    bool dragged = false;
    IPopupMenu menu;
    void set(int b, int field, double v) { plug.change(ids[std::size_t(6 * b + field)], v); }
    EqBand band(int b) const {
        const auto f = [&](int k) { return get(ids[std::size_t(6 * b + k)]); };
        return {f(0) > .5, int(f(1)), f(2), f(3), f(4), int(f(5))};
    }
    IRECT area() const { return {mRECT.L + 38, mRECT.T + 36, mRECT.R - 14, mRECT.B - 46}; }
    float Y(double d) const { const IRECT r = area(); return r.MH() - float(d / 27) * r.H() / 2; }
    double D(float y) const { const IRECT r = area(); return std::clamp(double(r.MH() - y) / (r.H() / 2) * 27, -24., 24.); }
    std::pair<float, float> point(int b) const {
        const EqBand e = band(b);
        return {across(area(), std::max(e.freq, lo), lo, hi), Y(e.kind < 3 || e.kind == 7 ? e.gain : 0)};
    }
    int nearest(float x, float y) const {
        int found = -1;
        double least = 14;
        for (int b = 0; b < 12; ++b) if (band(b).on) { const auto [px, py] = point(b); const double d = std::hypot(x - px, y - py); if (d < least) { least = d; found = b; } }
        return found;
    }
};

// The name, the version, the presets, the level of each output, and the tabs.
class HeaderView final : public IControl {
public:
    static constexpr const char *tabs[] = {"Room", "Materials", "Microphones", "Late field", "Equalizers"};
    HeaderView(const IRECT &r, FaustVibeReverb &p) : IControl(r), plug(p) { mDblAsSingleClick = true; }
    bool IsDirty() override { return true; } // the meters
    void Draw(IGraphics &g) override {
        using namespace view;
        g.FillRect(paper, mRECT);
        g.DrawText(label(21, accent, EAlign::Near), "Faust VibeReverb", {margin, 8, 200, 44});
        g.DrawText(label(12.5f, soft, EAlign::Near), "version " PLUG_VERSION_STR, {178, 14, 280, 44});
        const IRECT box = presetArea();
        g.FillRoundRect(panel, box, 4); g.DrawRoundRect(line, box, 4);
        g.DrawText(label(13, text, EAlign::Near), plug.preset.empty() ? "Presets" : plug.preset.c_str(), box.GetHPadded(-10));
        g.FillTriangle(soft, box.R - 16, box.MH() - 2, box.R - 8, box.MH() - 2, box.R - 12, box.MH() + 3);
        const int n = plug.outputs;
        for (int o = 0; o < n; ++o) {
            const float seen = plug.peaks[o].exchange(0);
            level[o] = std::max(seen, level[o] * .88f);
            const float db = 20 * std::log10(std::max(level[o], 1e-4f)), h = 34.f / n, y = 9 + o * h, w = 110, gap = n > 8 ? .3f : 1.5f;
            const float x = mRECT.R - margin - w;
            g.FillRect(line, {x, y, x + w, y + h - gap});
            g.FillRect(db > 0 ? IColor(255, 170, 50, 45) : accent, {x, y, x + w * std::clamp((db + 60) / 66, 0.f, 1.f), y + h - gap});
        }
        for (int t = 0; t < 5; ++t) {
            const IRECT r = tab(t);
            g.FillRoundRect(t == shownTab ? accent : panel, r, 4);
            if (t != shownTab) g.DrawRoundRect(line, r, 4);
            g.DrawText(label(13.5f, t == shownTab ? panel : text), tabs[t], r);
        }
    }
    void OnMouseDown(float x, float y, const IMouseMod &) override {
        for (int t = 0; t < 5; ++t) if (tab(t).Contains(x, y)) show(t);
        if (!presetArea().Contains(x, y)) return;
        menu.Clear();
        for (int i = 0; i < count(); ++i) menu.AddItem(FaustVibeReverb::presetName(i).c_str(), -1, plug.preset == FaustVibeReverb::presetName(i) ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
        GetUI()->CreatePopupMenu(*this, menu, presetArea());
    }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override { if (selected && selected->GetChosenItemIdx() >= 0) plug.choosePreset(selected->GetChosenItemIdx()); }
    void show(int t) {
        shownTab = t;
        for (int k = 0; k < 5; ++k) GetUI()->ForControlInGroup(tabs[k], [&](IControl *c) { c->Hide(k != t); });
        GetUI()->SetAllControlsDirty();
    }

private:
    FaustVibeReverb &plug;
    IPopupMenu menu;
    int shownTab = 0;
    float level[kMaxOutputs]{};
    static int count() { return int(presets::spaces.size() * std::size(presets::tones)); }
    static IRECT presetArea() { return {300, 11, 520, 41}; }
    static IRECT tab(int t) { return {view::margin + t * 118.f, view::tabsTop + 4, view::margin + t * 118.f + 112, view::tabsTop + 32}; }
};

class Panel final : public IControl {
public:
    Panel(const IRECT &r, const char *title) : IControl(r), title(title) { mIgnoreMouse = true; }
    void Draw(IGraphics &g) override {
        g.FillRoundRect(view::panel, mRECT, 6);
        g.DrawRoundRect(view::line, mRECT, 6);
        if (*title) g.DrawText(view::label(15, view::text, EAlign::Near), title, mRECT.GetFromTop(36).GetHPadded(-14));
    }

private:
    const char *title;
};

inline void layoutView(IGraphics &g, FaustVibeReverb &plug) {
    using namespace view;
    g.LoadFont("Roboto-Regular", ROBOTO_FN);
    g.AttachCornerResizer(EUIResizerMode::Scale, false);
    g.AttachPanelBackground(paper);
    g.EnableMouseOver(true);
    auto *header = new HeaderView({0, 0, PLUG_WIDTH, paneTop - 4}, plug);
    g.AttachControl(header);
    const auto id = [](const char *name) { return FaustVibeReverb::find(name); };
    const auto cell = [](float left, float top, int column, int row, int columns = 1) {
        return IRECT(left + column * cellW, top + row * cellH, left + (column + columns) * cellW, top + row * cellH + 80);
    };
    const auto knob = [&](const IRECT &r, const char *param, const char *name, const char *group = "") { g.AttachControl(new Knob(r, id(param), name), kNoTag, group); };
    const auto toggle = [&](const IRECT &r, const char *param, const char *name, const char *group = "") { g.AttachControl(new Switch(r, id(param), name), kNoTag, group); };
    const float right = PLUG_WIDTH - margin;

    g.AttachControl(new Choice({536, -9, 640, 41}, kFormat, ""));
    toggle({644, -7, 704, 60}, "Bypass", "");
    g.AttachControl(new ITextControl({700, 11, 756, 41}, "Bypass", label(13, soft, EAlign::Near)));

    const char *tab = HeaderView::tabs[0];
    g.AttachControl(new PlanView({margin, paneTop, 504, paneBottom}, plug), kNoTag, tab);
    g.AttachControl(new Panel({512, paneTop, right, paneBottom}, ""), kNoTag, tab);
    float x = 516, y = paneTop + 10;
    g.AttachControl(new Choice(cell(x, y, 0, 0, 2), id("Room shape"), "Room shape"), kNoTag, tab);
    const std::pair<const char *, const char *> room[] = {{"Size", "Size"}, {"Room width", "Width"}, {"Room length", "Length"}, {"Room height", "Height"}, {"Nave width", "Nave width"}, {"Transept depth", "Transept"},
        {"Vault rise", "Vault rise"}, {"Rotunda sides", "Rotunda sides"}, {"Polygon corners", "Polygon corners"}, {"Temperature", "Temperature"}, {"Source X", "Source X"}, {"Source Y", "Source Y"},
        {"Source height", "Source height"}, {"Source width", "Source width"}, {"Source angle", "Source angle"}, {"Source directivity", "Directivity"}, {"Listener X", "Listener X"}, {"Listener Y", "Listener Y"},
        {"Listener height", "Listener height"}, {"Listener angle", "Listener angle"}};
    for (int i = 0; i < 20; ++i) knob(cell(x, y, (i + 2) % 6, (i + 2) / 6), room[i].first, room[i].second, tab);
    toggle(cell(x, y, 4, 3), "Mono source", "Mono source", tab);
    knob(cell(x, y, 5, 3), "Humidity", "Humidity", tab);
    g.AttachControl(new ITextControl({x + 10, y + 4 * cellH + 6, right - 10, paneBottom - 8}, "Drag the source (S), the listener (L) and the end of their arrows on the plan. In a polygon, drag the corners.",
        label(12.5f, soft, EAlign::Near)), kNoTag, tab);

    tab = HeaderView::tabs[1];
    const float third = (PLUG_WIDTH - 2 * margin - 16) / 3.f;
    const auto column = [&](int i) { return IRECT(margin + i * (third + 8), paneTop, margin + i * (third + 8) + third, paneBottom); };
    g.AttachControl(new MaterialView(column(0), plug, 0, "Walls", "Walls absorption %2d"), kNoTag, tab);
    g.AttachControl(new MaterialView(column(1), plug, 1, "Ceiling", "Ceiling absorption %2d"), kNoTag, tab);
    g.AttachControl(new MaterialView(column(2), plug, 2, "Floor", "Floor absorption %2d"), kNoTag, tab);

    tab = HeaderView::tabs[2];
    const char *titles[] = {"Stereo", "5.1 and 7.1", "Binaural"};
    for (int i = 0; i < 3; ++i) g.AttachControl(new Panel(column(i), titles[i]), kNoTag, tab);
    const auto grid = [&](int panel, int k) { return cell(column(panel).L + (third - 3 * cellW) / 2, paneTop + 44, k % 3, k / 3); };
    // As in VibeReverb, an array comes with its usual spacing (cm), angle and pattern
    g.AttachControl(new Choice(grid(0, 0).Union(grid(0, 1)), id("Mic array"), "Array", [&plug, id](int array) {
        static const double usual[7][3] = {{60, 0, 1}, {0, 90, .5}, {17, 110, .5}, {30, 90, .5}, {0, 90, 0}, {200, 0, 1}, {0, 0, .5}};
        plug.change(id("Mic spacing"), usual[array][0]); plug.change(id("Mic angle"), usual[array][1]); plug.change(id("Mic pattern"), usual[array][2]);
    }), kNoTag, tab);
    const std::pair<const char *, const char *> mics[] = {{"Mic spacing", "Spacing"}, {"Mic angle", "Angle"}, {"Mic pattern", "Pattern"}, {"Centre mic forward", "Centre forward"}, {"Centre mic level", "Centre level"}};
    for (int i = 0; i < 5; ++i) knob(grid(0, 3 + i), mics[i].first, mics[i].second, tab);
    const std::pair<const char *, const char *> tree[] = {{"Front spacing", "Front spacing"}, {"Front centre forward", "Centre forward"}, {"Side spacing", "Side spacing"}, {"Rear spacing", "Rear spacing"},
        {"Rear distance", "Rear distance"}, {"Rear pattern", "Rear pattern"}, {"Rear angle", "Rear angle"}, {"LFE low-pass", "LFE low-pass"}, {"LFE level", "LFE level"}};
    for (int i = 0; i < 9; ++i) knob(grid(1, i), tree[i].first, tree[i].second, tab);
    toggle(grid(1, 9), "LFE", "LFE", tab);
    knob(grid(2, 0), "Head radius", "Head radius", tab);
    toggle(grid(2, 1), "No torso echo", "No torso", tab);
    toggle(grid(2, 2), "Pinna echoes", "Pinna", tab);
    knob(grid(2, 3), "Pinna size", "Pinna size", tab);
    knob(grid(2, 4), "Pinna amount", "Pinna amount", tab);

    tab = HeaderView::tabs[3];
    g.AttachControl(new DecayView({margin, paneTop, 756, paneBottom}, plug), kNoTag, tab);
    g.AttachControl(new Panel({764, paneTop, right, paneBottom}, ""), kNoTag, tab);
    x = 769; y = paneTop + 10;
    const std::pair<const char *, const char *> choices[] = {{"Decay mode", "Decay mode"}, {"RT60 formula", "Formula"}, {"FDN order", "Network"}, {"Matrix", "Matrix"}};
    for (int i = 0; i < 4; ++i) g.AttachControl(new Choice(IRECT(x + (i % 2) * 126.f, y + (i / 2) * 60.f, x + (i % 2) * 126.f + 122, y + (i / 2) * 60.f + 52), id(choices[i].first), choices[i].second), kNoTag, tab);
    const std::pair<const char *, const char *> net[] = {{"Decay", "Decay"}, {"Diffusion", "Diffusion"}, {"Line diffusion", "Line diffusion"}, {"Mod rate", "Mod rate"}, {"Mod depth", "Mod depth"}, {"Matrix mod", "Matrix mod"}, {"Matrix rate", "Matrix rate"}};
    for (int i = 0; i < 7; ++i) knob(cell(x, y + 128, i % 3, i / 3), net[i].first, net[i].second, tab);

    tab = HeaderView::tabs[4];
    const float middle = PLUG_WIDTH / 2.f;
    g.AttachControl(new EqView({margin, paneTop, middle - 4, paneBottom}, plug, "Dry", "Dry"), kNoTag, tab);
    g.AttachControl(new EqView({middle + 4, paneTop, right, paneBottom}, plug, "Reverb", "Wet"), kNoTag, tab);

    const char *levels[] = {"Input", "Dry", "Wet", "Pre-delay", "Early", "Late", "Diffuse", "Scattering", "Width", "Spatialization", "Output"};
    const float w = 78;
    for (int i = 0; i < 11; ++i) knob({margin + i * w, paneBottom + 10, margin + (i + 1) * w, paneBottom + 90}, levels[i], levels[i]);
    g.AttachControl(new Choice({margin + 11 * w + 4, paneBottom + 6, right, paneBottom + 54}, id("Dry signal"), "Dry signal"));
    toggle({margin + 11 * w + 4, paneBottom + 52, right, paneBottom + 100}, "Direct in wet", "Direct in wet");
    header->show(0);
}
