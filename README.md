# Faust VibeReverb

A reverb computed from a room, as a Faust library, a plugin and a web page. Draw the plan, choose the materials, place the
source and the microphones: the reflections, the decay and the stereo image follow. No impulse response is recorded.

This is the Faust port of [VibeReverb](https://github.com/pemaceelectro-cmd/VibeReverb) 1.6.0 by Pemace Electro (C++,
GPL-3.0). All the signal processing is Faust, the design of the filters included.

**[Try it in the browser](https://sletz.github.io/faust-vibereverb/)** ·
**[Download the plugin](https://github.com/sletz/faust-vibereverb/releases/latest)** ·
**[Documentation of the library, with its diagrams](docs/roomreverb.md)**

![The plugin: the plan of a basilica, its source and its listener](docs/images/plugin.jpg)

*The plugin (iPlug2), with the plan of a basilica.*

![The web page: the decay of a cathedral in twelve bands](docs/images/web.jpg)

*The web page: the same programs compiled to WebAssembly.*

## What is in it

| | |
| --- | --- |
| [`dsp/roomreverb.lib`](dsp/roomreverb.lib) | the library, prefix `rr`: the reverb, its acoustics, its matrices, an equalizer, a fold-down |
| `dsp/vibereverb.dsp` | the whole program in stereo; `vibereverb_surround.dsp` (5.1 and 7.1) and `vibereverb_binaural.dsp` are the same with another format |
| `dsp/demo.dsp` | the dry sounds of the web page: a drum, a marimba, a voice, a click |
| [`presets/spaces.json`](presets/spaces.json) | the ten spaces of VibeReverb, each in three tones |
| [`plugin/`](plugin) | the iPlug2 plugin: standalone, VST3, CLAP, Audio Unit |
| [`web/`](web) | the page and its AudioWorklet |

The first reflections are image sources up to the second order, in a shoebox or in a plan of up to 16 walls that can hide
them, filtered by the materials and the air. Sparse echoes carry what the walls scatter. The late field is a feedback delay
network of 4 to 32 lines, whose filters give in twelve bands the time that the volume, the materials and the air of the
room set. Seven arrays of microphones, a surround tree or the two ears of a head listen.

## The library

```faust
import("stdfaust.lib");
rr = library("roomreverb.lib");

// a stone chapel, whose length is a control
chapel = rr.reverb[
  roomWidth = 9; roomLength = hslider("length[unit:m]", 24, 12, 60, 0.1); roomHeight = 11;
  sourceX = 4.5; sourceY = 4; listenerX = 4.5; listenerY = 12;
  absorption(surface, band) = rr.materialAbsorption(5, chapel.bandFreq(band));
];
process = chapel.dryAndWet : *(dry), *(dry), *(wet), *(wet) :> _, _ with {
  dry = 0.7;
  wet = hslider("wet", 0.5, 0, 1, 0.01) : si.smoo;
};
```

The reverb and the equalizer need [faust-rs](https://github.com/grame-cncm/faust-rs) 0.10: their designs run in `ondemand`,
only while a control moves. Compile them with `-double --timeout 0`; it takes some 20 seconds. The other functions also
compile with the C++ `faust`. Every function is documented in [docs/roomreverb.md](docs/roomreverb.md); `make check-lib`
compiles and runs what the documentation shows.

## The plugin

Install it from the [releases](https://github.com/sletz/faust-vibereverb/releases), for macOS (Apple silicon and
Intel) and Windows. The binaries are **not notarized** by Apple: on macOS, run this on the unpacked folder first.

```sh
xattr -dr com.apple.quarantine "Faust VibeReverb"
```

Then copy the plugins you use into the folders of `~/Library/Audio/Plug-Ins` (`Components`, `VST3`, `CLAP`), or
open the application.

- **Room**: drag the source, the listener, the end of their arrows, and the corners of a polygon.
- **Materials**: 22 materials for the walls, the ceiling and the floor; draw on the bars to change a band.
- **Microphones**: the stereo array, the surround tree, the head.
- **Late field**: the reverberation time by frequency, from the room, by hand, or the one trimmed by the other.
- **Equalizers**: one on the dry sound, one on the reverb. Double click to add or remove a band, wheel for its Q, right click
  for its type.
- **Output format**, next to the presets: stereo, 5.1, 7.1 or binaural. The VST3 and the CLAP have surround outputs; the Audio
  Unit and the application play the surround formats folded down to stereo.

To build it, with `faust-rs`, the headers of `faust`, CMake and a C++20 compiler:

```sh
make iplug2     # iPlug2 and the VST3 and CLAP SDKs, at pinned versions, in build/iPlug2
make plugin     # build/plugin/out/FaustVibeReverb.{app,vst3,clap,component}; installs nothing
```

[The workflow](.github/workflows/plugins.yml) builds the same on GitHub, runs Steinberg's validator and `auval` on
the macOS plugins, and publishes a release for each tag `vX.Y.Z`.

## The web page

`make web-serve` serves it on <http://127.0.0.1:8090/web/>; the compiled programs are in the repository. It plays four
dry sounds, a sound file or the microphone (with headphones) in the room, in stereo or for headphones. The surround formats
need the plugin.

## Checked against the original

`make parity` compiles VibeReverb from its own sources, gives both the same controls and the same sound, and subtracts the
results. Each figure is the level of the worst difference, against that of the original.

| Format | Settings compared | Direct sound | Early reflections | Late field, worst | Late field, median | Mix and equalizers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stereo | 61 | -83 dB | -62 dB | -40 dB | -54 dB | -82 dB |
| 5.1 and 7.1 | 22 | -83 dB | -70 dB | -47 dB | -54 dB | -80 dB |
| Binaural | 23 | -81 dB | -69 dB | -45 dB | -53 dB | -81 dB |

The late field differs the most: its network runs a sound round for seconds, and the original computes it in single precision.
The curves of the equalizers are drawn by formulas apart from the filters: `tests/eq_curve.mjs` finds them within 2e-10 dB.
The WebAssembly programs differ from the C++ of the plugin by less than -230 dB.

Time taken on one core of an Apple M5 at 48 kHz, 16 lines, once the design is at rest:

| | Stereo | 7.1 | Binaural |
| --- | ---: | ---: | ---: |
| Plugin | 7.5 % | 15 % | 8 % |
| Plugin, while a control moves | 12 % | 22 % | 14 % |
| Web page | 16 % | | 27 % |

VibeReverb announces 2.9 %, 5.8 % and 3.9 % for the original, on a machine it does not name.

`make check-robust` runs [faustcheck](https://github.com/grame-cncm/faustcheck) on the whole stereo program and on the
equalizer: controls at their bounds and jumping between them, second `init`, two minutes at 192 kHz, other sample rates,
single against double precision, clicks. `tests/extremes.py` then feeds the whole program white noise with each control at its
two bounds, and with all of them at random bounds.

## Known differences with the original

- **Not ported**: the solo of an equalizer band and the spectrum analyzer, the 3D view of the impulse response with its
  measured decay, undo and A/B comparison, the reflections drawn on the plan.
- **The design** runs in the audio thread, a part per sample, instead of a thread of its own: a control is heard from the next
  frame (8 ms, 11 ms in binaural), faded over another, and costs what the table above says.
- **A change of type or of slope** of an equalizer band fades the band out, then in.
- **The presets** set the same controls, but not the state of the original's sessions, which cannot be opened.
- The interface is new.

## Known limits

- **Twelve bands at opposite extremes can be very loud**, in the original too. The absorption of the walls and the decay times
  become a few filters by least squares, and nothing bounds their gain. When many bands sit at one end of the spectrum, or
  neighbouring bands jump between 0 and 1 of absorption, that gain can pass +100 dB. Moving any one control from the default
  settings to its bounds does not do it. On 240 random settings with every control at a bound, both programs reach comparable
  levels; the port stayed finite where the original twice gave values that are not numbers.
- On such settings the two programs may also differ by more than the table above says.

## Patents

The original's [docs/PATENTS.md](https://github.com/pemaceelectro-cmd/VibeReverb/blob/main/docs/PATENTS.md) records where each
method comes from and the patents its author knows of. It is not legal advice, and it leaves points open: among them, an active
US patent (10,559,295) close to the *Size* control. The port uses the same methods; read that file before you distribute
or sell something made with this code.

## License

GPL-3.0-only, as the original: see [LICENSE](LICENSE), and [NOTICE](NOTICE) for who wrote what. The model of the room,
its methods and its presets are the work of Pemace Electro.
