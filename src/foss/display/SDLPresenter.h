// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdint.h>

// C ABI between the Win32 player and its optional SDL3 runtime. No C++ objects,
// heap allocations or exception handling cross the compiler/runtime boundary.
struct DCFrameV1 {
    const void *pixels; // Top-down XRGB8888. The caller owns these bytes.
    int width, height, pitch;
    int clientWidth, clientHeight;
    int left, top, viewportWidth, viewportHeight;
    int smooth;
};

struct DCOutputV1 {
    const void *pixels; // Valid until the next render or destruction.
    int pitch;
};

#if defined(DC_FOSS_GRAPHICS)
#define DC_SDL_API extern "C"
#elif defined(DC_SDL_IMPLEMENTATION)
#define DC_SDL_API extern "C" __declspec(dllexport)
#else
#define DC_SDL_API extern "C" __declspec(dllimport)
#endif

DC_SDL_API void * __cdecl dc_sdl_create_v1();
DC_SDL_API void __cdecl dc_sdl_destroy_v1(void *presenter);
DC_SDL_API int __cdecl dc_sdl_render_v1(void *presenter, const DCFrameV1 *frame,
                                        DCOutputV1 *output);
DC_SDL_API const char * __cdecl dc_sdl_error_v1();
