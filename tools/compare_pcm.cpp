// SPDX-License-Identifier: GPL-3.0-only
// Build this same file twice: c++ -std=c++17 -O2 -I$MACHINE -I$SDK/sdk/include
// tools/compare_pcm.cpp -o render
// Redirect each run to a file and cmp the raw mono, native-endian Q31 streams.
#include <engine.cpp>
#include <opxy/ui/AudioSnapshot.hpp>
#include <type_traits>
#include <cstdio>
#include <cstdlib>

namespace {
using opxy::i32;
using opxy::u32;
constexpr unsigned frames = opxy::block_frames;
static_assert(frames == 64, "PWM phase schedule assumes 64 frames");
constexpr i32 word(double x) { return static_cast<i32>(x * 2147483647. + .5); }

enum Sound { Saw, PWM, Mix };
unsigned cases = 0, samples = 0, nonzero = 0;
void check(bool ok, const char* why) {
    if (!ok) {
        std::fprintf(stderr, "Case %u, sample %u: %s\n", cases, samples, why);
        std::exit(1);
    }
}

void run(Sound sound, unsigned mode, bool env) {
    ++cases;
    const i32 subMode = word((onezeroone::SquareDownOne + mode + .5) / (onezeroone::PulseDownTwo + 1.));
    // Default saw, in saved slot order. The SDK supplies pitch, not note events.
    i32 p[16] = {word(.33), word(.10), word(.75), 0, 0, 0, word(1), 0,
                 0, word(.75), 0, word(.50), subMode, word(.75),
                 env ? word(.75) : word(.25), 0};
    if (sound == PWM) {
        p[0] = word(.929); p[2] = 0; p[5] = word(.851); p[6] = 0; p[13] = 0;
    } else if (sound == Mix) {
        p[0] = word(.61); p[1] = word(.48); p[3] = word(.19); p[4] = word(.43);
        p[5] = word(.31); p[6] = word(.27); p[7] = word(.56);
        p[8] = word(.08); p[9] = word(.12); p[10] = word(.36); p[11] = 0;
    }
    // Compare at the centres of the old CC buckets, where both engines
    // use the same cutoff. Between them the older engine did not interpolate.
    p[0] = (p[0] & 0x7f000000) + 0x00800000;

    onezeroone::Voice voice{};
    onezeroone::Shared shared{};
    constexpr u32 owner = 5; // fixed noise seed
    onezeroone::initialize(voice, shared, owner);
    u32 pitch[frames]{};
    u32 frame = 0;
    auto renderBlock = [&](auto render, i32* out) {
        const opxy::AudioContext audio(0, nullptr, 0, nullptr, nullptr, nullptr, frame++, true);
        if constexpr (std::is_invocable_v<decltype(render), decltype(voice)&, decltype(shared)&,
                                          u32, i32*, i32*, u32*, const opxy::AudioContext&>)
            render(voice, shared, owner, out, p, pitch, audio);
        else
            render(voice, shared, owner, out, p, pitch);
    };
    auto block = [&]() {
        i32 out[frames];
        renderBlock(onezeroone::render, out);
        unsigned active = 0;
        for (i32 x : out) {
            check(x >= -(1 << 30) && x <= (1 << 30), "above declared output peak");
            active += x != 0;
            ++samples;
        }
        nonzero += active;
        check(std::fwrite(out, sizeof(i32), frames, stdout) == frames, "PCM write failed");
        return active;
    };
    check(!block(), "sound before start");
    for (unsigned pass = 0; pass < 2; ++pass) {
        onezeroone::start(voice, shared, owner); // second start interrupts the release
        unsigned active = 0;
        for (unsigned b = 0; b < 64; ++b) {
            // PWM: end block zero at 3/4 turn, then advance one turn per block.
            // Switching duty 50% <-> 5% here wraps the shifted saw both ways.
            if (sound == PWM) p[4] = b % 2 ? word(1) : 0;
            for (unsigned i = 0; i < frames; ++i) {
                const unsigned t = b * frames + i;
                pitch[i] = sound == PWM ? (b ? 0x04000000u : 0x03000000u)
                                        : 0x00800000u + (pass ? 4095 - t : t) * 8192u;
            }
            active += block();
        }
        check(active > 32 * frames, "silent or sparse held note");
        onezeroone::release(voice, shared, owner);
        check(block() > 0, "abrupt note-off");
    }
    block(); // Gate closes over 128 frames; Env must still have a tail.
    check((block() > 0) == env, "wrong release for VCA");
    if (sound == Mix) {
        for (unsigned b = 3; b < 32; ++b) block();
        check(!block(), "short release did not settle");
    }
    onezeroone::destroy(voice, shared, owner);
    check(!block(), "sound after destroy");
}
} // namespace

int main() {
    run(Saw, 0, true);
    run(PWM, 0, false);
    for (unsigned mode = 0; mode < 3; ++mode) {
        run(Mix, mode, false);
        run(Mix, mode, true);
    }
    check(std::fflush(stdout) == 0, "PCM flush failed");
    std::fprintf(stderr, "%u cases, %u Q31 samples, %u nonzero\n", cases, samples, nonzero);
}
