#pragma once
#include "IPlug_include_in_plug_hdr.h"
#include "Rooms.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>

// The parameter 0 is the output format; the others are the controls of the Faust programs, in the order of rooms::parameters().
enum EFormat { kStereo = 0, kFiveOne, kSevenOne, kBinaural, kAmbisonics };
constexpr int kFormat = 0, kFirstControl = 1, kMaxOutputs = 25;

class FaustVibeReverb final : public iplug::Plugin {
public:
    explicit FaustVibeReverb(const iplug::InstanceInfo &info);
    void OnIdle() override;
    void OnParamChange(int index) override;
    bool SerializeState(iplug::IByteChunk &chunk) const override;
    int UnserializeState(const iplug::IByteChunk &chunk, int pos) override;
#if IPLUG_DSP
    void ProcessBlock(iplug::sample **in, iplug::sample **out, int frames) override;
    void OnReset() override;
#endif

    // For the interface
    static int find(const std::string &control) { const int i = rooms::indexOf(control); return i < 0 ? -1 : i + kFirstControl; }
    double value(int index) const { return GetParam(index)->Value(); }
    void change(int index, double value);                                        // as moved by the user
    void choosePreset(int index);                                                // space x tone
    void chooseMaterial(int surface, int material);                              // 0: walls, 1: ceiling, 2: floor
    static std::string presetName(int index);
    std::string preset;                                                          // the last one chosen
    std::atomic<float> decay[12]{}, peaks[kMaxOutputs]{};                        // seconds; amplitudes, taken by the meter
    std::atomic<int> outputs{2};

private:
    void install();
    static int kindOf(int format) { return format == kStereo ? 0 : format == kBinaural ? 2 : format == kAmbisonics ? 3 : 1; }
    // Built by the main thread, adopted by the audio thread between two fades. The mutex guards the three.
    std::mutex exchange;
    std::vector<std::unique_ptr<rooms::Room>> alive;
    std::atomic<rooms::Room *> wanted{nullptr};
    rooms::Room *playing = nullptr;
    int rate = 0;
    double fade = 1, bypassed = 0;
    std::atomic<bool> changed{false}, restart{false};
};
