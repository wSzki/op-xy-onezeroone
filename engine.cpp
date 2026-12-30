// SPDX-License-Identifier: GPL-3.0-only
// Adapted from S1Vave obv_dsp.h / obv_engine.h, Copyright (C) 2026 Andrew GG.
// The SDK supplies pitch; stock still applies its own amplitude and velocity after render.
#include "core.h"
#include "settings.h"
#include "tables.h"
#include <opxy/math/Divide.hpp>
#include <opxy/math/Q31.hpp>

namespace onezeroone {
namespace dsp {
static_assert((-3 >> 1) == -2, "Fixed-point products require arithmetic right shift");
static const i32 one = 1 << 24;
static const i32 unityGain = 1 << 14;
inline i32 limit(i32 x, i32 lo, i32 hi) { return x < lo ? lo : x > hi ? hi : x; }
inline i32 cc(i32 word) { return word >> 24; }  // normalized positive Q31 -> 0..127
static const i32 cutoffStep = 1 << 24;  // one of the original 128 knob positions

struct Patch {
    i32 cut, damping, amount, track, a, d, s, r;
    Mixer mix;
    u32 width, subShift, subWidth;
    bool vcaEnv;
};
inline Patch controls(opxy::Parameters p) {
    Patch c;
    // The centre of each former CC bucket is a knot on the donor curve.
    c.cut = limit(p[0] - cutoffStep / 2, 0, 127 * cutoffStep);
    // The donor's 2x resonance control tops out at CC 64. Use its active
    // 8192..-208 damping curve over the *whole* encoder, not half an encoder.
    c.damping = 8192 - (((p[1] >> 16) * 8400 + 16384) >> 15);
    // Retain the old static values, with fractional bits for held-note motion.
    c.amount = cc(p[2]) << 16;
    c.mix.noise = cc(p[3]) * 6;
    c.mix.pulse = cc(p[5]);
    c.mix.sawAndPulse = cc(p[6]) + c.mix.pulse;
    c.mix.sub = cc(p[7]) * 7 / 4;
    // Direct duty, 50% down to 5%, including when stock modulates the normal Width knob.
    c.width = 0x80000000u - (static_cast<u32>(p[4]) >> 16) * 58928u;
    c.a = table::attackK[cc(p[8])];
    c.d = table::decayK[cc(p[9])];
    const i32 s = cc(p[10]);
    c.s = (s + ((s * (127 - s) * 29) >> 12)) * (one / 127);
    c.r = table::releaseK[cc(p[11])];
    c.track = (cc(p[13]) * 256 / 127) << 8;
    const Mode sub = mode(p[12]);
    c.subShift = sub == SquareDownOne ? 1u : 2u;
    c.subWidth = sub == PulseDownTwo ? 0x40000000u : 0x80000000u;
    c.vcaEnv = vcaIsEnv(p[14]);
    return c;
}

// K is Q24, at most 3,564,300. K * 128 fits signed Q31, so the SDK's
// truncating native multiply returns exactly floor(delta * K / 2^24).
inline i32 envelopeStep(i32 delta, i32 k) { return opxy::q31::multiply(delta, k * 128); }
inline void tickEnvelope(Voice& v, const Patch& c) {
    switch (v.stage) {
    case attack:
        v.envelope += envelopeStep(one + (one * 3 / 8) - v.envelope, c.a);
        if (v.envelope >= one) { v.envelope = one; v.stage = decay; }
        break;
    case decay:
        v.envelope += envelopeStep(c.s - v.envelope, c.d) - 16;
        if (v.envelope <= c.s + 64) { v.envelope = c.s; v.stage = sustain; }
        break;
    case sustain: v.envelope = c.s; break;
    case release_stage:
        v.envelope += envelopeStep(-v.envelope, c.r) - 32;
        if (v.envelope < 2048) { v.envelope = 0; v.stage = envelope_idle; }
        break;
    default: break;
    }
}

// Semitones in Q8 relative to middle C. Interpolate log2 on a normalized
// mantissa; powers of two differ by exactly twelve semitones, also on slides.
inline i32 logPitch(u32 step) {
    static const opxy::u16 semis[17] = {0,269,522,762,989,1205,1411,1608,1797,1978,2152,2319,2480,2636,2786,2931,3072};
    u32 normalized = step | 1u, leading = 0;
    if (!(normalized >> 16)) { normalized <<= 16; leading += 16; }
    if (!(normalized >> 24)) { normalized <<= 8; leading += 8; }
    if (!(normalized >> 28)) { normalized <<= 4; leading += 4; }
    if (!(normalized >> 30)) { normalized <<= 2; leading += 2; }
    if (!(normalized >> 31)) ++leading;
    const u32 mantissa = step << leading;
    const u32 i = (mantissa >> 27) & 15u, f = (mantissa >> 19) & 255u;
    const i32 partial = semis[i] + static_cast<i32>(((semis[i + 1] - semis[i]) * f) >> 8);
    return static_cast<i32>(31 - leading) * 3072 + partial - 75580;
}
inline i32 relativePitch(u32 step) {
    return limit(logPitch(step), -60 * 256, 67 * 256);
}

inline void forget(Voice& v, Shared& shared) {
    if (v.heldSlot) {
        shared.held[v.heldSlot - 1].order = 0;
        v.heldSlot = 0;
    }
}

inline void hold(Voice& v, Shared& shared) {
    forget(v, shared);  // same-owner retrigger need not call destroy
    for (u32 i = 0; i < sizeof(shared.held) / sizeof(HeldNote); ++i) {
        HeldNote& note = shared.held[i];
        if (note.order) continue;
        ++shared.order;
        if (!shared.order) ++shared.order;  // zero marks a free slot
        note.order = shared.order;
        note.track = 8;  // track is only known in render
        v.heldSlot = i + 1;
        break;
    }
}

// Read the previous block, regardless of which voice renders first this block.
// This also excludes simultaneous attacks. The device frame counter wraps at 16 bits.
inline u32 anchor(const Shared& shared, const opxy::AudioContext& audio, u32 target) {
    u32 bestAge = ~0u, from = 0;
    for (const HeldNote& note : shared.held) {
        if (!note.order || note.track != audio.track) continue;
        const u32 age = shared.order - note.order;
        if (age >= bestAge) continue;
        const u32 elapsed = (audio.frame_id - note.frame) & 0xffffu;
        if (elapsed > 1) continue;
        const u32 key = elapsed ? note.target : note.previousTarget;
        const u32 pitch = elapsed ? note.sounding : note.previousSounding;
        if (!pitch || key == target) continue;
        bestAge = age;
        from = pitch;
    }
    return from;
}

inline void remember(HeldNote& note, const opxy::AudioContext& audio, u32 target, u32 sounding) {
    const bool adjacent = note.track == audio.track && ((audio.frame_id - note.frame) & 0xffffu) == 1;
    note.previousTarget = adjacent ? note.target : 0;
    note.previousSounding = adjacent ? note.sounding : 0;
    note.frame = audio.frame_id;
    note.track = audio.track;
    note.target = target;
    note.sounding = sounding;
}

// Stock Legato retunes a held voice. The API has no note ID: small changes
// follow modulation directly; an abrupt bend can look like a key.
inline u32 glideTarget(Voice& v, u32 pitch, i32 porta) {
    const u32 previous = v.inputPitch;
    v.inputPitch = pitch;
    if (!porta || !previous || !pitch) {
        v.glideOffset = 0;
        return pitch;
    }
    const u32 change = pitch > previous ? pitch - previous : previous - pitch;
    if (change > (previous >> 5) && v.stage != release_stage && v.stage != envelope_idle)
        v.glideOffset = (logPitch(v.soundingPitch) - logPitch(pitch)) * 256;
    if (!v.glideOffset) return pitch;

    // Decay in log pitch, once per 64 frames: tau = 0.66 * Porta² seconds.
    // Q16 fractions of the remaining interval traversed, at 1/32 knob steps.
    static const i32 rate[] = {
        65536,58640,28210,14506,8603,5645,3973,2943,2266,1797,1459,
        1208,1017,867,749,653,574,509,454,407,368,334,304,278,256,
        236,218,202,188,175,164,153,144
    };
    const u32 pos = static_cast<u32>(porta) >> 16;
    const u32 n = pos >> 10;
    const i32 alpha = rate[n] - (((rate[n] - rate[n + 1]) * static_cast<i32>(pos & 1023)) >> 10);
    v.glideOffset -= static_cast<i32>((opxy::q31::wide(v.glideOffset, alpha) + 32768) >> 16);
    if (v.glideOffset > -256 && v.glideOffset < 256) {
        v.glideOffset = 0;
        return pitch;
    }
    // Interpolate 2^(j/16) in Q29, then apply whole octaves separately.
    static const i32 ratio[] = {
        536870912,560640218,585461881,611382493,638450708,666717336,
        696235434,727060411,759250125,792865000,827968132,864625413,
        902905651,942880699,984625594,1028218693,1073741824
    };
    const i32 octaves = v.glideOffset / 12;
    const u32 j = (static_cast<u32>(octaves) >> 12) & 15;
    const i32 factor = ratio[j] + static_cast<i32>(
        opxy::q31::wide(ratio[j + 1] - ratio[j], octaves & 4095) >> 12);
    const i32 shift = octaves >> 16;
    const u32 scaled = static_cast<u32>(opxy::q31::wide(static_cast<i32>(pitch >> 1), factor) >> 28);
    return shift < 0 ? scaled >> -shift : scaled << shift;
}

template<unsigned shift = 6>
inline i32 slew(i32 value, i32 target) {
    const i32 delta = target - value;
    return value + (delta > 0 ? (delta + ((1 << shift) - 1)) >> shift : delta >> shift);
}

// Two cascaded poles round off individual encoder clicks. Beyond one step
// each pole takes up the excess twice as fast so a hard sweep stays responsive.
inline i32 slewCutoff(i32 value, i32 target) {
    const i32 delta = target - value;
    const i32 excess = delta - limit(delta, -cutoffStep, cutoffStep);
    return slew(value, target) + (excess >> 6);
}

inline i32 envDepth(i32 amount, i32 index) {
    if (index < 32) amount = amount * (75 + ((52 * index) >> 5)) / 127;
    if (amount > 80) amount = 80 + (amount - 80) * 6 / 8;
    return amount * 244;
}

inline i32 depthAt(i32 amount, i32 index, i32 fraction) {
    i32 depth = envDepth(amount, index);
    if (index < 32 && fraction)
        depth += opxy::q31::multiply(envDepth(amount, index + 1) - depth, fraction);
    return depth;
}

inline i32 filterCutoff(i32 position, i32 amountQ16, i32 envelope) {
    const i32 index = position >> 24;
    const i32 fraction = (position & (cutoffStep - 1)) << 7;
    i32 base = table::cutoff[index];
    // The clamped last point has no fraction and no right neighbour.
    if (fraction) base += opxy::q31::multiply(table::cutoff[index + 1] - base, fraction);
    if (!amountQ16 || !envelope) return base;
    const i32 amount = amountQ16 >> 16;
    i32 depth = depthAt(amount, index, fraction);
    // Only moving amounts need a second lookup. Interpolate after the
    // nonlinear mapping so the knob cannot jump a whole depth step.
    const i32 blend = amountQ16 & 65535;
    if (blend) depth += ((depthAt(amount + 1, index, fraction) - depth) * blend) >> 16;
    return base + (((envelope >> 9) * depth) >> 15);
}

inline Coefficients coefficients(i32 g, i32 damping) {
    const i32 den = 4096 + ((g * (g + damping)) >> 12);   // positive even at damping -208
    Coefficients c;
    c.a1 = static_cast<i32>((4096u << 13) / static_cast<u32>(den));
    c.a2 = (c.a1 * g) >> 12; c.a3 = (c.a2 * g) >> 12;
    return c;
}
inline void tickFilter(Voice& v, const Patch& c, u32 pitch) {
    const bool first = v.smoothCut < 0;
    const i32 damping = first ? c.damping : slew(v.smoothDamp, c.damping);
    if (first) {
        v.cutLag = v.smoothCut = c.cut;
    } else if (v.cutLag != c.cut || v.smoothCut != c.cut) {
        v.cutLag = slewCutoff(v.cutLag, c.cut);
        v.smoothCut = slewCutoff(v.smoothCut, v.cutLag);
    }
    // About 11 ms per time constant. Smooth the two knobs only: pitch,
    // slides and the live envelope still reach the filter on this tick.
    v.smoothAmount = first ? c.amount : slew<5>(v.smoothAmount, c.amount);
    v.smoothTrack = first ? c.track : slew<5>(v.smoothTrack, c.track);
    const i32 follow = v.smoothTrack ? (relativePitch(pitch) * v.smoothTrack) >> 16 : 0;
    const i32 cut = limit(filterCutoff(v.smoothCut, v.smoothAmount, v.envelope) + follow, 0, 136 * 256);
    if (cut == v.previousCut && damping == v.smoothDamp) return;
    const i32 slot = cut >> 8;
    i32 g = table::svfG[slot];
    if (slot < 136) g += ((table::svfG[slot + 1] - g) * (cut & 255)) >> 8;
    v.first = coefficients(g, damping);
    if (cut != v.previousCut) v.second = coefficients(g, 8192);
    v.previousCut = cut; v.smoothDamp = damping;
}
inline i32 bend(i32 x) {
    const i32 magnitude = x < 0 ? -x : x, i = magnitude >> 8;
    i32 y = table::tanhQ15[256];
    if (i < 256) y = table::tanhQ15[i] + (((table::tanhQ15[i + 1] - table::tanhQ15[i]) * (magnitude & 255)) >> 8);
    return x < 0 ? -y : y;
}
inline i32 lowpass(Integrators& s, const Coefficients& c, i32 input) {
    const i32 v3 = input - s.low;
    const i32 band = (c.a1 * s.band + c.a2 * v3) >> 13;
    const i32 low = s.low + ((c.a2 * s.band + c.a3 * v3) >> 13);
    const i32 next = 2 * band - s.band;
    s.band = static_cast<u32>(next + 24576) < 49152u ? next : 2 * bend(next >> 1);
    // Limit the integrator itself, not just the DAC. |band state| <= 63176,
    // |low state| <= 65535 keep both stages' Q13 multiply-adds inside i32.
    s.low = limit(2 * low - s.low, -65535, 65535);
    return low;
}

// This is evaluated only at a discontinuity, where past < step and step > 0.
// At low sub pitches truncating the divisor can put t beyond the Q15 domain.
inline i32 edgeFraction(u32 past, u32 step) {
    const u32 d = step >> 15;
    if (!d) return static_cast<i32>(opxy::divide::quotient16(past << 15, step));
    if (past >= (d << 15)) return 32767;
    return static_cast<i32>(d < 32768 ? opxy::divide::quotient16(past, d) : past / d);
}
inline void correct(i32& previous, i32& current, i32 t, i32 sign) {
    const i32 u = 32767 - t;
    previous += sign * ((t * t) >> 15);
    current -= sign * ((u * u) >> 15);
}
inline i32 saw(u32 phase) { return static_cast<i32>(phase >> 16) - 32768; }
inline i32 nextSaw(i32& memory, u32 phase, u32 step) {
    i32 previous = memory, current = saw(phase);
    if (phase < step) correct(previous, current, edgeFraction(phase, step), -1);
    memory = current;
    return previous;
}
// Only at a moving Width boundary. Travel can exceed one turn or nearly
// cancel pitch. Compute Q15 past/travel without a 64-bit division helper.
// 0 <= past <= travel; equality (leaving zero backwards) gives 32767.
inline i32 movingFraction(opxy::i64 past, opxy::i64 travel) {
    i32 t = 0;
    for (u32 bit = 0; bit < 15; ++bit) {
        past += past; t += t;
        if (past >= travel) { past -= travel; ++t; }
    }
    return t;
}
inline i32 movingSaw(i32& memory, u32 phase, opxy::i64 motion) {
    const opxy::i64 turn = 1LL << 32;
    i32 previous = memory;
    memory = saw(phase);
    // Phase zero is on the low side of the saw. Moving backwards, landing
    // there is not a crossing, but leaving it is. Forward, count the landing.
    if (motion < 0) {
        const opxy::i64 past = turn - phase;
        if (past <= -motion) correct(previous, memory, movingFraction(past, -motion), 1);
    } else {
        // Unsigned pitch plus the duty change is below 1.5 turns: at most two edges.
        for (opxy::i64 past = phase; past < motion; past += turn)
            correct(previous, memory, movingFraction(past, motion), -1);
    }
    return previous;
}
inline i32 subWave(u32 phase, u32 width) {
    return (phase + width < phase ? 65536 : 0) - static_cast<i32>(width >> 16);
}
inline i32 nextSub(i32& memory, u32 phase, u32 step, u32 width) {
    i32 previous = memory, current = subWave(phase, width);
    if (phase < step) correct(previous, current, edgeFraction(phase, step), -1);
    if (phase + width < step) correct(previous, current, edgeFraction(phase + width, step), 1);
    memory = current;
    return previous;
}
inline i32 noise(Voice& v) {
    u32 s = v.random;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5; v.random = s;
    v.noiseLow += (saw(s) - v.noiseLow) >> 1;
    return (v.noiseLow * 180) >> 8;
}

// Gain in Q6: the last sample of the block reaches the new level exactly.
// Scale each source back before adding, since the full Q6 sum can exceed i32.
inline i32 mixGain(i32 from, i32 to, i32 sample) {
    return from * 64 + (to - from) * (sample + 1);
}
} // namespace dsp

inline void initialize(Voice& v, Shared&, u32 owner) {
    v.random = (owner * 2654435761u) | 1u;
    v.stage = stopped;
}
inline void start(Voice& v, Shared& shared, u32) {
    dsp::hold(v, shared);
    v.phase = v.subPhase = 0;
    v.inputPitch = v.soundingPitch = 0;
    v.glideOffset = 0;
    v.previousWidth = 0;  // no previous block; actual duty is always positive
    v.previousSaw = v.previousShifted = v.previousSub = v.noiseLow = 0;
    v.resonant.band = v.resonant.low = v.plain.band = v.plain.low = 0;
    v.envelope = v.vcaGain = 0; v.stage = attack;
    v.smoothCut = v.previousCut = -1;  // sample the current patch on the first tick
}
inline void release(Voice& v, Shared& shared, u32) {
    dsp::forget(v, shared);
    if (v.stage == attack || v.stage == decay || v.stage == sustain) v.stage = release_stage;
}
inline void destroy(Voice& v, Shared& shared, u32) {
    dsp::forget(v, shared);
    v.stage = stopped;
}
inline void render(Voice& v, Shared& shared, u32, opxy::Output out, opxy::Parameters params,
                   opxy::Pitch pitch, const opxy::AudioContext& audio) {
    using namespace dsp;
    if (v.stage == stopped || (v.stage == envelope_idle && !v.vcaGain)) {
        for (u32 i = 0; i < opxy::block_frames; ++i) out[i] = 0;
        return;
    }
    const Patch c = controls(params);
    const u32 last = pitch[opxy::block_frames - 1];
    HeldNote* note = v.heldSlot ? &shared.held[v.heldSlot - 1] : nullptr;
    const bool assigned = note && audio.track < 8 && audio.frame_valid;
    const u32 previous = v.inputPitch ? v.inputPitch : last;
    if (assigned && note->track == 8 && !v.inputPitch && params[15] && last) {
        const u32 from = anchor(shared, audio, last);
        // A known onset needs no Legato jump threshold. An anchor midway
        // through another slide may be very close to this target.
        if (from) {
            v.inputPitch = last;
            v.soundingPitch = from;
            v.glideOffset = (logPitch(from) - logPitch(last)) * 256;
        }
    }
    const u32 end = glideTarget(v, last, params[15]);
    const bool sliding = end != last;
    const u32 from = v.soundingPitch;
    v.soundingPitch = end;
    if (assigned) remember(*note, audio, last, end);
    else if (note) note->track = 8;
    const i32 slope = static_cast<i32>(end - from) >> 6;
    // When stock interpolates a pitch jump, replace that ramp, not the
    // modulation riding on it. A flat block needs no input correction.
    const i32 inputSlope = static_cast<i32>(last - previous) >> 6;
    const bool ramp = pitch[0] != last;
    const auto stepAt = [&](u32 i) {
        if (!sliding) return pitch[i];
        const u32 left = opxy::block_frames - 1 - i;
        const u32 source = last - (ramp ? left * static_cast<u32>(inputSlope) : 0);
        const u32 base = end - left * static_cast<u32>(slope);
        const i32 residual = static_cast<i32>(pitch[i] - source);
        return residual < 0 && static_cast<u32>(-static_cast<opxy::i64>(residual)) > base
            ? 0u : base + static_cast<u32>(residual);
    };
    const Mixer& fromMix = v.smoothCut < 0 ? c.mix : v.mix;
    for (u32 block = 0; block < opxy::block_frames; block += 16) {
        tickEnvelope(v, c);
        tickFilter(v, c, stepAt(block));
        // Damping reaches 3992 at 50% resonance. Above it, ease the drive
        // down to half without changing the feedback or the mixer balance.
        const i32 trim = limit(3992 - v.smoothDamp, 0, 4096);
        const i32 drive = 8192 - trim;  // Q13
        const bool released = v.stage == release_stage || v.stage == envelope_idle;
        const i32 target = c.vcaEnv ? v.envelope >> 10 : (released ? 0 : unityGain);
        // Gate takes 128 samples (2.9 ms) end to end. The Env limit is above
        // the fastest ADSR movement; it only softens live selector/sustain jumps.
        const i32 maxDelta = c.vcaEnv ? unityGain / 2 : unityGain / 8;
        const i32 delta = limit(target - v.vcaGain, -maxDelta, maxDelta);
        i32 gain16 = v.vcaGain * 16;
        v.vcaGain += delta;
        for (u32 i = block; i < block + 16; ++i) {
            const u32 step = stepAt(i), subStep = step >> c.subShift;
            v.phase += step; v.subPhase += subStep;
            // Pulse = saw(ph) - saw(ph + width). Saw and pulse share the first BLEP.
            const i32 sawGain = mixGain(fromMix.sawAndPulse, c.mix.sawAndPulse, i);
            const i32 pulseGain = mixGain(fromMix.pulse, c.mix.pulse, i);
            const i32 subGain = mixGain(fromMix.sub, c.mix.sub, i);
            const i32 noiseGain = mixGain(fromMix.noise, c.mix.noise, i);
            i32 sum = sawGain ? (sawGain * nextSaw(v.previousSaw, v.phase, step)) >> 6 : 0;
            if (pulseGain) {
                const u32 shifted = v.phase + c.width;
                // Width changes only between blocks. Within a block both saws
                // advance by pitch alone, even if the pitch changes every sample.
                const i32 delayed = !i && v.previousWidth && v.previousWidth != c.width
                    ? movingSaw(v.previousShifted, shifted, static_cast<opxy::i64>(step) + c.width - v.previousWidth)
                    : nextSaw(v.previousShifted, shifted, step);
                sum -= (pulseGain * delayed) >> 6;
            }
            if (subGain) sum += (subGain * nextSub(v.previousSub, v.subPhase, subStep, c.subWidth)) >> 6;
            if (noiseGain) sum += (noiseGain * noise(v)) >> 6;
            const i32 mixed = limit(sum >> 7, -65535, 65535);
            const i32 lp = lowpass(v.resonant, v.first, (mixed * drive) >> 13);
            const i32 y = lowpass(v.plain, v.second, lp);
            // Recover up to 1.25x, not 2x: the resonant peak is already
            // sustained by feedback and needs headroom on loud bass notes.
            const i32 balanced = y + ((y * trim) >> 14);
            // Interpolate at audio rate. The Q14 gain is always 0..16384:
            // full Gate preserves the dry sample and either mode fits half-scale Q31.
            gain16 += delta;
            out[i] = limit(balanced, -65536, 65535) * (gain16 >> 4);
        }
    }
    v.mix = c.mix;
    // Preserve phase when a source fades back in; don't read an old delayed
    // edge from the last block in which that source was actually audible.
    if (!v.mix.sawAndPulse) v.previousSaw = saw(v.phase);
    if (!v.mix.pulse) v.previousShifted = saw(v.phase + c.width);
    v.previousWidth = c.width;
    if (!v.mix.sub) v.previousSub = subWave(v.subPhase, c.subWidth);
}
}
