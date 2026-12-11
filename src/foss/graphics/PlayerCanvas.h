// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "PlayerGraphics.h"
#include "../display/SDLPresenter.h"
#include <SDL3/SDL_surface.h>

// The window, input transform and preferences belong to PlayerDisplay. SDL
// owns the logical surfaces and scales the composed game image. Printing the
// window uses the same output path as ordinary gameplay.
class PlayerFrame {
public:
  PlayerFrame() : presenter_(nullptr), reported_(false), failed_(false) {}
  ~PlayerFrame() { dc_sdl_destroy_v1(presenter_); }

  bool Create(PlayerScreen* screen, int width, int height) {
    presenter_ = dc_sdl_create_v1();
    return presenter_ && SUCCEEDED(composite_.Create(screen, width, height, 0));
  }

  void Paint(HWND window, HDC target, PlayerSurface* front, PlayerSprite* cursor) {
    if (failed_) return;
    RECT client;
    if (!GetClientRect(window, &client) || IsRectEmpty(&client)) return;
    const RECT view = PlayerDisplayViewport(window, front->GetWidth(), front->GetHeight());
    if (IsRectEmpty(&view)) return;

    PlayerSurface* image = front;
    POINT at;
    if (cursor && MouseRender.GetPosition(at)) {
      HRESULT hr=cursor->ComposeCursor(*front,composite_,at);
      if (FAILED(hr)) {
        Fail(window);
        return;
      }
      if (hr==S_OK) image = &composite_;
    }

    SDL_Surface* source = image->Pixels();
    const DCFrameV1 frame = {source->pixels, source->w, source->h, source->pitch,
      client.right, client.bottom, view.left, view.top, view.right - view.left,
      view.bottom - view.top, PlayerDisplaySmooth() ? 1 : 0};
    DCOutputV1 output = {};
    if (!dc_sdl_render_v1(presenter_, &frame, &output)) {
      Fail(window);
      return;
    }
    HDC destination = target ? target : ::GetDC(window);
    if (!destination) return;
    BITMAPINFO bitmap = {};
    bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth = output.pitch / 4;
    bitmap.bmiHeader.biHeight = -client.bottom;
    bitmap.bmiHeader.biPlanes = 1;
    bitmap.bmiHeader.biBitCount = 32;
    bitmap.bmiHeader.biCompression = BI_RGB;
    int lines = SetDIBitsToDevice(destination, 0, 0, client.right, client.bottom, 0, 0, 0,
                                 client.bottom, output.pixels, &bitmap, DIB_RGB_COLORS);
    if (!target) ::ReleaseDC(window, destination);
    // A fully clipped paint can accept zero lines.
    if (lines && !reported_) {
      WriteDebugString("SDL3 player graphics active (in-game surfaces, sprites and fonts).\n");
      WriteDebugString("SDL3 surface presenter active (ABI 1).\n");
      reported_ = true;
    }
  }

private:
  void Fail(HWND window) {
    failed_ = true;
    WriteDebugString("SDL3 player rendering failed: %s\n", dc_sdl_error_v1());
    MessageBoxA(window, "SDL3 could not render the game. See UafErr_Engine.txt for details.",
                "Dungeon Craft player", MB_OK | MB_ICONERROR);
    PostMessage(window, WM_CLOSE, 0, 0);
  }

  PlayerSurface composite_;
  void* presenter_;
  bool reported_, failed_;
};
