// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "WallTexture.h"

namespace GeneratedWallArt
{
  // Returns a private import path with the same leaf as the final resource.
  bool Create(CDialog &owner, const WallTexture::Image &image, const CString &leaf,
              int slot, int layer, CString &path, CString &error);
  bool ValidateStaged(CString &error);
  void PortableLevelReferences();
  void Published();
  size_t Mark();
  void Rewind(size_t mark);
  void Discard();
}
