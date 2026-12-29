# OneZeroOne

![OneZeroOne in emu-xy: oscillator, mixer, filter, VCA and envelope controls](assets/onezeroone.png)

An SH-101-inspired synth for the OP-XY. Mix saw, pulse, sub and noise through a four-pole low-pass filter. The panel shows all 16 settings, whichever page you're editing.

## Controls

On M1, press any encoder to switch pages. Hold Shift to edit the second row of controls on that page.

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
| --- | --- | --- | --- | --- |
| 1 | Cutoff | Resonance | Envelope amount | Noise |
| 2 | Saw | Pulse | Sub | Pulse width |
| Shift + 1 | Attack | Decay | Sustain | Release |
| Shift + 2 | Sub type | Porta Time | VCA | Key tracking |

Overlap notes to glide. Detached notes start at pitch. Set **Porta Time** to zero to turn glide off. **Gate** holds the level until note-off. **Env** gives the amplifier and filter the same ADSR envelope.

Four presets are included: Default, Sub Bass, PWM Lead and Res Sweep. PWM Lead uses the OP-XY's M4 LFO to modulate pulse width.

## Build requirements

This machine needs an [Open-XY](https://github.com/etcetc000/open-xy) SDK with support for automatic portamento on Shift controls (`autoPortamento: 14`). The original SDK 1.33 only accepts normal controls. The modified SDK and stock firmware are not included.

Tested in [emu-xy](https://github.com/bagofwaffles/emu-xy) with OS 1.2.1, not on hardware.

## License

[GPL-3.0-only](LICENSE). The DSP adapts Andrew GG's [S1Vave](https://github.com/AndrewGG88/S1Vave). See [NOTICE](NOTICE) for attribution and the [Open-XY license](LICENSE.Open-XY).
