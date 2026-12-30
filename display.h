// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <opxy/ui/ExtendedFrame.hpp>
#include <opxy/ui/MachineScreen.hpp>
#include <opxy/ui/PageHeader.hpp>

namespace onezeroone {
using Frame = opxy::draw::ExtendedFrame<0, 0, 52, 16, 2, false>;
struct DisplayState { opxy::draw::PageHeader header; };
}
