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

Overlap notes to glide. Detached notes start at pitch. Set **Porta** to zero to turn glide off. **Gate** holds the level until note-off. **Env** gives the amplifier and filter the same ADSR envelope.

## Presets

The engine and **Default** start with a saw wave alone. Filter Env amount and Decay both start at 75%. The VCA follows the envelope. With Sustain at zero, held notes decay to silence. **Sub Bass** restores the previous starting sound.

Default, Sub Bass, PWM Lead and Res Sweep all start on **−1 Sqr**. Load a preset to recall its 80% track volume. PWM Lead uses the M4 LFO to modulate pulse width.

## Build requirements

Build with the [OneZeroOne branch of our Open-XY fork](https://github.com/wSzki/open-xy/tree/onezeroone). The [tested SDK revision is `cb4b79ac`](https://github.com/wSzki/open-xy/tree/cb4b79ac7d1bd6098044d2cb650915fda41b10ab).

The stock SDK does not support the Shift controls for note priority (`notePriority: 13`) and automatic glide (`autoPortamento: 16`). Use the [pinned toolchain](https://github.com/wSzki/open-xy/blob/cb4b79ac7d1bd6098044d2cb650915fda41b10ab/docs/toolchain.md) and [local build instructions](https://github.com/wSzki/open-xy/blob/cb4b79ac7d1bd6098044d2cb650915fda41b10ab/docs/build.md) with your own OP-XY firmware.

Tested in [emu-xy](https://github.com/bagofwaffles/emu-xy) with OS 1.2.1, not on hardware.

## License

[GPL-3.0-only](LICENSE). The DSP adapts Andrew GG's [S1Vave](https://github.com/AndrewGG88/S1Vave). See [NOTICE](NOTICE) for attribution and the [Open-XY license](LICENSE.Open-XY).
