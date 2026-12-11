// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
struct SDL_Surface;

// The player keys pixels by RGB, including pixels with zero or partial PNG alpha.
// Caller owns the returned SDL_PIXELFORMAT_XRGB8888 surface.
SDL_Surface* LoadPlayerImage(const char* filename);
