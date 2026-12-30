# OneZeroOne

<img src="assets/onezeroone.png" width="720" alt="OneZeroOne in emu-xy, with PRIO above TYPE between the Sub and Noise faders">

OneZeroOne is an SH-101-inspired synth for the OP-XY. Mix saw, pulse, sub and noise through a four-pole low-pass filter. The panel shows all 16 settings on every page.

## Controls

On M1, press any encoder to switch between pages 1 and 2. Hold Shift to edit the ADSR envelope on page 1 or Mode, Key Track, VCA and Porta on page 2.

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
| --- | --- | --- | --- | --- |
| 1 | Cutoff | Resonance | Filter Env amount | Noise |
| 2 | Width | Pulse | Saw | Sub |
| Shift + 1 | Attack | Decay | Sustain | Release |
| Shift + 2 | Mode | Key Track | VCA | Porta |

### Mode: note priority and sub waveform

On M1 page 2, hold Shift and turn encoder 1. **PRIO** and **TYPE** show the two settings that change together.

| Mode | Which key plays in Mono and Legato | Sub oscillator |
| --- | --- | --- |
| HI | Highest held key | Square, one octave down |
| LO | Lowest held key | Square, one octave down |
| −1 Sqr | Last key pressed | Square, one octave down |
| −2 Sqr | Last key pressed | Square, two octaves down |
| −2 Pls | Last key pressed | Pulse, two octaves down |

Priority affects the whole synth, even with the Sub fader at zero. Release the sounding key and the same rule selects the next held key. PRIO dims for last-note priority. In Poly, all held keys play independently.

### Glide and amplifier

Overlap notes to glide. Detached notes start at their own pitch. Set **Porta** to zero for immediate pitch changes. In Poly, a new voice can glide without retuning the notes you are holding.

**Gate** holds the level until note-off. **Env** gives the amplifier and filter the same ADSR envelope.

## Presets

The engine and **Default** start with a saw wave alone. Filter Env amount and Decay both start at 75%. The VCA follows the envelope. With Sustain at zero, held notes decay to silence. **Sub Bass** restores the previous starting sound.

Default, Sub Bass, PWM Lead and Res Sweep all start on **−1 Sqr**. Load a preset to recall its 80% track volume. PWM Lead uses the M4 LFO to modulate pulse width.

## Compatibility

OneZeroOne uses the **Open-XY 2.1** synth API and targets **OP-XY OS 1.2.1**.
Use the [tested trio SDK](https://github.com/wSzki/open-xy/tree/b47c8b6d6b38cb4312fbce81318e1762b180ef70).
It includes [upstream staging `8fc70965`](https://github.com/etcetc000/open-xy/commit/8fc709659a69fa070da99f3a8e4d2f72a7bad2ad)
plus the fork's [priority and overlap glide support](https://github.com/wSzki/open-xy/blob/b47c8b6d6b38cb4312fbce81318e1762b180ef70/docs/machines/synth.md#automatic-portamento-and-note-priority).
That upstream revision alone does not implement `notePriority: 13` or `autoPortamento: 16`.

Projects from `9220341` keep their control positions and preset values. The `1` in
`definition.json` identifies the saved control format, not the SDK version.
On older projects from before the Noise/Porta swap, check the original step locks
and modulation destinations before saving. Keep the project and its `.oxy` companion together.

## Build and audition

Run these commands from the OneZeroOne repository root. Use Python 3.11+ with
NumPy, Node 22.12+, a C++17 compiler and Clang with WebAssembly support.
Use fresh output directories for each build.

```sh
SDK=../open-xy
git clone --branch trio https://github.com/wSzki/open-xy.git "$SDK"
git -C "$SDK" checkout --detach b47c8b6d6b38cb4312fbce81318e1762b180ef70
PYTHONPATH="$SDK" python -B -m unittest discover -s tests -p 'test_*.py' -v
python "$SDK/sdk.py" test --machine . --cxx clang++ --host-cxx c++
python "$SDK/sdk.py" preview --machine . --out ../onezeroone-preview
python "$SDK/tools/serve_harness.py" --preview ../onezeroone-preview
```

Open [the local preview](http://127.0.0.1:8917/) in Chromium. If the
screen collapses above the controls, zoom out or use a taller window.
Select **Press** to change pages and **Shift** to see the second row.
Compare separate and overlapping notes on the keyboard. The preview plays
one legato voice. Use the built-in synth to check Poly. Stop the server with Ctrl+C.

### Native module

On Apple silicon or Windows x86-64, fetch the SDK's pinned Blackfin tools.
On Linux x86-64, [build the tools](https://github.com/wSzki/open-xy/blob/b47c8b6d6b38cb4312fbce81318e1762b180ef70/docs/build.md#on-linux)
instead of running `toolchain fetch`.

```sh
python "$SDK/sdk.py" toolchain fetch
python "$SDK/sdk.py" compile --machine . --out ../onezeroone-module
```

This compiles a module without stock firmware. It does not install anything.
To build firmware, follow the [SDK build guide](https://github.com/wSzki/open-xy/blob/b47c8b6d6b38cb4312fbce81318e1762b180ef70/docs/build.md)
with your own OS and the previous collection layout. Keep firmware and project files private.

## Compare the sound

Run this in a full checkout with the same `SDK` as above. It compares the
1.33 and 2.1 engines with the same pitch, gate, control and noise inputs.
Each render writes raw Q31 audio. A successful `cmp` prints nothing.

```sh
(
  set -e
  tmp=$(mktemp -d)
  git archive --prefix=ref/ 9220341049a86142c6a0c46540f983c17a2fc432 | tar -xf - -C "$tmp"
  c++ -std=c++17 -O2 -I"$tmp/ref" -I"$SDK/sdk/include" tools/compare_pcm.cpp -o "$tmp/v1"
  c++ -std=c++17 -O2 -DOPXY_SDK_V2 -I. -I"$SDK/sdk/include" tools/compare_pcm.cpp -o "$tmp/v2"
  "$tmp/v1" > "$tmp/v1.pcm"
  "$tmp/v2" > "$tmp/v2.pcm"
  cmp "$tmp/v1.pcm" "$tmp/v2.pcm"
)
```

The host comparison tests the synth, not the SDK's choice of note. For a
playback check in [emu-xy](https://github.com/bagofwaffles/emu-xy), set
Sustain to 100 and select Legato. Choose **HI** before playing. Hold a high
key and add a lower one. The high note should continue until you release it,
then the lower one should sound. Release both keys. Choose **LO** and repeat
with the low key first. Try each phrase with Porta at zero, then above zero.
Detached notes should never slide.

See [the verification log](WORKLOG.md) for the comparison and emulator results.
These checks do not establish hardware timing.

## License

[GPL-3.0-only](LICENSE). The DSP adapts Andrew GG's [S1Vave](https://github.com/AndrewGG88/S1Vave). See [NOTICE](NOTICE) for attribution and the [Open-XY license](LICENSE.Open-XY).
