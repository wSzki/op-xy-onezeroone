# OneZeroOne worklog

## 2026-12-29

Recovered the December 12 source and its matching SDK with AUTO support. The original dual build with Patch20 played both tracks in emu-xy. Portamento shares the VCA column with the two-position switch so all thirteen faders have equal travel. Keep both normal and Shift settings visible.

Verified the charcoal panel and its final lettering and shading in emu-xy at rest and at both control limits. The artwork uses the same control positions and firmware as the previous panel.

Kept the artwork-only build separate before exchanging the Noise and Porta Time controls. The Shift version needs the local SDK's AUTO support for slot 14. Shift stores whole percentages rather than a continuous Q31 amount.

## 2026-12-12

The [pulse tests](tests/sound.cpp) matched the wide phase reference in all 10 BLEP cases. A move from one quarter to three quarters of a step produced no false correction. Fixed Width PCM matched the previous output bit for bit.

The sibling `open-xy` SDK passed `test`, `preview` and `compile` for OneZeroOne. The private build with profiling off allocated 217,124 bytes and matched an independent rebuild. The package reports AUTO on control 4. Guest playback and hardware CPU remain unverified.
