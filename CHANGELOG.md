# OneZeroOne changelog

## 2026-12-31

OneZeroOne now ships with one preset, **Default**. It uses a saw wave,
Legato and tremolo. Older installations may still list Sub Bass, PWM Lead
and Res Sweep. The installer leaves existing files in place.

The owner confirmed playback on an OP-XY running OS 1.2.1. The README
covers the controls, presets and glide. See the
[developer checks](WORKLOG.md#developer-checks) for build and comparison commands.

On held notes, Saw, Pulse, Sub and Noise now ramp between levels. Env Amount
and Key Track move smoothly without slowing envelope attacks or pitch changes.

The VCA and ADSR labels now match the filter labels in size and brightness.

Cutoff sweeps now interpolate between the old knob steps. Existing patches
keep their saved values but can sound slightly different between steps.

Porta now runs inside OneZeroOne on the unmodified SDK. In Poly, only the
incoming note slides from a held note on the same track. Use Poly or Legato
with stock portamento off. Sub Type selects the sub waveform. The old
five-position Mode values do not map to the three Sub Type positions.

The Type switch has more space between waveforms and a dim red note bar
underneath. All ten Porta scale marks remain visible around the dial.

## 2026-12-30

OneZeroOne now uses the Open-XY 2.1 synth and screen APIs. The instrument
ID, 16 control positions, five Mode choices and four factory presets stay
the same. No conversion is needed for projects saved with the previous
16-control build (`9220341`).

Added a host audio comparison against that build. See the README for
the pinned SDK, build commands and playback checks.

## 2026-12-29

The engine and Default now start with a full-level saw, filter Env and Decay at 75%, the VCA in Env mode and sustain at zero. Sub Bass keeps the previous sound.

Default, Sub Bass, PWM Lead and Res Sweep now use 80% track volume instead of 50%.

M1 page 2 follows the panel from left to right: Width, Pulse, Saw, Sub. Hold Shift for Mode, Key Track, VCA, Porta. PWM Lead still modulates Width.

Mode replaces Sub Type on Shift + page 2. The panel follows the encoder order: PRIO above TYPE. HI and LO select the highest or lowest held key for the whole synth in Mono and Legato. The three waveform settings use last-note priority. All four factory patches start on −1 square.

The charcoal panel shows all 16 settings at once, with printed section names, shaded fader caps and Portamento below Env/Gate. Faders, switches and the dial follow edits and preset changes. Switching pages is instant. Playing notes does not animate the panel.

Noise is now on M1 page 1, encoder 4, available for stock modulation. The supplied presets use the new positions. Older projects and step locks keep their original slot numbers.

## 2026-12-12

Width changes now trigger pulse edge correction only when the shifted phase crosses a cycle boundary. This covers forward and reverse crossings, including changes between audio blocks. Fixed Width retains the same sound.
