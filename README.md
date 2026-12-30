# OneZeroOne

An SH-101-inspired synthesizer for the OP-XY. Mix saw, pulse, sub and noise through a four-pole low-pass filter. Overlap notes to make them glide.

**Tested on OP-XY hardware running OS 1.2.1.** OneZeroOne needs no custom SDK changes.

![OneZeroOne panel with the oscillator mixer, filter, amplifier, Porta and envelope](assets/onezeroone.png)

## Controls

On **M1**, press any encoder to switch pages. Hold **Shift** for the second row of controls on each page.

| M1 page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
| --- | --- | --- | --- | --- |
| 1 | Cutoff | Resonance | Filter Env amount | Noise |
| 1 + Shift | Attack | Decay | Sustain | Release |
| 2 | Width | Pulse | Saw | Sub |
| 2 + Shift | Sub Type | Key Track | VCA | Porta |

**Sub Type** selects a square wave one or two octaves down, or a pulse two octaves down.

**VCA** controls volume. **Gate** holds the level until you release the key. **Env** uses the same ADSR envelope as the filter.

## Glide

On **Shift + M2**, select **Poly** or **Legato** and turn off the OP-XY’s own portamento. On **M1 page 2**, hold **Shift** and turn encoder 4 to set **Porta**. Zero disables glide.

- **Poly:** Hold C and play G. C stays put while G slides up from C. Release both keys and the next note starts at pitch. Notes played together as a chord do not glide into each other.
- **Legato:** Overlap C and G to slide a single voice between pitches. Use Legato rather than Mono, which retriggers each note.

## Presets

**Default** starts with a single saw wave. Raise **Sustain** to keep held notes audible. Try **Sub Bass** for a lower octave, **PWM Lead** for pulse-width modulation or **Res Sweep** for a resonant filter sweep.

## Compatibility and build

**Start a fresh project if you used the old five-position Mode control.** Sub Type uses three different positions. Keep your original projects intact.

OneZeroOne uses the Open-XY 2.0 synth API. See the [firmware build guide](https://github.com/etcetc000/open-xy/blob/ab8dcf001282f9b27643dcf0957b8df1103a9297/docs/build.md) or the [developer checks](WORKLOG.md#developer-checks).

## License

[GPL-3.0-only](LICENSE). The DSP adapts Andrew GG’s [S1Vave](https://github.com/AndrewGG88/S1Vave). See [NOTICE](NOTICE) for attribution and the [Open-XY license](LICENSE.Open-XY).
