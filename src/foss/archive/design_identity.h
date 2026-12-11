// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

struct DesignIdentity {
    double version = 0;
    std::uint32_t signature = 0;
};

// Match the native exclusive read lease while calculating both fields from
// one open version of game.dat. The output is committed after a complete read.
bool ReadDesignIdentity(const char* path, DesignIdentity& identity);
