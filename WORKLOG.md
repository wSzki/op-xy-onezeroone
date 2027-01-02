# OneZeroOne worklog

## 2026-12-31

### Single factory sound

The December 31 hardware snapshot replaces the factory bank. Keep the native
patch intact. Its first region stores the eight Shift controls. Use the saved
engine words divided by 32767 for the main control defaults. The browser
does not run the stock M4 tremolo. The CPU capture for `27ea024` predates
this change and cannot certify the revised sound.

### Hardware playback

The owner confirmed OneZeroOne playback on a physical OP-XY running OS 1.2.1. The trio build kept OneZeroOne at `1597947` with profiling off. This confirms playback only; it makes no timing claim.

## 2026-12-30

### Held-note controls

Keep the original mixer and modulation values at rest. Ramp mixer gains
over 64 samples, including transitions through silence. Smooth Env Amount
and Key Track with an 11 ms time constant before applying the envelope
and pitch. Seed all six controls on each attack, including reused voices.

### Panel captions

Match the VCA switch and ADSR captions to the 8 px filter labels. Centre
the shorter ENV and GATE words over the switch. Use stock SDK `9e0e340e`
and the previous machine layout for the OP-XY 1.2.1 panel check.

### Cutoff sweeps

Use the centre of each former 7-bit cutoff bucket as the reference point.
Smooth the knob before mapping both base cutoff and low-end envelope depth.
The envelope itself and key tracking bypass the knob smoother. Compare
slow and fast turns with resonance at maximum and a little noise as input.

### DSP-only glide experiment

Use stock Poly or Legato and zero stock glide on upstream `c7c1f64c`.
In Poly, choose the latest held voice with a different target on the same
track. Read its last completed block, not a partially updated chord. The
audio context identifies the track but not whether a note came from the
keyboard or sequencer. Release tails and stolen voices must not seed slides.

For Legato, keep the voice-local glide. The synth sees the pitch stream
and voice lifecycle, not the held-key stack. Use a pitch
jump above 1/32 of the previous increment to distinguish a note change from
slow modulation. Test hard bends separately: the signal is ambiguous.
Sub Type keeps the `mode` preset key. Use disposable projects only.

In emu-xy, stock Mono destroyed the held voice before starting a new one
on overlap and on return to a held key. Detached notes sent release first.
Poly can also destroy a held voice. Do not treat destruction alone as proof
of a Mono slide.

Keep the Porta scale above the dial shadow. Type has 32 pixels between
positions, leaving room for a recessed note bar. It follows the selected
track, not the amplitude envelope.

### Open-XY 2.1 migration

Reference: `9220341049a86142c6a0c46540f983c17a2fc432`. That revision
pointed to `wSzki/open-xy@d519cf44` but still used the 1.33 callbacks.
Use the 2.1 synth screen input and public headers. Keep definition schema
1: this controls the saved layout, not the SDK API version. Preserve the
five Mode buckets, Gate/Env threshold and original header captions. Keep
the native priority and portamento resources at one-based slots 13 and 16.
The SDK selects and glides the winning pitch before OneZeroOne receives
its pitch buffer. A direct engine render cannot test that routing.

Build with `wSzki/open-xy@b47c8b6d6b38cb4312fbce81318e1762b180ef70`,
the merge of trio `d519cf44` and upstream `8fc70965`. Use the same pin
for the native module, preview and host checks. Compare against the
unchanged 1.33 machine with the same compiler and SDK headers.

### Verification

- `tools/compare_pcm.cpp`: all 122,112 Q31 samples matched across 12 cases
  (108,078 nonzero). The saw, moving pulse width, mixed oscillators and noise,
  five Mode choices, both VCA modes, retriggers and releases used identical
  inputs. Clang also emitted identical assembly for both host renders.
- The sound and screen fixtures and four preset tests passed. The definition,
  SVG panel and native preset files matched the reference byte for byte.
  Chromium initialized audio at 44.1 kHz and loaded PWM Lead. The headless
  WebKit panel showed both rows but its audio attempt timed out.
- SDK checks covered priority, glide, Shift and release. The native module
  occupied 246,916 bytes with profiling. The SDK's host estimates varied
  between 5,100 and 5,900 instructions per voice block across runs. They
  do not measure device cycles or establish a performance change.
- The OS 1.2.1 trio build with Wurli `51959be` and Chance `1ed7637` matched
  its independent rebuild. It retained the previous layout and content.
  The fresh OneZeroOne panel and four saved-track frames in timed emu-xy
  matched the reference captures. The saved track played 220, 330 and
  262 Hz together. This was Poly, not evidence of Legato priority.
- On the copied project, a Shift-only edit did not survive a cold boot.
  After also turning Cutoff, the next cold boot recalled Cutoff 56,
  Sustain 100 and Release 0. The workspace and companion byte count and
  CRC matched. Check that a save completed before relying on edited values.

Hardware playback, save behavior and timing remain unverified.

## 2026-12-29

Pin the OneZeroOne SDK to `wSzki/open-xy@cb4b79ac`. Its OneZeroOne and Patch20 build matched the emu-xy firmware and assets byte for byte with the same toolchain and layout.

Match engine initialization and the native Default preset. Set filter Env and Decay to 75% on the saw patch and leave the stock amp at full sustain. The three named presets keep their own settings.

Set the four native presets to 26214 of 32767 (80%). Keep the oscillator mix, voice gain and master volume unchanged.

Page 2 follows the panel. The native presets use Width, Pulse, Saw, Sub in slots 4–7. PWM Lead targets slot 4. Shift page 2 uses Mode, Key Track, VCA, Porta. The SDK reads glide from one-based slot 16.

Mode uses the existing Shift slot. PRIO sits above TYPE to match encoder order. The SDK routes the winning pitch before glide. The factory bank now stores enum index 2 for the original −1 square sound.

Width, Pulse, Saw and Sub use 28-pixel spacing. The extra five pixels between Sub and Noise give PRIO and TYPE more room on both sides.

Recovered the December 12 source and its matching SDK with AUTO support. The original dual build with Patch20 played both tracks in emu-xy. Portamento shares the VCA column with the two-position switch so all thirteen faders have equal travel. Keep both normal and Shift settings visible.

Verified the charcoal panel and its final lettering and shading in emu-xy at rest and at both control limits. The artwork uses the same control positions and firmware as the previous panel.

Kept the artwork-only build separate before exchanging the Noise and Porta Time controls. Shift stores whole percentages rather than a continuous Q31 amount.

## 2026-12-12

The [pulse tests](tests/sound.cpp) matched the wide phase reference in all 10 BLEP cases. A move from one quarter to three quarters of a step produced no false correction. Fixed Width PCM matched the previous output bit for bit.

The sibling `open-xy` SDK passed `test`, `preview` and `compile` for OneZeroOne. The private build with profiling off allocated 217,124 bytes and matched an independent rebuild. The package reports AUTO on control 4. Guest playback and hardware CPU remain unverified.

## Developer checks

### Build and audition

Run these commands from the OneZeroOne repository root. Use Python 3.11+ with
NumPy, Node 22.12+, a C++17 compiler and Clang with WebAssembly support.
Use fresh output directories for each build.

```sh
SDK=../open-xy
git clone --branch staging https://github.com/etcetc000/open-xy.git "$SDK"
git -C "$SDK" checkout --detach b5128e8345015b9403409c74d2222729d599264a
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
On Linux x86-64, [build the tools](https://github.com/etcetc000/open-xy/blob/b5128e8345015b9403409c74d2222729d599264a/docs/build.md#on-linux)
instead of running `toolchain fetch`.

```sh
python "$SDK/sdk.py" toolchain fetch
python "$SDK/sdk.py" compile --machine . --out ../onezeroone-module
```

This compiles a module without stock firmware. It does not install anything.
To build firmware, follow the [SDK build guide](https://github.com/etcetc000/open-xy/blob/b5128e8345015b9403409c74d2222729d599264a/docs/build.md)
with your own OS and the previous collection layout. Keep firmware and project files private.

### Compare the sound

Run this in a full checkout with the same `SDK` as above. It compares the
1.33 and 2.0 engines with glide bypassed and the same sub waveform, pitch, gate and noise inputs.
The comparison uses the centres of the original cutoff steps. Between them,
the new filter interpolates and the old one does not.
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
