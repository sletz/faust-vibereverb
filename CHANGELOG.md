# Changes

## 0.5.0

First release: the Faust port of [VibeReverb](https://github.com/pemaceelectro-cmd/VibeReverb) 1.6.0.

- **`roomreverb.lib`**, a documented Faust library: a reverb computed from the plan of a room, its materials, its air and the
  place of the microphones, in stereo, in 5.1 and 7.1, or for headphones.
- **A plugin** (iPlug2) for macOS and Windows: VST3, CLAP, Audio Unit, standalone application; 30 presets.
- **A web page** with the same programs in WebAssembly, in stereo and for headphones.

To know before installing: the macOS plugins are signed ad hoc and not notarized. Run
`xattr -dr com.apple.quarantine "Faust VibeReverb"` on the unpacked folder. Nobody has played the Windows build yet.
