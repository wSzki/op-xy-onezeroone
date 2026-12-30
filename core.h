// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/hardware/AudioFormat.hpp>
#include <opxy/ui/AudioSnapshot.hpp>

namespace onezeroone {
using opxy::i32;
using opxy::u32;
struct Integrators { i32 band, low; };
struct Coefficients { i32 a1, a2, a3; };
struct Mixer { i32 sawAndPulse, pulse, sub, noise; };
enum Stage : u32 { stopped, attack, decay, sustain, release_stage, envelope_idle };

// Oscillators and the glide itself belong to one voice.
struct Voice {
    u32 phase, subPhase, random, previousWidth;
    i32 vcaGain;  // Q14 gain at the previous control tick, for continuous sample ramps.
    i32 previousSaw, previousShifted, previousSub, noiseLow;
    Integrators resonant, plain;
    Coefficients first, second;
    i32 envelope, cutLag, smoothCut, smoothDamp, previousCut;
    i32 smoothAmount, smoothTrack;
    Mixer mix;
    Stage stage;
    u32 inputPitch, soundingPitch;
    i32 glideOffset;  // Q16 semitones relative to the current input
    u32 heldSlot;  // one-based, zero after note-off
};

// The native pool can briefly use one spare beyond voiceCapacity.
struct HeldNote {
    u32 order, track, frame;
    u32 target, sounding, previousTarget, previousSounding;
};
struct Shared {
    u32 order;
    HeldNote held[9];
};
}
