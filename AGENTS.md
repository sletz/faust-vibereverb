# Agent instructions for faust-vibereverb

The Faust port of [VibeReverb](https://github.com/pemaceelectro-cmd/VibeReverb), at the commit of
`reference/UPSTREAM_COMMIT`. `README.md` describes the port, its validation and its known differences.

- `dsp/roomreverb.lib` is the DSP, a documented library; `dsp/roomtables.lib` its tables, generated (`make tables`).
  faust-sdn and faust-vibestrings copy both (`make update-libs` there): a correction of the room is made here. `extraOf`,
  `scatteredField`, and the last 27 values of `room` are for faust-sdn.
  `dsp/vibereverb.dsp` is the whole program; the surround and binaural ones are the same with another `FORMAT`.
- `plugin/` and `web/app.js` find the controls by their **labels**: a label that changes breaks both, and saved sessions.
- `make help` lists the commands. `web/wasm/` and `web/presets.js` are generated and committed: GitHub Pages serves them
  from `main`. `generated/`, `build/` and `plugin/resources/` never are.

## Rules

1. **The C++ of VibeReverb is the reference.** A change of `dsp/` runs `make check`, `make check-robust`, `make web` and
   `make parity`. Bounds are not loosened to pass; a deliberate departure goes into the *Known differences* of the README.
2. **Double precision**, compiled with `--timeout 0`.
3. **The design is gated by `ondemand`**: what is used only inside a block sinks into it, what two blocks read is computed at
   every sample. Read the generated loop after a change. `enable` does not gate. A table used inside a block is copied:
   pass its value as an input.
4. **Speed is measured**, against the version before. `make web` needs `-imcbs`: without it `wasm-opt` leaves the small
   functions of these large programs as calls, and the binaural one takes twice the time.
5. **The Faust libraries first.** A block that exists in them is called, not written again. One written here has its
   reason next to it: a result the libraries do not give, or a cost, measured.
6. **Patents**: a new method gets a look at `docs/PATENTS.md` of the original first; see `NOTICE`. The outputs of the
   network are read before its matrix, whose columns have fixed signs: keep it so.
7. The version is that of `scripts/version.py`; `CHANGELOG.md` has a section for it. A tag `vX.Y.Z` makes
   GitHub build and publish the release (`.github/workflows/plugins.yml`).
