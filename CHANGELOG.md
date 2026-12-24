# Changes

## Unreleased

- **Ambisonics**, a format that VibeReverb does not have: orders 1 to 4 (4, 9, 16 or 25 channels, AmbiX), in the VST3 and the CLAP,
  by the number of channels of the track. The library has `ambisonicGains` and `ambisonicFold`.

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
