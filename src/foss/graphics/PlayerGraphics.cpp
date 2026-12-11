// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "PlayerGraphics.h"
#include "PlayerImage.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {
using SurfaceOwner = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
std::atomic<LONG> nextId{1};

Uint32* row(SDL_Surface* image, int y) {
  return reinterpret_cast<Uint32*>(static_cast<Uint8*>(image->pixels) + static_cast<size_t>(y) * image->pitch);
}

SDL_Rect region(const RECT* src, int w, int h) {
  return src ? SDL_Rect{src->left, src->top, src->right-src->left, src->bottom-src->top} : SDL_Rect{0,0,w,h};
}

// Match the original Windows raster sample grid. Enlargement uses pixel
// centers, with exact horizontal ties selecting the left pixel and vertical
// ties the lower one. Reduction starts at the middle of the first whole
// source span, rounding the subsequent offsets to the nearest pixel.
int sampleAxis(int index, int source, int destination, bool vertical) {
  if (source == destination) return index;
  const int64_t twice = 2LL * destination;
  if (source < destination)
    return static_cast<int>(((2LL*index+1)*source-(vertical ? 0 : 1))/twice);
  return (source/destination)/2 + static_cast<int>((2LL*index*source+destination)/twice);
}

// Native animation amounts use 256 for full intensity and 128 for one half.
Uint32 mix(Uint32 from, Uint32 to, unsigned weight) {
  Uint32 result = 0;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    unsigned a = (from >> shift) & 255, b = (to >> shift) & 255;
    result |= ((a * (256-weight) + b * weight) >> 8) << shift;
  }
  return result;
}
}

PlayerSurface::PlayerSurface() : id_(nextId.fetch_add(1)) {}
PlayerSurface::~PlayerSurface() {
  DiscardDC();
  SDL_DestroySurface(pixels_);
}

void PlayerSurface::DiscardDC() {
  if (dc_ && previous_) SelectObject(dc_, previous_);
  if (dc_) DeleteDC(dc_);
  if (bitmap_) DeleteObject(bitmap_);
  dc_ = nullptr;
  bitmap_ = nullptr;
  previous_ = nullptr;
  dibPixels_ = nullptr;
  dcDepth_ = 0;
}

HRESULT PlayerSurface::Adopt(SDL_Surface* owned) {
  SurfaceOwner image(owned, SDL_DestroySurface);
  if (!image) return E_FAIL;
  if (image->format != SDL_PIXELFORMAT_XRGB8888) {
    SurfaceOwner converted(SDL_ConvertSurface(image.get(), SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface);
    if (!converted) return E_FAIL;
    image.swap(converted);
  }
  if (!SDL_SetSurfaceBlendMode(image.get(), SDL_BLENDMODE_NONE) ||
      !SDL_SetSurfaceColorKey(image.get(), false, 0)) return E_FAIL;
  DiscardDC();
  SDL_DestroySurface(pixels_);
  pixels_ = image.release();
  key_ = 0;
  return S_OK;
}

HRESULT PlayerSurface::Create(PlayerScreen*, int w, int h, DWORD) {
  if (w <= 0 || h <= 0) return E_INVALIDARG;
  auto result = Adopt(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888));
  if (SUCCEEDED(result)) filename_.clear();
  return result;
}

HRESULT PlayerSurface::Create(PlayerScreen*, const char* name, DWORD) {
  if (!name || !*name) return E_INVALIDARG;
  auto result = Adopt(LoadPlayerImage(name));
  if (SUCCEEDED(result)) filename_ = name;
  return result;
}

char* PlayerSurface::GetFileName(char* dest, int capacity) const {
  if (!dest || capacity <= 0 || filename_.size() >= static_cast<unsigned>(capacity)) return nullptr;
  std::memcpy(dest, filename_.c_str(), filename_.size()+1);
  return dest;
}

void PlayerSurface::SetClipRect(const RECT* area) {
  if (!pixels_) return;
  const SDL_Rect bounds = region(area, GetWidth(), GetHeight());
  SDL_SetSurfaceClipRect(pixels_, &bounds);
}

DWORD PlayerSurface::GetPixel(int x, int y) const {
  if (!pixels_ || x < 0 || y < 0 || x >= GetWidth() || y >= GetHeight()) return 0;
  return row(pixels_, y)[x] & 0xffffff;
}
HRESULT PlayerSurface::Lock() { return pixels_ && SDL_LockSurface(pixels_) ? S_OK : E_FAIL; }
void PlayerSurface::UnLock() { if (pixels_) SDL_UnlockSurface(pixels_); }
HRESULT PlayerSurface::SetColorKey() { return SetColorKey(GetPixel(0,0)); }
HRESULT PlayerSurface::SetColorKey(DWORD rgb) {
  key_ = rgb & 0xffffff;
  return pixels_ ? S_OK : E_FAIL;
}
HRESULT PlayerSurface::Fill(DWORD rgb) {
  if (!pixels_) return E_FAIL;
  SDL_Rect clip;
  if (!SDL_GetSurfaceClipRect(pixels_,&clip)) return E_FAIL;
  SDL_SetSurfaceClipRect(pixels_,nullptr);
  const bool ok = SDL_FillSurfaceRect(pixels_,nullptr,rgb & 0xffffff);
  SDL_SetSurfaceClipRect(pixels_,&clip);
  return ok ? S_OK : E_FAIL;
}
HRESULT PlayerSurface::FillRect(int x, int y, int right, int bottom, DWORD rgb) {
  SDL_Rect r = {x, y, right-x, bottom-y};
  return pixels_ && SDL_FillSurfaceRect(pixels_, &r, rgb & 0xffffff) ? S_OK : E_FAIL;
}

// Only callers using Win32 drawing need a DIB. The master pixel storage belongs
// to SDL. A nested DC borrow shares its current contents until the final release.
HDC PlayerSurface::GetDC() {
  if (!pixels_) return nullptr;
  if (!dc_) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = GetWidth();
    info.bmiHeader.biHeight = -GetHeight();
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    dc_ = CreateCompatibleDC(nullptr);
    if (dc_) bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &dibPixels_, nullptr, 0);
    if (bitmap_) previous_ = SelectObject(dc_, bitmap_);
    if (!dc_ || !bitmap_ || !previous_ || previous_ == HGDI_ERROR) { DiscardDC(); return nullptr; }
  }
  if (!dcDepth_) {
    const size_t bytes = static_cast<size_t>(GetWidth())*4;
    for (int y=0; y<GetHeight(); ++y)
      std::memcpy(static_cast<Uint8*>(dibPixels_) + y*bytes, row(pixels_, y), bytes);
  }
  ++dcDepth_;
  return dc_;
}

void PlayerSurface::ReleaseDC() {
  if (!dcDepth_ || --dcDepth_) return;
  GdiFlush();
  const size_t bytes = static_cast<size_t>(GetWidth())*4;
  for (int y=0; y<GetHeight(); ++y)
    std::memcpy(row(pixels_, y), static_cast<Uint8*>(dibPixels_) + y*bytes, bytes);
}

HRESULT PlayerSurface::TextXY(int x, int y, COLORREF color, const char* message) {
  if (!message) return E_INVALIDARG;
  HDC dc = GetDC();
  if (!dc) return E_FAIL;
  int previous = SaveDC(dc);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  BOOL ok = TextOutA(dc,x,y,message,static_cast<int>(std::strlen(message)));
  if (previous) RestoreDC(dc,previous);
  ReleaseDC();
  return ok ? S_OK : E_FAIL;
}

HRESULT PlayerSurface::SaveAsBMP(const char* file) const {
  return pixels_ && file && SDL_SaveBMP(pixels_, file) ? S_OK : E_FAIL;
}

HRESULT PlayerSurface::Blit(PlayerSurface* target, int x, int y, const RECT* area, bool keyed,
                            Blend mode, int level, int width, int height) {
  if (!pixels_ || !target || !target->pixels_) return E_INVALIDARG;
  SDL_Rect source = region(area, GetWidth(), GetHeight());
  SDL_Rect sourceClip;
  if (!SDL_GetSurfaceClipRect(pixels_,&sourceClip)) return E_FAIL;
  if (!SDL_GetRectIntersection(&source,&sourceClip,&source)) return S_OK;
  SDL_Rect dest = {x, y, width < 0 ? source.w : width, height < 0 ? source.h : height};
  if (source.w <= 0 || source.h <= 0 || dest.w <= 0 || dest.h <= 0) return S_OK;

  SDL_Surface* dst = target->pixels_;
  SDL_Surface* src = pixels_;
  SurfaceOwner snapshot(nullptr,SDL_DestroySurface);
  if (src == dst && (source.x != x || source.y != y || source.w != dest.w ||
                     source.h != dest.h || mode == Blend::mirror)) {
    snapshot.reset(SDL_DuplicateSurface(src));
    if (!snapshot) return E_OUTOFMEMORY;
    src = snapshot.get();
  }
  if (mode == Blend::copy && source.w == dest.w && source.h == dest.h) {
    if (!SDL_SetSurfaceColorKey(src,keyed,key_)) return E_FAIL;
    bool ok = SDL_BlitSurface(src,&source,dst,&dest);
    return ok ? S_OK : E_FAIL;
  }

  SDL_Rect clip, visible;
  if (!SDL_GetSurfaceClipRect(dst,&clip)) return E_FAIL;
  if (!SDL_GetRectIntersection(&dest,&clip,&visible)) return S_OK;
  if (mode == Blend::copy) {
    // A stretched in-game artwork operation first clips the destination, then
    // fits the selected source into that rectangle. Plain copies retain offset.
    x = visible.x;
    y = visible.y;
    dest = visible;
  }
  const unsigned weight = static_cast<unsigned>((std::max)(0,(std::min)(256,level)));
  for (int dy=visible.y; dy<visible.y+visible.h; ++dy) {
    int sy = source.y + sampleAxis(dy-y,source.h,dest.h,true);
    if (sy < 0 || sy >= src->h) continue;
    auto* in = row(src,sy);
    auto* out = row(dst,dy);
    for (int dx=visible.x; dx<visible.x+visible.w; ++dx) {
      int offset = sampleAxis(dx-x,source.w,dest.w,false);
      int sx = source.x + (mode == Blend::mirror ? source.w-1-offset : offset);
      if (sx < 0 || sx >= src->w) continue;
      Uint32 c = in[sx] & 0xffffff;
      if (keyed && c == key_) continue;
      if (mode == Blend::copy || mode == Blend::mirror) out[dx] = c;
      else if (mode == Blend::shadow) out[dx] = mix(0, out[dx], weight);
      else out[dx] = mix(c, out[dx], weight);
    }
  }
  return S_OK;
}

HRESULT PlayerSurface::DrawBlk(PlayerSurface* d,int x,int y,const RECT* s) {
  return Blit(d,x,y,s,false,Blend::copy);
}
HRESULT PlayerSurface::DrawTrans(PlayerSurface* d,int x,int y,const RECT* s) {
  return Blit(d,x,y,s,true,Blend::copy);
}
HRESULT PlayerSurface::DrawBlkHFlip(PlayerSurface* d,int x,int y,const RECT* s) {
  return Blit(d,x,y,s,false,Blend::mirror);
}
HRESULT PlayerSurface::DrawTransHFlip(PlayerSurface* d,int x,int y,const RECT* s) {
  return Blit(d,x,y,s,true,Blend::mirror);
}
HRESULT PlayerSurface::DrawBlkStretched(PlayerSurface* d,int x,int y,const RECT* s,int w,int h) {
  return Blit(d,x,y,s,false,Blend::copy,256,w,h);
}
HRESULT PlayerSurface::DrawTransStretched(PlayerSurface* d,int x,int y,const RECT* s,int w,int h) {
  return Blit(d,x,y,s,true,Blend::copy,256,w,h);
}
HRESULT PlayerSurface::DrawBlkShadow(PlayerSurface* d,int x,int y,const RECT* s,WORD level) {
  return Blit(d,x,y,s,false,Blend::shadow,level);
}
HRESULT PlayerSurface::DrawTransShadow(PlayerSurface* d,int x,int y,const RECT* s,WORD level) {
  return Blit(d,x,y,s,true,Blend::shadow,level);
}
HRESULT PlayerSurface::DrawBlkAlpha(PlayerSurface* d,int x,int y,const RECT* s,WORD level) {
  return Blit(d,x,y,s,false,Blend::alpha,level);
}
HRESULT PlayerSurface::DrawTransAlpha(PlayerSurface* d,int x,int y,const RECT* s,WORD level) {
  return Blit(d,x,y,s,true,Blend::alpha,level);
}

HRESULT PlayerSprite::Create(PlayerScreen* screen,const char* file,int w,int h,int frames,DWORD memory) {
  HRESULT hr = tile_.Create(screen,file,memory);
  if (FAILED(hr)) return hr;
  tile_.m_BlockWidth = w > 0 ? (std::min)(w,tile_.GetWidth()) : tile_.GetWidth();
  tile_.m_BlockHeight = h > 0 ? (std::min)(h,tile_.GetHeight()) : tile_.GetHeight();
  tile_.m_BlockX = tile_.GetWidth()/tile_.m_BlockWidth;
  tile_.m_BlockY = tile_.GetHeight()/tile_.m_BlockHeight;
  const int count = tile_.m_BlockX * tile_.m_BlockY;
  tile_.m_BlockNum = frames > 0 ? (std::min)(frames,count) : count;
  stretchW_ = 0;
  stretchH_ = 0;
  return S_OK;
}

HRESULT PlayerSprite::Blit(PlayerSurface* d,const RECT* s,const RECT* dest,int mode) {
  if (!s || !dest) return E_INVALIDARG;
  const int x = dest->left, y = dest->top;
  switch (mode) {
    case DC_BlitOpaque: return tile_.DrawBlk(d,x,y,s);
    case DC_BlitKeyed: return tile_.DrawTrans(d,x,y,s);
    case DC_BlitOpaqueMirror: return tile_.DrawBlkHFlip(d,x,y,s);
    case DC_BlitKeyedMirror: return tile_.DrawTransHFlip(d,x,y,s);
    case DC_BlitOpaqueStretch: return tile_.DrawBlkStretched(d,x,y,s,stretchW_,stretchH_);
    case DC_BlitKeyedStretch: return tile_.DrawTransStretched(d,x,y,s,stretchW_,stretchH_);
    case DC_BlitKeyedAlpha: return tile_.DrawTransAlpha(d,x,y,s,alpha_);
  }
  return E_INVALIDARG;
}

HRESULT PlayerSprite::Draw(PlayerSurface* dst,int cameraX,int cameraY,int mode) {
  const int w = tile_.GetBlockWidth(), h = tile_.GetBlockHeight();
  if (w <= 0 || h <= 0 || frame_ < 0) return E_INVALIDARG;
  const int columns = tile_.GetWidth()/w;
  if (columns <= 0 || frame_ >= columns*(tile_.GetHeight()/h)) return E_INVALIDARG;
  const int sx = frame_%columns*w, sy = frame_/columns*h;
  RECT src{sx,sy,sx+w,sy+h};
  const int x = x_-cameraX, y=y_-cameraY;
  RECT dest{x,y,x+stretchW_,y+stretchH_};
  return Blit(dst,&src,&dest,mode);
}

HRESULT PlayerScreen::CreateWindowed(HWND window,int w,int h,BOOL) {
  HRESULT hr = back_.Create(this,w,h,0);
  if (SUCCEEDED(hr)) hr = front_.Create(this,w,h,0);
  if (SUCCEEDED(hr)) window_ = window;
  return hr;
}

HRESULT PlayerSurface::CopyFullTo(PlayerSurface& destination) const {
  // A finished frame must include every pixel even while an adventure has
  // clipped drawing to its dungeon or tactical viewport.
  if (!pixels_ || !destination.pixels_ || GetWidth()!=destination.GetWidth() ||
      GetHeight()!=destination.GetHeight()) return E_INVALIDARG;
  if (this==&destination) return S_OK;
  SDL_Rect clip;
  if (!SDL_GetSurfaceClipRect(destination.pixels_,&clip)) return E_FAIL;
  SDL_SetSurfaceClipRect(destination.pixels_,nullptr);
  const bool copied = SDL_SetSurfaceColorKey(pixels_,false,0) &&
                      SDL_BlitSurface(pixels_,nullptr,destination.pixels_,nullptr);
  SDL_SetSurfaceClipRect(destination.pixels_,&clip);
  return copied ? S_OK : E_FAIL;
}

HRESULT PlayerSprite::ComposeCursor(const PlayerSurface& front, PlayerSurface& output, POINT at) {
  const int w=tile_.GetBlockWidth(), h=tile_.GetBlockHeight();
  const int columns=w>0 ? tile_.GetWidth()/w : 0;
  if (!columns || h<=0 || frame_<0 || frame_>=columns*(tile_.GetHeight()/h)) return S_FALSE;
  const int x=(frame_%columns)*w, y=(frame_/columns)*h;
  RECT cursorRect{x,y,x+w,y+h};
  HRESULT hr=front.CopyFullTo(output);
  return SUCCEEDED(hr) ? tile_.DrawTrans(&output,at.x,at.y,&cursorRect) : hr;
}

HRESULT PlayerScreen::Flip(BOOL,BOOL,BOOL) {
  // Keep the back buffer available for further partial updates.
  HRESULT hr = back_.CopyFullTo(front_);
  if (SUCCEEDED(hr) && paint_) paint_(context_);
  return hr;
}

HRESULT PlayerScreen::FadeToSource(WORD duration) {
  if (!duration) return Flip(FALSE,FALSE,FALSE);
  const ULONGLONG start = GetTickCount64();
  for (;;) {
    const auto elapsed = GetTickCount64()-start;
    if (elapsed >= duration) break;
    HRESULT hr=front_.Fill(0);
    if (SUCCEEDED(hr)) hr=back_.DrawBlkAlpha(&front_,0,0,nullptr,static_cast<WORD>(256-elapsed*256/duration));
    if (FAILED(hr)) return hr;
    if (paint_) paint_(context_);
    Sleep(10);
  }
  return Flip(FALSE,FALSE,FALSE);
}

HRESULT PlayerScreen::FadeToBlack(WORD duration) {
  PlayerSurface start;
  HRESULT hr = start.Create(this,front_.GetWidth(),front_.GetHeight(),0);
  if (SUCCEEDED(hr)) hr = front_.DrawBlk(&start,0,0);
  if (FAILED(hr)) return hr;
  const ULONGLONG begin = GetTickCount64();
  for (;;) {
    const auto elapsed = GetTickCount64()-begin;
    if (elapsed >= duration) break;
    hr = front_.Fill(0);
    if (SUCCEEDED(hr)) hr = start.DrawBlkAlpha(&front_,0,0,nullptr,static_cast<WORD>(elapsed*256/duration));
    if (FAILED(hr)) return hr;
    if (paint_) paint_(context_);
    Sleep(10);
  }
  hr = front_.Fill(0);
  if (SUCCEEDED(hr) && paint_) paint_(context_);
  return hr;
}
