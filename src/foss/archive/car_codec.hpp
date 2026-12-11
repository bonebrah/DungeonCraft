// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dc { namespace archive {
using Bytes = std::vector<std::uint8_t>;
// Fixed-width 13-bit stream. The caller handles envelopes and string records.
Bytes decode_car(const Bytes& file, std::size_t offset, std::size_t limit);
Bytes encode_car(const Bytes& plain);
} }
