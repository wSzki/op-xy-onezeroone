// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/core/Types.hpp>
namespace onezeroone {
enum Mode : opxy::u32 { SquareDownOne, SquareDownTwo, PulseDownTwo };
inline Mode mode(opxy::i32 word) {
    return static_cast<Mode>(((static_cast<opxy::u32>(word) >> 16) * 3u) >> 15);
}
inline bool vcaIsEnv(opxy::i32 word) { return word >= 0x40000000; }
}
