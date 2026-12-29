// SPDX-License-Identifier: GPL-3.0-only
#include "display.h"
#include "settings.h"
#include <opxy/synth_shift.hpp>

namespace onezeroone {
inline void display_reset(DisplayState& state) { state.header.reset(); }

inline void display(DisplayState& state, const opxy::draw::Input& input, Frame& frame) {
    using namespace opxy::draw;
    const char* const normal[8] = {"Cutoff", "Reso", "Env Amt", "Noise", "Saw", "Pulse", "Sub", "Width"};
    const char* const shifted[8] = {"Attack", "Decay", "Sustain", "Release", "Sub Type", "Porta Time", "VCA", "Key Trk"};
    const char* const subs[3] = {"-1 Sqr", "-2 Sqr", "-2 Pls"};
    const ShiftRow& row = shift_row(input);
    char values[8][header_capacity];
    if (row.held) {
        for (opxy::u32 i = 0; i < 4; ++i) header_amount(values[i], header_capacity, row.values[i]);
        copy(values[4], header_capacity, subs[choice(row.values[4])]);
        header_amount(values[5], header_capacity, row.values[5]);
        copy(values[6], header_capacity, vcaIsEnv(row.values[6]) ? "Env" : "Gate");
        header_amount(values[7], header_capacity, row.values[7]);
    } else {
        for (opxy::u32 i = 0; i < 8; ++i) header_amount(values[i], header_capacity, input.slots[i]);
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
            place(frame, first + part, x * unit, y * unit, unit, 0, keep);
    };
    fader(8, 24, input.slots[7]);   // Pulse width
    fader(11, 59, input.slots[5]);  // Pulse
    fader(14, 86, input.slots[4]);  // Saw
    fader(17, 113, input.slots[6]); // Sub
    fader(20, 181, input.slots[3]); // Noise
    fader(23, 214, input.slots[0]); // Cutoff
    fader(26, 244, input.slots[1]); // Resonance
    fader(29, 273, input.slots[2]); // Envelope amount
    fader(32, 302, row.values[7]);  // Key tracking
    for (opxy::u32 i = 0; i < 4; ++i) {
        const opxy::i32 x[] = {372, 400, 429, 458};
        fader(35 + 3 * i, x[i], row.values[i]);
    }

    // Sub type and VCA slide switches, two layers each at the selected row.
    const opxy::i32 sub_y = 109 + 36 * static_cast<opxy::i32>(choice(row.values[4]));
    place(frame, 47, 136 * unit, sub_y * unit, unit, 0, keep);
    place(frame, 48, 136 * unit, sub_y * unit, unit, 0, keep);
    const opxy::i32 vca_y = vcaIsEnv(row.values[6]) ? 90 : 114;
    place(frame, 49, 337 * unit, vca_y * unit, unit, 0, keep);
    place(frame, 50, 337 * unit, vca_y * unit, unit, 0, keep);

    // Porta Time dial, art pointing up at centre.
    place(frame, 51, 337 * unit, 184 * unit, unit, 0, keep);
    turn(frame, 51, sweep(row.values[5], 1350));
}
}
