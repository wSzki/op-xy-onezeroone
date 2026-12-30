// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/hardware/AudioFormat.hpp>

namespace onezeroone {
using opxy::i32;
using opxy::u32;
struct Integrators { i32 band, low; };
struct Coefficients { i32 a1, a2, a3; };
enum Stage : u32 { stopped, attack, decay, sustain, release_stage, envelope_idle };

// One pitch stream, two octave dividers (selectable) and no track-global mutable state.
struct Voice {
    u32 phase, subPhase, random, previousWidth;
    i32 vcaGain;  // Q14 gain at the previous control tick, for continuous sample ramps.
    i32 previousSaw, previousShifted, previousSub, noiseLow;
    Integrators resonant, plain;
    Coefficients first, second;
    i32 envelope, smoothCut, smoothDamp, previousCut;
    Stage stage;
    u32 inputPitch, soundingPitch;
    i32 glideOffset;  // Q16 semitones relative to the current input
};
struct Shared {};
}
