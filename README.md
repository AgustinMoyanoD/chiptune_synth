# Chiptune Synth

An open-source, lightweight 8-bit style polyphonic chiptune synthesizer written in pure **C11** for the **CLAP** (CLever Audio Plug-in) format, alongside a standalone CLI WAV generator for offline oscillator and synth testing.

---

## Features

- **Oscillator Engine:** Square, Pulse (variable duty cycle), Triangle, Saw, and deterministic Xorshift32 Noise, with toggleable **PolyBLEP anti-aliasing** (`AA:ON/OFF`).
- **16-Voice Polyphony & MIDI:** Velocity sensitivity, **Pitch Bend** (±2 semitones), **Sustain Pedal (CC 64)**, All Sound/Notes Off (CC 120 / CC 123), and sample-accurate CLAP/MIDI event handling.
- **Interactive ADSR Envelope:** Graphical curve editor with draggable nodes and optional **BPM Tempo Sync** (`1/32` to `1/1`) driven by the DAW's transport.
- **Filter & Effects Chain:** Resonant 2-pole State Variable Low-Pass Filter (`Cutoff` & `Resonance`), modulated **Chorus**, feedback **Delay**, and Schroeder **Reverb** — all effects support **BPM Tempo Sync**.
- **Embedded Win32 GUI (`860 × 580`):** Flicker-free 32bpp DIB backbuffer with a lock-free real-time oscilloscope (`OscScopeBuffer`) and zero external GUI library dependencies.
- **Data-Driven Presets (`.chp`) & State:** Human-readable `key=value` preset files, dedicated preset bar (previous/next, dropdown, folder refresh, and `+` save with duplicate protection), 5 factory presets, and full `CLAP_EXT_STATE` DAW project recall.

---

## Project Architecture

```text
chiptune-synth/
│
├── src/
│   ├── clap_plugin.c       # CLAP entry, factory, audio/note ports, params, state, process
│   ├── gui_win32.c         # CLAP_EXT_GUI Win32 embedded window & 60 FPS DIB backbuffer
│   ├── preset_view.c       # Dedicated preset bar, dropdown & inline preset creator
│   ├── oscillator_view.c   # Live lock-free oscilloscope & waveform/duty/master controls
│   ├── envelope_view.c     # Interactive ADSR curve & BPM Tempo Sync controls
│   ├── effect_view.c       # Filter, Chorus, Delay & Reverb cards (toggles & sliders)
│   ├── preset.c            # .chp text parser/serializer & PresetBank folder scanner
│   ├── synth.c             # 16-voice polyphonic manager, SVF filter, mixer & master volume
│   ├── effects.c           # Chorus, Delay & Schroeder Reverb with BPM Tempo Sync
│   ├── voice.c             # Single voice (Oscillator + Envelope + MIDI pitch/sustain)
│   ├── envelope.c          # ADSR envelope generator with optional BPM Tempo Sync
│   ├── oscillator.c        # Phase-accumulating waveforms + PolyBLEP anti-aliasing
│   ├── midi.c              # CLAP Note & raw MIDI 1.0 decoder
│   └── main.c              # Standalone CLI tool for exporting 16-bit mono PCM WAV files
│
├── include/                # Public headers for all DSP, GUI, preset & MIDI modules
├── presets/                # Factory .chp presets
├── external/clap/          # Official CLAP C headers (MIT)
├── CMakeLists.txt          # CMake C11 build configuration
└── README.md
```

---

## Building from Source

### Requirements

- **CMake** (>= 3.10)
- **C11 compiler** (GCC / MinGW-w64, Clang, or MSVC)

### Build with CMake

From the repository root:

```bash
cmake -S . -B build
cmake --build build
```

This produces:
- `build/chiptune_synth.clap` — The CLAP instrument plugin (Windows 64-bit).
- `build/chiptune_synth.exe` — The standalone CLI WAV test tool.

---

## Installing the CLAP Plugin (Windows)

Copy `build/chiptune_synth.clap` into the standard Windows CLAP folder:

```text
C:\Program Files\Common Files\CLAP\
```

Presets (`.chp`) are read from and saved to:

```text
%APPDATA%\Chiptune Synth\presets\
```

*(Factory presets are also embedded as a fallback if the folder is empty.)*

Then re-scan plugins in your DAW (e.g., **REAPER → Preferences → Plug-ins → CLAP → Re-scan/Info**) and load **Chiptune Synth** on a MIDI track.

---

## Standalone CLI Tool

Run from the repository root (exports 16-bit mono PCM `.wav` files to `output/`):

```powershell
.\build\chiptune_synth.exe
```

Use options `[1]–[5]` to render individual waveforms (`Square`, `Pulse`, `Triangle`, `Saw`, `Noise`) or `[6]` for a polyphonic chord progression demo with configurable ADSR.

![image alt](https://github.com/AgustinMoyanoD/chiptune_synth/blob/ce4734628a00333e6d1847ac332e1be46e78b40b/ejemplo.png)
