// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#define DC_SDL_IMPLEMENTATION
#include "SDLPresenter.h"
#include <SDL3/SDL.h>
#include <climits>
#include <cstring>
#include <memory>
#include <new>

namespace {
// Bilinear sampling uses pixel centers. Clamp both taps at the canvas edges.
struct LinearSample {
    int first, second;
    unsigned weight;
};

LinearSample linearSample(int position, int from, int to) {
    const int64_t denominator = int64_t(to) * 2;
    const int64_t distance = (int64_t(position) * 2 + 1) * from - to;
    if (distance <= 0) return {0, 0, 0};
    const auto index = static_cast<int>(distance / denominator);
    if (index >= from - 1) return {from - 1, from - 1, 0};
    const auto weight = static_cast<unsigned>(((distance % denominator) * 256 + to) / denominator);
    return {index, index + 1, weight};
}

// The two separated byte lanes fit in 16 bits each throughout the weighted sum.
uint32_t blend(uint32_t a, uint32_t b, unsigned weight) {
    constexpr uint32_t rb = 0xff00ff, g = 0xff00;
    const unsigned inverse = 256 - weight;
    return ((((a & rb) * inverse + (b & rb) * weight + 0x800080) >> 8) & rb) |
           ((((a & g) * inverse + (b & g) * weight + 0x8000) >> 8) & g);
}

struct Presenter {
    SDL_Surface *source = nullptr;
    SDL_Surface *client = nullptr;
    std::unique_ptr<LinearSample[]> horizontal;
    std::unique_ptr<uint32_t[]> scanlines;
    int sourceWidth = 0, scaledWidth = 0;

    ~Presenter() {
        SDL_DestroySurface(source);
        SDL_DestroySurface(client);
    }

    bool scaleSmooth(const SDL_Rect &view) {
        // The pinned SDL 3.4.22 x86 software linear blit can fault on a normal
        // resized game window. Sample our XRGB8888 canvas into the same client
        // surface, preserving its row pitch and the surrounding letterbox.
        if (view.w == source->w && view.h == source->h)
            return SDL_BlitSurface(source, nullptr, client, &view);
        if (scaledWidth != view.w || sourceWidth != source->w) {
            if (size_t(view.w) > size_t(INT_MAX) / sizeof(LinearSample))
                return SDL_SetError("Scaled viewport too wide");
            horizontal.reset(new (std::nothrow) LinearSample[view.w]);
            scanlines.reset(new (std::nothrow) uint32_t[size_t(view.w) * 2]);
            if (!horizontal || !scanlines) {
                scaledWidth = 0;
                return SDL_SetError("Out of memory scaling player frame");
            }
            sourceWidth = source->w;
            scaledWidth = view.w;
            for (int x = 0; x < view.w; ++x) horizontal[x] = linearSample(x, sourceWidth, view.w);
        }
        const auto *pixels = static_cast<const uint8_t *>(source->pixels);
        // Neighboring output rows reuse the same source rows when upscaling.
        // A two-line cache also keeps the vertical blend contiguous.
        int rowIDs[] = {-1, -1};
        auto sampleRow = [&](int index) {
            const unsigned slot = unsigned(index) % 2;
            auto *line = scanlines.get() + slot * size_t(view.w);
            if (rowIDs[slot] != index) {
                const auto *raw = reinterpret_cast<const uint32_t *>(pixels + size_t(index) * source->pitch);
                for (int x = 0; x < view.w; ++x) {
                    const auto &sx = horizontal[x];
                    line[x] = blend(raw[sx.first], raw[sx.second], sx.weight);
                }
                rowIDs[slot] = index;
            }
            return line;
        };
        for (int y = 0; y < view.h; ++y) {
            const auto sy = linearSample(y, source->h, view.h);
            const auto *top = sampleRow(sy.first);
            const auto *bottom = sampleRow(sy.second);
            auto *row = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(client->pixels) +
                size_t(view.y + y) * client->pitch) + view.x;
            for (int x = 0; x < view.w; ++x)
                row[x] = blend(top[x], bottom[x], sy.weight);
        }
        return true;
    }

    bool prepare(const DCFrameV1 &f) {
        if (!source || source->pixels != f.pixels || source->pitch != f.pitch ||
            source->w != f.width || source->h != f.height) {
            SDL_DestroySurface(source);
            source = SDL_CreateSurfaceFrom(f.width, f.height, SDL_PIXELFORMAT_XRGB8888,
                                           const_cast<void *>(f.pixels), f.pitch);
            if (!source) return false;
        }
        if (!client || client->w != f.clientWidth || client->h != f.clientHeight) {
            SDL_DestroySurface(client);
            client = SDL_CreateSurface(f.clientWidth, f.clientHeight, SDL_PIXELFORMAT_XRGB8888);
        }
        return client != nullptr;
    }
};

// The player's inverse mouse transform uses floor(x * source / destination).
// SDL's general-purpose nearest scaler samples pixel centers. Use the same
// cell boundaries as input when either display dimension has a fractional scale.
void scaleForMouse(const SDL_Surface *source, SDL_Surface *client, const SDL_Rect &view) {
    for (int y = 0; y < view.h; ++y) {
        const int sy = static_cast<int>(static_cast<int64_t>(y) * source->h / view.h);
        const auto *src = reinterpret_cast<const uint32_t *>(
            static_cast<const uint8_t *>(source->pixels) + static_cast<size_t>(sy) * source->pitch);
        auto *dst = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(client->pixels) +
            static_cast<size_t>(view.y + y) * client->pitch) + view.x;
        for (int x = 0; x < view.w; ++x) {
            const int sx = static_cast<int>(static_cast<int64_t>(x) * source->w / view.w);
            dst[x] = src[sx];
        }
    }
}
}

void * __cdecl dc_sdl_create_v1() {
    auto *state = new (std::nothrow) Presenter;
    if (!state) SDL_SetError("Out of memory creating the player presenter");
    return state;
}

void __cdecl dc_sdl_destroy_v1(void *state) {
    delete static_cast<Presenter *>(state);
}

const char * __cdecl dc_sdl_error_v1() {
    return SDL_GetError();
}

int __cdecl dc_sdl_render_v1(void *state, const DCFrameV1 *f, DCOutputV1 *output) {
    if (output) *output = {};
    if (!state || !f || !output || !f->pixels || f->width <= 0 || f->height <= 0 ||
        f->width > INT_MAX / 4 || f->pitch < f->width * 4 || f->pitch % 4 ||
        reinterpret_cast<uintptr_t>(f->pixels) % alignof(uint32_t) ||
        f->clientWidth <= 0 || f->clientHeight <= 0 || f->clientWidth > INT_MAX / 4 ||
        f->left < 0 || f->top < 0 || f->viewportWidth <= 0 || f->viewportHeight <= 0 ||
        f->left > f->clientWidth - f->viewportWidth || f->top > f->clientHeight - f->viewportHeight ||
        static_cast<size_t>(f->height) > SIZE_MAX / static_cast<size_t>(f->pitch)) {
        SDL_SetError("Invalid player frame, pitch or viewport");
        return 0;
    }
    auto *p = static_cast<Presenter *>(state);
    if (!p->prepare(*f)) return 0;
    const SDL_Rect view{f->left, f->top, f->viewportWidth, f->viewportHeight};
    if ((f->viewportWidth != f->clientWidth || f->viewportHeight != f->clientHeight) &&
        !SDL_FillSurfaceRect(p->client, nullptr, 0)) return 0;
    if (f->smooth) {
        if (!p->scaleSmooth(view)) return 0;
    } else if (view.w % f->width || view.h % f->height) {
        scaleForMouse(p->source, p->client, view);
    } else if (!SDL_BlitSurfaceScaled(p->source, nullptr, p->client, &view, SDL_SCALEMODE_NEAREST)) {
        return 0;
    }
    output->pixels = p->client->pixels;
    output->pitch = p->client->pitch;
    return 1;
}
