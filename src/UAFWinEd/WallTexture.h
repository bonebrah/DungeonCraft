// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once


#include "../foss/compat/OpenPlatform.h"



#include <vector>

namespace WallTexture
{
  // Top-down, straight-alpha BGRA, including input images with fractional alpha.
  struct Pixel { BYTE b, g, r, a; };
  struct Image
  {
    int width = 0, height = 0;
    std::vector<Pixel> pixels;
  };
  struct Settings
  {
    double repeatX = 1, repeatY = 1, scale = 1, offsetX = 0, offsetY = 0;
    double darkening = 0; // 0..1, fraction removed at the far plane
    bool preserveAspect = true, smooth = false;
  };
  struct Format
  {
    int index = 0, width = 0, height = 0, viewportWidth = 0, viewportHeight = 0;
    CString name;
    RECT rects[16] = {};
    POINT offsets[16] = {}, squares[15] = {};
    int top[4] = {}, bottom[4] = {}; // viewport, near, middle, far
  };
  std::vector<Format> ActiveFormats();
  bool LoadPng(const CString &path, Image &image, CString &error);
  bool Generate(const Image &texture, const Format &format, const Settings &settings,
                Image &sheet, CString &error);
  void CorridorPreview(const Image &sheet, const Format &format, Image &view);
  bool WriteNewPng(const CString &path, const Image &image, CString &error);
  bool IsGeneratedPng(const CString &path);
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
