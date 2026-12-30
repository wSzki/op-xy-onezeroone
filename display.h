// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/ui/MachineScreen.hpp>
#include <opxy/ui/PageHeader.hpp>

namespace onezeroone {
using Frame = opxy::draw::Frame<0, 0, 54, 16, 2>;
struct DisplayState { opxy::draw::PageHeader header; };
}
