# Changes

## 0.7.0

- **Ambisonics in the web page**, with its own decoder: for headphones, where you can turn your head; for 5.1 and 7.1; for your own
  loudspeakers, up to 32, from a CSV file of their positions; or as 25 channels, for a decoder of your own.
- **A decoder in Faust for your loudspeakers**: `scripts/layout_decoder.mjs` writes it from the same CSV file, or its gains alone.
- **Audio Unit**: it announces its version to the host. It said 1.0.0 whatever the version. If an older copy stays in another plug-in
  folder, delete it: it announces a higher number.
- The Windows build no longer fails when the VST3 and the CLAP are linked at the same time.
- The plugin sounds the same as in 0.6.0.

## 0.6.0

- **Ambisonics**, a format that VibeReverb does not have: orders 1 to 4, in the AmbiX convention (ACN, SN3D). Choose it in the VST3 or the
  CLAP, and give the track 4, 9, 16 or 25 channels; with 2, it gives an XY pair. The direct sound and each reflection are
  encoded in their direction, height included; the late field comes from everywhere alike. It takes 10 % of a core of an Apple M5.
- **The library** has two more functions, `ambisonicGains` and `ambisonicFold`.
- Stereo, 5.1, 7.1 and binaural sound exactly as in 0.5.0.

The Ambisonic format has been checked against the theory and in a test host, not yet in a workstation with a decoder. The macOS plugins
are signed ad hoc and not notarized. Run `xattr -dr com.apple.quarantine "Faust VibeReverb"` on the unpacked folder. Nobody has played
the Windows build yet.

## 0.5.0

First release: the Faust port of [VibeReverb](https://github.com/pemaceelectro-cmd/VibeReverb) 1.6.0.

- **`roomreverb.lib`**, a documented Faust library: a reverb computed from the plan of a room, its materials, its air and the
  place of the microphones, in stereo, in 5.1 and 7.1, or for headphones.
- **A plugin** (iPlug2) for macOS and Windows: VST3, CLAP, Audio Unit, standalone application; 30 presets.
- **Corrected**: with bands at opposite extremes, the filters of the original could reach gains of hundreds of dB, and its
  late field could grow without end. Their response is now limited; the usual rooms sound the same (README, "Corrected here").
- **A web page** with the same programs in WebAssembly: stereo, 5.1, 7.1 and headphones.

To know before installing: the macOS plugins are signed ad hoc and not notarized. Run
`xattr -dr com.apple.quarantine "Faust VibeReverb"` on the unpacked folder. Nobody has played the Windows build yet.
