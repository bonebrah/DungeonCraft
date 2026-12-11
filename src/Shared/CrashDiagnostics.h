// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdio>

namespace crash_diagnostics {
// Install once from the application's entry point. The supplied name is a filename stem.
void Install(const wchar_t* application);
void WriteCurrentStack(std::FILE* stream);
}
