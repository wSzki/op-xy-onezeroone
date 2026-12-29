// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/types.hpp>
namespace onezeroone {
inline opxy::u32 choice(opxy::i32 word) {
    return ((static_cast<opxy::u32>(word) >> 16) * 3u) >> 15;
}
inline bool vcaIsEnv(opxy::i32 word) { return word >= 0x40000000; }
}
