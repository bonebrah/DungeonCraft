// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>

namespace interface_frame {

// Source and logical destination are half-open and always have the same size.
struct Strip {
  RECT src;
  RECT dst;

  bool coversWidth(const Strip& post) const {
    return dst.bottom > dst.top && dst.right > dst.left &&
           dst.left <= post.dst.left && dst.right >= post.dst.right;
  }

  // The horizontal artwork owns a joined end. Keep the texture phase of the
  // surviving pixels. Detached strips and deliberate through-posts stay intact.
  void join(const Strip& upper, const Strip& lower, bool stopAtLower = false) {
    if (upper.coversWidth(*this) && dst.top >= upper.dst.top && dst.top < upper.dst.bottom) {
      const LONG end = dst.bottom < upper.dst.bottom ? dst.bottom : upper.dst.bottom;
      src.top += end - dst.top;
      dst.top = end;
    }
    if (lower.coversWidth(*this) && dst.top < lower.dst.top && dst.bottom > lower.dst.top &&
        (stopAtLower || dst.bottom <= lower.dst.bottom)) {
      src.bottom -= dst.bottom - lower.dst.top;
      dst.bottom = lower.dst.top;
    }
  }
};

// Clip the source and destination together before submitting WORD coordinates
// to the legacy graphics interface. Use wide arithmetic for external config values.
inline bool clipAxis(LONG& first, LONG& last, LONG at, LONG pixels, LONG canvas,
                     LONG& from, LONG& to) {
  const long long offset = static_cast<long long>(at) - first;
  long long lo = first, hi = last;
  if (lo < 0) lo = 0;
  if (lo < -offset) lo = -offset;
  if (hi > pixels) hi = pixels;
  if (hi > canvas - offset) hi = canvas - offset;
  if (hi <= lo) return false;
  first = static_cast<LONG>(lo);
  last = static_cast<LONG>(hi);
  from = static_cast<LONG>(offset + lo);
  to = static_cast<LONG>(offset + hi);
  return true;
}

inline Strip place(RECT src, LONG x, LONG y, SIZE bitmap, SIZE canvas) {
  Strip result = {src, {}};
  if (!clipAxis(result.src.left, result.src.right, x, bitmap.cx, canvas.cx,
                result.dst.left, result.dst.right) ||
      !clipAxis(result.src.top, result.src.bottom, y, bitmap.cy, canvas.cy,
                result.dst.top, result.dst.bottom)) return {};
  return result;
}

} // namespace interface_frame
