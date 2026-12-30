// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/core/Types.hpp>
namespace onezeroone {
enum Mode : opxy::u32 { High, Low, SquareDownOne, SquareDownTwo, PulseDownTwo };
inline Mode mode(opxy::i32 word) {
    return static_cast<Mode>(((static_cast<opxy::u32>(word) >> 16) * 5u) >> 15);
}
inline opxy::u32 subType(Mode m) {
    return m <= SquareDownOne ? 0u : m - SquareDownOne;
}
inline bool vcaIsEnv(opxy::i32 word) { return word >= 0x40000000; }
}
