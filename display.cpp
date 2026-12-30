// SPDX-License-Identifier: GPL-3.0-only
#include "display.h"
#include "settings.h"
#include <opxy/synth/Synth.hpp>

namespace onezeroone {
inline void display_reset(DisplayState& state) { state.header.reset(); }

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
    using namespace opxy::draw;
    const char* const normal[8] = {"Cutoff", "Reso", "Env Amt", "Noise", "Width", "Pulse", "Saw", "Sub"};
    const char* const shifted[8] = {"Attack", "Decay", "Sustain", "Release", "Mode", "Key Track", "VCA", "Porta"};
    const char* const modes[] = {"HI", "LO", "-1 Sqr", "-2 Sqr", "-2 Pls"};
    const auto slots = input.slots();
    const auto instrument = input.track().asInstrument();
    static constexpr ShiftRow empty{};
    const ShiftRow& row = instrument ? shift_row(instrument.value()) : empty;
    const Mode selected = mode(row.values[4]);
    char values[8][header_capacity];
    if (row.held) {
        for (opxy::u32 i = 0; i < 4; ++i) header_amount(values[i], header_capacity, row.values[i]);
        copy(values[4], header_capacity, modes[selected]);
        header_amount(values[5], header_capacity, row.values[5]);
        copy(values[6], header_capacity, vcaIsEnv(row.values[6]) ? "Env" : "Gate");
        header_amount(values[7], header_capacity, row.values[7]);
    } else {
        for (opxy::u32 i = 0; i < 8; ++i) header_amount(values[i], header_capacity, slots[i]);
    }
    // Snap to the edited row instead of easing the header across the panel.
    state.header.reset();
    page_header(state.header, input, frame, row.held ? shifted : normal, values, 0);

    // The three layers of each fader share a pivot, even on inactive pages.
    const opxy::i32 fader_top = 85;
    const opxy::i32 fader_bottom = 205;
    auto fader = [&](opxy::u32 first, opxy::i32 x, opxy::i32 value) {
        const opxy::i32 y = fader_bottom - (((value >> 16) * (fader_bottom - fader_top) + 16384) >> 15);
        for (opxy::u32 part = 0; part < 3; ++part)
            place(frame, first + part, x * unit, y * unit, unit, 0, Paint::keep);
    };
    fader(8, 24, slots[4]);   // Pulse width
    fader(11, 52, slots[5]);  // Pulse
    fader(14, 80, slots[6]);  // Saw
    fader(17, 108, slots[7]); // Sub
    fader(20, 181, slots[3]); // Noise
    fader(23, 214, slots[0]); // Cutoff
    fader(26, 244, slots[1]); // Resonance
    fader(29, 273, slots[2]); // Envelope amount
    fader(32, 302, row.values[5]);  // Key tracking
    for (opxy::u32 i = 0; i < 4; ++i) {
        const opxy::i32 x[] = {372, 400, 429, 458};
        fader(35 + 3 * i, x[i], row.values[i]);
    }

    // TYPE stays on the first square while PRIO selects the high or low key.
    const opxy::i32 sub_y = 151 + 25 * static_cast<opxy::i32>(subType(selected));
    place(frame, 47, 134 * unit, sub_y * unit, unit, 0, Paint::keep);
    place(frame, 48, 134 * unit, sub_y * unit, unit, 0, Paint::keep);
    const opxy::i32 priority_y = selected == High ? 90 : selected == Low ? 106 : 98;
    place(frame, 52, 134 * unit, priority_y * unit, unit, 0, Paint::keep);
    place(frame, 53, 134 * unit, priority_y * unit, unit, selected <= Low ? 0 : 1, Paint::fill_and_stroke);
    const opxy::i32 vca_y = vcaIsEnv(row.values[6]) ? 90 : 114;
    place(frame, 49, 337 * unit, vca_y * unit, unit, 0, Paint::keep);
    place(frame, 50, 337 * unit, vca_y * unit, unit, 0, Paint::keep);

    // Porta Time dial, art pointing up at centre.
    place(frame, 51, 337 * unit, 184 * unit, unit, 0, Paint::keep);
    turn(frame, 51, sweep(row.values[7], 1350));
}
}
