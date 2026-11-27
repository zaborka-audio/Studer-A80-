# TapeA80

Audio plugin (AU / VST3 / Standalone, JUCE 8 + CMake) modelling a two-track
Studer A80 RC tape machine. The owner has the real machine and wants a hybrid
method: circuit simulation from the service-manual schematics, cross-checked
against measurements of the machine. Roadmap and measurement protocol:
`docs/PLAN.md`. Manual pages and download URLs: `docs/SOURCES.md`.

## Build

```
./build.sh              # everything
./build.sh tape_probe   # one target
INSTALL=1 ./build.sh    # also copy AU/VST3 to ~/Library/Audio/Plug-Ins
```

Use `build.sh`, not bare `cmake`: this machine has only Command Line Tools,
and their stale `usr/include/c++/v1` shadows the SDK's libc++ (`<algorithm>`
not found). The script passes `-stdlib++-isystem` to work around it.

## Layout

- `Source/dsp/` header-only DSP: `Filters.h`, `Hysteresis.h` (Jiles-Atherton), `TapeEngine.h` (whole signal chain, `Settings` struct).
- `Source/PluginProcessor.*` parameters -> `a80::Settings`; `Source/PluginEditor.*` GUI.
- `tools/tape_probe.cpp` offline level/THD/frequency-response report. Run it after any DSP change.
- `tools/gui_snapshot.cpp` renders the editor to PNG: `build/gui_snapshot_artefacts/Release/gui_snapshot build/gui.png`.

## Conventions

- 0 VU = sine peaking at -18 dBFS = the selected calibration fluxivity.
- Values not yet derived from the schematic or measured are marked `PLACEHOLDER`; do not present them as measured.
- Product name avoids the Studer trademark ("TapeA80").
- User communicates in Russian.

## Bigger picture: virtual studio

TapeA80 is one device of a planned teaching "virtual studio" of the 1970s-80s:
students get homework such as tracking to a 4-track machine and mixing down,
patching the devices together as in a real studio. Planned siblings:

- Neve VR channel plugin (dynamics, EQ, channel), modelled on the console in
  the owner's studio. Developed in a separate Claude Code session on another
  computer; it will be pushed to the owner's GitHub. Read that repo for shared
  conventions before designing anything the devices have in common.
- Multitrack Studer (4 / 8 / 16 track) derived from this model. Keep the DSP
  core channel-count agnostic so it can be reused.

Consequences for this project: devices must behave like the originals
(levels, calibration, routing), and reference levels and parameter naming
should match across the studio's plugins.
