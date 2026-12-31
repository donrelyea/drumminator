# Drumminator

Drumminator v1.0.0 is a live-drumming drum machine for Reason Studios on macOS.
It ships as a universal VST3, Audio Unit, and Standalone instrument.

Drum samples provided by DrumGizmo.org

## What it does

- Thirteen categories: the original nine metal and rock genres plus Classic Rock,
  Hard Rock, Standard Metal with double-bass drums, and 1970s-style Solo pieces.
  Each section has eight named presets tagged Space, Mid, or Full so sparse
  beds and busy grooves are easy to tell apart. Original factory patterns stay
  in slots 1–3; slots 4–8 on the original genres are sparser companions.
- Standalone preset changes apply the suggested tempo for that groove. Host
  sessions keep the DAW tempo.
- Peart-inspired fill styles: Peart Cascade, Linear Burst, Double-Kick Ramp,
  Triplet Sweep, and Octoban Run.
- Smart 2-bar and 4-bar build-to-fill, plus Off / Repeat Cue / Transition Cue /
  Auto turnarounds.
- Three kit configs: 4-Tom, Prog 6-Tom, and Maximalist (6 toms + Octoban/Gong).
- Trimmed MuldjordKit factory samples with per-pad hot-swap loading.
- Mixer with Level / Pan / Mute / Solo, numeric dB fader readouts, drummer-audience
  flip, and hot LEDs.
- MAX / MIN focus mode for the Note Lane, Mixer, and FX Rack so one zone can fill
  the window while the others collapse without hiding mute, solo, bypass, or LEDs.
- **OUTS** back-panel legend mapping Main Out and each aux stereo pair.
- Master FX: Drive, Distortion, Punch, Room, 10-band ISO EQ, and an always-on
  brickwall limiter, with dB readouts on the EQ and limiter ceiling.
- DAW-automatable **Master Mute** for Reason control-lane dropouts. The MUTE
  button silences Main Out and every aux jack, including internal pattern playback.
- Optional stereo aux outputs per drum piece (Kick, Snare, Hi-Hat, and the rest)
  for sidechain compressors. Aux jacks default off so Standalone stays stereo,
  and enabling an aux never removes that drum from Main Out.
- Incoming DAW MIDI takes priority over the internal pattern so dragged clips
  play back through Drumminator without double-triggering. A playback-latched
  detector keeps **MIDI IN** solid for the whole DAW pass, including gaps
  between hits and percussion breaks.
- Header **AUTO / MIDI / PAT** source mode (default **AUTO**, saved with the
  plugin and DAW-automatable): **AUTO** follows incoming MIDI and falls back
  to the internal pattern, **MIDI** listens only to DAW MIDI, and **PAT**
  always runs the internal pattern. Master Mute still silences every mode.

## Reason workflow

1. Load Drumminator on an instrument track.
2. Choose genre, section, preset, kit, bars, and turnaround. Space presets leave
   more room for guitars, bass, and vocals; Full presets are denser.
3. Drag **Drag Pattern**, **Drag Loop**, or **Drag Fill** onto Reason's note lane.
   The MIDI file is one Type 1 track on channel 1. Each pad uses the same note
   number Drumminator listens for, with Reason's octave names (middle C = C3):
   kick C1 / 36, snare D1 / 38, closed hat F#1 / 42.
4. Hit Play. Leave Source on **AUTO**, or pick **MIDI** / **PAT**. If the clip
   sends MIDI back into Drumminator, the header shows **MIDI IN** and the
   internal pattern stays suppressed for the rest of that playback pass.
5. Open **OUTS** for the back-panel map of Out 1–2 (Main Mix) and each aux
   stereo pair. Aux jacks run in parallel with Main Mix for sidechain or
   separate mixer channels.

## Build

Needs CMake 3.22+ and a C++17 compiler. JUCE 9.0.6 is fetched at configure time.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

On macOS, CI builds a universal binary:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
```

## Licence

Drumminator is licensed under the GNU Affero General Public License, version 3.
See [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).
