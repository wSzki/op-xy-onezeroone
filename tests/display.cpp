// SPDX-License-Identifier: GPL-3.0-only
#include "../display.cpp"
#include <opxy/testing/Doubles.hpp>
#include <cassert>
#include <cstring>

int main() {
    onezeroone::DisplayState state;
    opxy::draw::Input input{};
    opxy::draw::ShiftRow panel{};
    onezeroone::Frame frame{};
    onezeroone::display_reset(state);
    input.track = 7;
    input.reduced_motion = 1;
    input.slots[3] = 0x10000000;
    input.slots[4] = 0x40000000;
    auto page = [&](unsigned n, bool started = false) {
        panel.line = n;
        for (unsigned i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(4 * n + i);
        opxy::testing::setSynthShiftRow(input.track, panel);
        const opxy::SynthScreenInput screen{input, started, {}, {}, {}};
        onezeroone::display(state, screen, frame);
    };

    auto expect_row = [&](unsigned title, const char* const (&labels)[4], const char* const (&values)[4]) {
        for (unsigned i = 0; i < 4; ++i) {
            assert(!std::strcmp(frame.texts[title + i].chars, labels[i]));
            assert(!std::strcmp(frame.texts[title + 4 + i].chars, values[i]));
            if (title == 0) assert(!std::strcmp(frame.header[i], values[i]));
        }
    };

    page(0);
    expect_row(0, {"cutoff", "reso", "env amt", "noise"}, {"0", "0", "0", "13"});
    page(1);
    expect_row(0, {"width", "pulse", "saw", "sub"}, {"50", "0", "0", "0"});

    panel.held = 1;
    panel.values[0] = 0x10000000;
    panel.values[1] = 0x20000000;
    panel.values[2] = 0x40000000;
    panel.values[3] = 0x60000000;
    panel.values[4] = 0x70000000;
    panel.values[5] = 0x20000000;
    panel.values[6] = 0x3fffffff;
    panel.values[7] = 0x50000000;
    page(1);
    expect_row(0, {"mode", "key track", "vca", "porta"}, {"-2 Pls", "25", "Gate", "63"});
    panel.values[6] = 0x40000000;
    page(0);
    expect_row(0, {"attack", "decay", "sustain", "release"}, {"13", "25", "50", "75"});
    expect_row(8, {"mode", "key track", "vca", "porta"}, {"-2 Pls", "25", "Env", "63"});
    page(1);
    assert(!std::strcmp(frame.header[2], "Env"));
    panel.held = 0;
    page(1);
    expect_row(0, {"width", "pulse", "saw", "sub"}, {"50", "0", "0", "0"});
    input.slots[4] = 0x7fffffff;
    page(1);
    assert(!std::strcmp(frame.header[0], "100"));

    using opxy::draw::unit;
    input = {};
    panel = {};
    // Exercise both pages with transitions enabled on the host.
    page(0);
    page(1);
    assert(frame.nodes[0].y == 18 * unit);
    page(0);
    assert(frame.nodes[0].y == 0);

    // All faders share the same travel, with each cap, lip and stripe moving together.
    const int x[] = {24, 52, 80, 108, 181, 214, 244, 273, 302, 372, 400, 429, 458};
    auto& p = input.slots;
    auto& s = panel.values;
    opxy::i32* controls[] = {&p[4], &p[5], &p[6], &p[7], &p[3], &p[0], &p[1],
                             &p[2], &s[5], &s[0], &s[1], &s[2], &s[3]};
    auto expect_faders = [&](opxy::i32 value, int expected_y) {
        for (unsigned k = 0; k < 13; ++k) *controls[k] = value;
        for (unsigned held = 0; held < 2; ++held) {
            panel.held = held;
            for (unsigned line = 0; line < 2; ++line) {
                page(line);
                for (unsigned i = 0; i < 39; ++i) {
                    const auto& n = frame.nodes[8 + i];
                    assert(n.x == x[i / 3] * unit);
                    assert(n.y == expected_y * unit);
                }
            }
        }
    };
    expect_faders(0, 205);
    expect_faders(0x20000000, 175);
    expect_faders(0x40000000, 145);
    expect_faders(0x60000000, 115);
    expect_faders(0x7fffffff, 85);
    for (unsigned k = 0; k < 13; ++k) *controls[k] = 0;
    panel.held = 0;

    auto check_switch = [&](unsigned slot, int value, unsigned node, int y) {
        s[slot] = value;
        page(0);
        assert(frame.nodes[node].x == (slot == 4 ? 134 : 337) * unit);
        assert(frame.nodes[node + 1].x == frame.nodes[node].x);
        assert(frame.nodes[node].y == y * unit && frame.nodes[node + 1].y == y * unit);
    };
    const char* names[] = {"HI", "LO", "-1 Sqr", "-2 Sqr", "-2 Pls"};
    const int type_y[] = {151, 151, 151, 176, 201};
    const int prio_y[] = {90, 106, 98, 98, 98};
    panel.held = 1;
    for (int i = 0; i < 5; ++i) {
        const int value = (0x7fffffff / 5) * i + (0x7fffffff / 10);
        check_switch(4, value, 47, type_y[i]);
        check_switch(4, value, 52, prio_y[i]);
        assert(frame.nodes[53].shade == (i < 2 ? 0u : 1u));
        page(1);
        assert(!std::strcmp(frame.header[0], names[i]));
    }
    panel.held = 0;
    check_switch(6, 0x3fffffff, 49, 114);
    check_switch(6, 0x40000000, 49, 90);

    const auto& dial = frame.nodes[51];
    assert(dial.x == 337 * unit && dial.y == 184 * unit);
    assert(dial.cos < 0 && dial.sin < 0);
    s[7] = 0x40000000;
    p[0] = 0x40000000;
    for (unsigned env = 0; env < 2; ++env) {
        s[6] = env ? 0x40000000 : 0x3fffffff;
        page(env);
        const auto& vca = frame.nodes[49];
        assert(vca.x == 337 * unit && frame.nodes[50].x == 337 * unit);
        assert(vca.y == (env ? 90 : 114) * unit);
        assert(frame.nodes[50].y == vca.y);
        assert(dial.x == vca.x && dial.y == 184 * unit && dial.y > vca.y);
        assert(dial.cos == unit && dial.sin == 0);
    }
    assert(frame.nodes[23].y == 145 * unit);
    assert(frame.nodes[8].y == 205 * unit);
    s[7] = 0x7fffffff;
    page(0);
    assert(dial.cos < 0 && dial.sin > 0);
    assert(frame.nodes[20].y == 205 * unit);

    // Neither time nor note activity moves the controls.
    const auto resting = frame;
    input.held_notes = 2;
    input.note_serial = 2;
    input.elapsed = 154;
    page(0, true);
    assert(!std::memcmp(resting.nodes, frame.nodes, sizeof frame.nodes));
    input.held_notes = 0;
    input.note_off_serial = 2;
    panel.held = 1;
    page(0);
    assert(!std::memcmp(resting.nodes, frame.nodes, sizeof frame.nodes));
}
