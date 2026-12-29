# OneZeroOne worklog

## 2026-12-30

Pointed the tested SDK reference at `wSzki/open-xy@d519cf44`. The machine keeps its SDK 1.33 contract; sound and panel are unchanged.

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
