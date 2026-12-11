// Dungeon Craft player display, GPL-2.0-or-later.
#pragma once

#include <windows.h>

// The same physical-pixel rectangle drives presentation and input.
RECT PlayerDisplayViewport(HWND window, int logicalWidth, int logicalHeight);
bool PlayerDisplayToGame(HWND window, POINT &clientPoint);
bool PlayerDisplaySmooth();

namespace PlayerDisplay
{
  void Start(HWND window, bool forceWindowed);
  void Settings(HWND window);
  void ToggleFullscreen(HWND window);
  void RememberWindow(HWND window);
  void DisplayChanged(HWND window, const RECT *suggested);
  void Close(HWND window);
}
