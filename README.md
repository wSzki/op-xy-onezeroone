# OneZeroOne

**Experimental DSP glide.** Use a fresh project. Sub Type has three choices instead of the former five Mode choices.

OneZeroOne is an SH-101-inspired synth for the OP-XY. Mix saw, pulse, sub and noise through a four-pole low-pass filter. The panel shows all 16 settings on every page.

![OneZeroOne in emu-xy: oscillator mixer, Sub Type, note LED, filter, VCA, Porta and envelope](assets/onezeroone.png)

## Controls

On M1, press any encoder to switch between pages 1 and 2. Hold Shift to edit the ADSR envelope on page 1 or Sub Type, Key Track, VCA and Porta on page 2.

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
| --- | --- | --- | --- | --- |
| 1 | Cutoff | Resonance | Filter Env amount | Noise |
| 2 | Width | Pulse | Saw | Sub |
| Shift + 1 | Attack | Decay | Sustain | Release |
| Shift + 2 | Sub Type | Key Track | VCA | Porta |

Above 50% resonance, the filter receives less oscillator drive so the
resonant tone stands out. At maximum resonance the input is halved and
the output gets a 1.25× boost. The lower half of the knob is unchanged.

Cutoff now moves between the original filter settings. It smooths knob
movement on held notes without delaying a new attack or the filter envelope.
Env Amount and Key Track also smooth live knob changes. Saw, Pulse, Sub
and Noise fade to their new levels over one audio block (about 1.45 ms).
New notes start at the selected levels.

### Sub Type

On M1 page 2, hold Shift and turn encoder 1. Choose a square wave one or two octaves down, or a pulse two octaves down. Stock firmware selects the sounding note. There is no HI/LO override.

### Glide and amplifier

Select **Poly** or **Legato** and turn stock portamento off on Shift + M2. Adjust **Porta** on Shift + M1 page 2. Zero bypasses the glide.

In **Poly**, hold C and play G. C stays put while G slides from C. Release both and the next note starts at pitch, even during a release tail. Notes starting in the same audio block do not glide from one another. Each track is independent, but live and sequenced notes on the same track can glide from each other.

In **Legato**, the synth glides on a pitch jump within one held voice. Abrupt pitch bends can sound like slides because the synth receives pitch, not the source of a pitch change. Stock **Mono** retriggers are not a substitute for Legato.

**Gate** holds the level until note-off. **Env** gives the amplifier and filter the same ADSR envelope.

## Presets

The engine and **Default** start with a saw wave alone. Filter Env amount and Decay both start at 75%. The VCA follows the envelope. With Sustain at zero, held notes decay to silence. **Sub Bass** restores the previous starting sound.

Default, Sub Bass, PWM Lead and Res Sweep all start on **−1 Sqr**. Load a preset to recall its 80% track volume. PWM Lead uses the M4 LFO to modulate pulse width.

## Compatibility

OneZeroOne uses the **Open-XY 2.0** synth API and targets **OP-XY OS 1.2.1**.
Use [upstream staging `9e0e340e`](https://github.com/etcetc000/open-xy/tree/9e0e340e488c3da9283ecd48598eb2064d7ba749) without SDK changes.
The three sub waveforms now use indices 0–2 instead of 2–4. Do not overwrite projects from the five-choice version.

## Build and audition

Run these commands from the OneZeroOne repository root. Use Python 3.11+ with
NumPy, Node 22.12+, a C++17 compiler and Clang with WebAssembly support.
Use fresh output directories for each build.

```sh
SDK=../open-xy
git clone --branch staging https://github.com/etcetc000/open-xy.git "$SDK"
git -C "$SDK" checkout --detach 9e0e340e488c3da9283ecd48598eb2064d7ba749
PYTHONPATH="$SDK" python -B -m unittest discover -s tests -p 'test_*.py' -v
python "$SDK/sdk.py" test --machine . --cxx clang++ --host-cxx c++
python "$SDK/sdk.py" preview --machine . --out ../onezeroone-preview
python "$SDK/tools/serve_harness.py" --preview ../onezeroone-preview
```

Open [the local preview](http://127.0.0.1:8917/) in Chromium. If the
screen collapses above the controls, zoom out or use a taller window.
Select **Press** to change pages and **Shift** to see the second row.
Check Poly, Legato, pitch bends and step playback in emu-xy. The browser does not reproduce stock voice allocation. Stop the server with Ctrl+C.

### Native module

On Apple silicon or Windows x86-64, fetch the SDK's pinned Blackfin tools.
On Linux x86-64, [build the tools](https://github.com/etcetc000/open-xy/blob/9e0e340e488c3da9283ecd48598eb2064d7ba749/docs/build.md#on-linux)
instead of running `toolchain fetch`.

```sh
python "$SDK/sdk.py" toolchain fetch
python "$SDK/sdk.py" compile --machine . --out ../onezeroone-module
```

This compiles a module without stock firmware. It does not install anything.
To build firmware, follow the [SDK build guide](https://github.com/etcetc000/open-xy/blob/9e0e340e488c3da9283ecd48598eb2064d7ba749/docs/build.md)
with your own OS and the previous collection layout. Keep firmware and project files private.

## Compare the sound

Run this in a full checkout with the same `SDK` as above. It compares the
1.33 and 2.0 engines with glide bypassed and the same sub waveform, pitch, gate and noise inputs.
The comparison uses the centres of the original cutoff steps and resonance
below 50%. Interpolated cutoff and high-resonance drive are not parity cases.
Each render writes raw Q31 audio. A successful `cmp` prints nothing.

```sh
(
  set -e
  tmp=$(mktemp -d)
  git archive --prefix=ref/ 9220341049a86142c6a0c46540f983c17a2fc432 | tar -xf - -C "$tmp"
  c++ -std=c++17 -O2 -I"$tmp/ref" -I"$SDK/sdk/include" tools/compare_pcm.cpp -o "$tmp/v1"
  c++ -std=c++17 -O2 -I. -I"$SDK/sdk/include" tools/compare_pcm.cpp -o "$tmp/v2"
  "$tmp/v1" > "$tmp/v1.pcm"
  "$tmp/v2" > "$tmp/v2.pcm"
  cmp "$tmp/v1.pcm" "$tmp/v2.pcm"
)
```

In [emu-xy](https://github.com/bagofwaffles/emu-xy), set Sustain to 100 and select Legato. Hold C, press G, then release G while holding C. Compare with a separated C and G, including a short gap during the release tail. Repeat with Porta at zero and then at 25%. Try the same intervals on overlapping and separated sequencer steps.
These checks do not establish hardware timing.

## License

[GPL-3.0-only](LICENSE). The DSP adapts Andrew GG's [S1Vave](https://github.com/AndrewGG88/S1Vave). See [NOTICE](NOTICE) for attribution and the [Open-XY license](LICENSE.Open-XY).
