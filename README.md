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
| `dsp/vibereverb.dsp` | the whole program in stereo; `vibereverb_surround.dsp` (5.1 and 7.1), `vibereverb_binaural.dsp` and `vibereverb_ambisonics.dsp` are the same with another format |
| `dsp/demo.dsp` | the dry sounds of the web page: a drum, a marimba, a voice, a click |
| `dsp/ambisonics_decoder.dsp` | the Ambisonic decoder of the web page, for headphones, 5.1 and 7.1 |
| [`presets/spaces.json`](presets/spaces.json) | the ten spaces of VibeReverb, each in three tones |
| [`plugin/`](plugin) | the iPlug2 plugin: standalone, VST3, CLAP, Audio Unit |
| [`web/`](web) | the page and its AudioWorklet |

The first reflections are image sources up to the second order, in a shoebox or in a plan of up to 16 walls that can hide
them, filtered by the materials and the air. Sparse echoes carry what the walls scatter. The late field is a feedback delay
network of 4 to 32 lines, whose filters give in twelve bands the time that the volume, the materials and the air of the
room set. Seven arrays of microphones, a surround tree or the two ears of a head listen; or the sound of every direction is kept, in
Ambisonics.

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
- **Output format**, next to the presets: stereo, 5.1, 7.1, binaural or Ambisonics. The VST3 and the CLAP have surround outputs; the
  Audio Unit and the application play the surround formats folded down to stereo.

### Ambisonics

The format that VibeReverb does not have: the channels describe the sound that reaches the listener from every direction, and a
decoder after the plugin makes from them the sound of your loudspeakers, or of headphones. Choose *Ambisonics*, and give the
track the number of channels of the order you want:

| Channels of the track | 4 | 9 | 16 | 25 | 2 |
| --- | :---: | :---: | :---: | :---: | :---: |
| Order | 1 | 2 | 3 | 4 | an XY pair, to listen without a decoder |

- **Convention**: AmbiX (ACN order, SN3D norm), that of the VST3 format and of most decoders.
- **The direct sound and each reflection** are encoded in their direction, height included, by `ho.encoder3D` of the Faust
  libraries. **The late field** comes from everywhere alike: its channels are independent sounds, with the power that a diffuse
  field has in each.
- **The input** is stereo, or mono. When the plugin is bypassed, or with the raw input as dry signal, its two channels are
  placed at 30 degrees on each side of the front.
- The microphones and *Width* have no effect: turn or widen the sound in the decoder, or turn the listener.

To build it, with `faust-rs`, the headers of `faust`, CMake and a C++20 compiler:

```sh
make iplug2     # iPlug2 and the VST3 and CLAP SDKs, at pinned versions, in build/iPlug2
make plugin     # build/plugin/out/FaustVibeReverb.{app,vst3,clap,component}; installs nothing
```

[The workflow](.github/workflows/plugins.yml) builds the same on GitHub, runs Steinberg's validator and `auval` on
the macOS plugins, and publishes a release for each tag `vX.Y.Z`.

## The web page

`make web-serve` serves it on <http://127.0.0.1:8090/web/>; the compiled programs are in the repository. It plays four
dry sounds, a sound file or the microphone (with headphones) in the room, in stereo, in 5.1, in 7.1 or for
headphones. A surround format is loaded and computed only while it is chosen; it needs an audio output of 6 or 8 channels, and is
folded down to stereo without one.

### Ambisonics in the page

The page has its own decoder, so the order 4 can be heard at once. Three more formats:

- **Ambisonics (headphones)**. *Turn your head* turns you in the sound: the room is not computed again. The sound is decoded for 32
  points of a sphere, and the browser plays each through its model of a head.
- **Ambisonics (loudspeakers)**. For 5.1 or 7.1, by the outputs of your interface; with two, an XY pair. Or for **your own
  loudspeakers**, up to 32, from a CSV file.
- **Ambisonics (25 channels, AmbiX)**. The channels as they are, for a decoder after the page. This format appears once the audio has
  started, on an interface of 25 outputs or more.

The CSV file has a line for each loudspeaker, with its position in metres: `X` to the right, `Y` ahead, `Z` above the floor. Give the
height of your ears next to the button. The page never sends the file anywhere. It starts like this:

```csv
output,name,X,Y,Z
1,L,-1.8,3.1,1.2
2,R,1.8,3.1,1.2
3,Top,0,0,3.2
4,SW,-2.4,3.6,0.4
```

- With `A` and `E` in place of `X`, `Y`, `Z`, it gives directions in degrees, seen by the listener: azimuth to the right, elevation up.
- The output is the first column when it has no name, or when it is called `output`; otherwise the lines are the outputs in order.
- A name that starts with `SW`, `SUB` or `LFE` is a subwoofer: it stays silent.
- Semicolons with decimal commas, as spreadsheets write them in French, are read too.
- The loudspeakers must surround you. None is needed below or above: the decoder shares the sound of these directions among the nearest.
- The distances are not corrected: set the levels and the delays of the loudspeakers in your interface or your console.

The decoder of a file is All-Round Ambisonic Decoding (Zotter and Frank), computed by `web/layout.js`, because an irregular dome makes
a direct inversion of the harmonics unstable.

The same decoder can be written as a Faust program, with its gains as constants, for Max, Pure Data or a plugin of its own:

```sh
node scripts/layout_decoder.mjs loudspeakers.csv decoder.dsp 1.24      # the ears at 1.24 m
node scripts/layout_decoder.mjs loudspeakers.csv decoder.dsp 1.24 25   # and an interface of 25 outputs
```

It takes 25 channels (AmbiX), plays on the outputs of the file, and needs only the standard Faust libraries. On a dome with few
loudspeakers near the floor, these get much of the reverberation, because they stand for all that comes from below. A last argument
of 0 (`... 1.24 32 0`) leaves out what comes from below them; compare the two by ear. A name that ends with `.lib` writes the
gains alone, for a library of your own.

## Checked

### Against the original

`make parity` compiles VibeReverb from its own sources, gives both the same controls and the same sound, and subtracts the
results. Each figure is the level of the worst difference, against that of the original.

| Format | Settings compared | Direct sound | Early reflections | Late field, worst | Late field, median | Mix and equalizers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stereo | 62 | -83 dB | -62 dB | -40 dB | -54 dB | -82 dB |
| 5.1 and 7.1 | 22 | -83 dB | -70 dB | -47 dB | -54 dB | -80 dB |
| Binaural | 23 | -81 dB | -69 dB | -45 dB | -53 dB | -81 dB |

The late field differs the most: its network runs a sound round for seconds, and the original computes it in single precision.
The curves of the equalizers are drawn by formulas apart from the filters: `tests/eq_curve.mjs` finds them within 2e-10 dB.
The WebAssembly programs differ from the C++ of the plugin by less than -230 dB.

Time taken on one core of an Apple M5 at 48 kHz, 16 lines, once the design is at rest:

| | Stereo | 7.1 | Binaural | Ambisonics |
| --- | ---: | ---: | ---: | ---: |
| Plugin | 8 % | 20 % | 9 % | 10 % |
| Plugin, while a control moves | 12 % | 31 % | 14 % | 17 % |
| Web page | 17 % | 37 % | 30 % | 37 % |

Ambisonics costs the same at every order: the order 4 is computed, and the channels asked for are kept. An image source has one
delay there, whatever the number of channels, against one for each microphone in the other formats.

VibeReverb announces 2.9 %, 5.8 % and 3.9 % for the original, on a machine it does not name.

`make check-robust` runs [faustcheck](https://github.com/grame-cncm/faustcheck) on the whole stereo program and on the
equalizer: controls at their bounds and jumping between them, second `init`, two minutes at 192 kHz, other sample rates,
single against double precision, clicks. Then `tests/extremes.py` feeds the whole program white noise with each control at its
two bounds and with all of them at random bounds, and the two tests of [Corrected here](#corrected-here) run.

### Ambisonics, against the theory

The original has nothing to compare this format with. `make ambisonics` compares it with the spherical harmonics, computed apart, and
with the stereo format of the port:

| | Settings | Worst difference |
| --- | ---: | ---: |
| Gains of `ambisonicGains`, order 4, against the harmonics | 3 directions | 5 x 10^-16 |
| Gains of the direct sound of a source around the listener | 4 places | 2 x 10^-14 |
| Direct sound and reflections: two cardioids of the order 1 against the XY pair of the stereo format | 4 rooms | -250 dB |
| Late field: power of each degree against that of a diffuse field | 4 rooms | 0.2 dB |
| Late field: highest correlation of two channels among 25 (0: independent) | 4 rooms | 0.08 |

`make web-test` checks the decoders of the page:

| | Worst difference |
| --- | ---: |
| The 32 points of the sphere, the head turned or not, against the harmonics | -313 dB |
| The loudspeakers of a file: what the page plays against its matrix | -141 dB |
| The Faust program of a file against the same matrix | 9 x 10^-17 |
| A dome of 25 loudspeakers: where a sound is heard, from 30 degrees below the ears up | 5.5 degrees |
| A cube of 8 loudspeakers: the same, in every direction | 17 degrees |

Where a sound is heard is computed (the energy vector of Gerzon), not measured with listeners.

## Known differences with the original

- **Not ported**: the solo of an equalizer band and the spectrum analyzer, the 3D view of the impulse response with its
  measured decay, undo and A/B comparison, the reflections drawn on the plan.
- **The design** runs in the audio thread, a part per sample, instead of a thread of its own: a control is heard from the next
  frame (8 ms, 11 ms in binaural), faded over another, and costs what the table above says.
- **A change of type or of slope** of an equalizer band fades the band out, then in.
- **The presets** set the same controls, but not the state of the original's sessions, which cannot be opened.
- **Extreme settings** are tamed: see [Corrected here](#corrected-here).
- The interface is new.

## Corrected here

**A defect of the original is corrected: extreme settings no longer make the sound explode.** On the same 240 random settings,
with every control at a bound and the same noise at the input:

| | VibeReverb 1.6.0 | This port |
| --- | ---: | ---: |
| Settings that give values that are not numbers | 2 | **0** |
| Settings with a peak over 10 000 | 20 | **0** |
| Highest peak | 6 x 10^22 | **2 700** |

**The port stays finite where the original twice gives values that are not numbers, and on every setting tried its sound
dies away once the input stops.** The highest peak left, 2 700, is one where the original gives 3 100: small rooms that ring for
long are loud in both.

**A usual room sounds the same**: on 106 settings of `make parity`, each difference with the original is what it was
before the corrections, to 0.1 dB.

The cause: VibeReverb turns the absorption of the walls and the decay times, given in twelve bands, into a few filters by least
squares. With bands crowded at one end of the spectrum, or neighbours at opposite extremes, those filters could reach gains of
hundreds of dB. **Three corrections**, in `dsp/roomreverb.lib`:

| Where | In VibeReverb 1.6.0 | Here |
| --- | --- | --- |
| Reflections (`ReflectionEq.cpp`) | The gains of the sections are limited to 36 dB after the fit, but not the gain of the whole that was to make up for them. | The gain of the whole stays within 3 dB of the one that suits the limited sections, and the response within 3 dB of the highest level asked. |
| Start of the late field and diffuse field (`DecayColour`, `EarlyDiffuse.cpp`) | The gain of the whole is limited to -60..24 dB, whatever the sections add: where it should be -500 dB, hundreds of dB are left. | The whole response is limited to 24 dB. |
| Loop of the late field (`AttenuationEq.cpp`) | The loop is kept under 0 dB on 192 frequencies. A filter may pass 0 dB between two of them, and the sound then grows without end. | 123 frequencies, the summits between them, and a margin that grows with the gains of the sections. |

Two tests watch over it, on random settings with every control at a bound. `tests/loop_gain.cpp` computes the response of the
32 filters of the loop on 4000 frequencies: **none passes 0 dB** on 1600 settings, at 44.1, 48, 96 and 192 kHz. `tests/stability.cpp`
listens to the reverb on 180 settings in each format: **its level stays sane and it dies away**.

## Patents

The original's [docs/PATENTS.md](https://github.com/pemaceelectro-cmd/VibeReverb/blob/main/docs/PATENTS.md) records where each
method comes from and the patents its author knows of. It is not legal advice, and it leaves points open: among them, an active
US patent (10,559,295) close to the *Size* control. The port uses the same methods; read that file before you distribute
or sell something made with this code.

The Ambisonic format is an addition of the port. The same file names "directional / spatial FDNs coupled to Ambisonics" among the
areas its author left out, because their patents had not been checked. They have not been checked here either. The late field of the port has
no direction: its channels are independent sounds of the same network.

## License

GPL-3.0-only, as the original: see [LICENSE](LICENSE), and [NOTICE](NOTICE) for who wrote what. The model of the room,
its methods and its presets are the work of Pemace Electro.
