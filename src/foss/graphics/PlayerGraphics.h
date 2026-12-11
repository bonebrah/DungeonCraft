// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <string>
#include <SDL3/SDL_surface.h>

class PlayerScreen;

enum PlayerBlitMode {
  DC_BlitOpaque, DC_BlitKeyed, DC_BlitOpaqueMirror, DC_BlitKeyedMirror,
  DC_BlitOpaqueStretch, DC_BlitKeyedStretch, DC_BlitKeyedAlpha
};

class PlayerSurface {
public:
  PlayerSurface();
  ~PlayerSurface();
  PlayerSurface(const PlayerSurface&) = delete;
  PlayerSurface& operator=(const PlayerSurface&) = delete;

  HRESULT Create(PlayerScreen*, int width, int height, DWORD);
  HRESULT Create(PlayerScreen*, const char* filename, DWORD);
  // Borrowed surface. Valid until Create or destruction; the caller does not free it.
  SDL_Surface* Pixels() const { return pixels_; }
  int GetWidth() const { return pixels_ ? pixels_->w : 0; }
  int GetHeight() const { return pixels_ ? pixels_->h : 0; }
  int GetColorBits() const { return 32; }
  LONG GetSurfaceId() const { return id_; }
  char* GetFileName(char* dest, int capacity) const;
  HRESULT Restore() const { return pixels_ ? S_OK : E_FAIL; }
  void SetClipRect(const RECT* area);
  DWORD GetPixel(int x, int y) const;
  HRESULT Lock();
  void UnLock();
  HRESULT SetColorKey();
  HRESULT SetColorKey(DWORD rgb);
  DWORD GetColorKey() const { return key_; }
  HRESULT Fill(DWORD rgb);
  HRESULT FillRect(int left, int top, int right, int bottom, DWORD rgb);
  HDC GetDC();
  void ReleaseDC();
  HRESULT TextXY(int x, int y, COLORREF color, const char* text);
  HRESULT SaveAsBMP(const char* file) const;
  HRESULT CopyFullTo(PlayerSurface& destination) const;

  HRESULT DrawBlk(PlayerSurface* dst, int x, int y, const RECT* src = nullptr);
  HRESULT DrawTrans(PlayerSurface* dst, int x, int y, const RECT* src = nullptr);
  HRESULT DrawBlkHFlip(PlayerSurface* dst, int x, int y, const RECT* src);
  HRESULT DrawTransHFlip(PlayerSurface* dst, int x, int y, const RECT* src);
  HRESULT DrawBlkStretched(PlayerSurface* dst, int x, int y, const RECT* src, int w, int h);
  HRESULT DrawTransStretched(PlayerSurface* dst, int x, int y, const RECT* src, int w, int h);
  HRESULT DrawBlkShadow(PlayerSurface* dst, int x, int y, const RECT* src, WORD level);
  HRESULT DrawTransShadow(PlayerSurface* dst, int x, int y, const RECT* src, WORD level);
  HRESULT DrawBlkAlpha(PlayerSurface* dst, int x, int y, const RECT* src, WORD level);
  HRESULT DrawTransAlpha(PlayerSurface* dst, int x, int y, const RECT* src, WORD level);
private:
  enum class Blend { copy, mirror, alpha, shadow };
  HRESULT Blit(PlayerSurface* target, int x, int y, const RECT* area, bool keyed,
               Blend mode, int level = 256, int width = -1, int height = -1);
  HRESULT Adopt(SDL_Surface* owned);
  void DiscardDC();
  SDL_Surface* pixels_ = nullptr;
  DWORD key_ = 0;
  LONG id_;
  std::string filename_;
  HDC dc_ = nullptr;
  HBITMAP bitmap_ = nullptr;
  HGDIOBJ previous_ = nullptr;
  void* dibPixels_ = nullptr;
  unsigned dcDepth_ = 0;
};

class PlayerTile : public PlayerSurface {
public:
  int GetBlockWidth() const { return m_BlockWidth; }
  int GetBlockHeight() const { return m_BlockHeight; }
  int GetBlockCount() const { return m_BlockNum; }
  // Existing adventure loading corrects these dimensions for single-frame sheets.
  int m_BlockWidth = 0, m_BlockHeight = 0, m_BlockX = 0, m_BlockY = 0, m_BlockNum = 0;
};

class PlayerSprite {
public:
  HRESULT Create(PlayerScreen*, const char* file, int width, int height, int frames, DWORD);
  PlayerTile* GetTile() { return &tile_; }
  void SetType(int type) { type_ = type; }
  int GetType() const { return type_; }
  int GetFrame() const { return frame_; }
  void SetFrame(int frame) { frame_ = frame; }
  HRESULT SetColorKey() { return tile_.SetColorKey(); }
  void SetPos(int x, int y) { x_ = x; y_ = y; }
  void SetStretchWidth(int w) { stretchW_ = w; }
  void SetStretchHeight(int h) { stretchH_ = h; }
  void SetAlphaValue(WORD value) { alpha_ = value; }
  HRESULT Draw(PlayerSurface* dst, int cameraX, int cameraY, int mode);
  HRESULT ComposeCursor(const PlayerSurface& front, PlayerSurface& output, POINT at);
  HRESULT Blit(PlayerSurface* dst, const RECT* source, const RECT* dest, int mode);
private:
  PlayerTile tile_;
  int x_ = 0, y_ = 0, type_ = 0, frame_ = 0, stretchW_ = 0, stretchH_ = 0;
  WORD alpha_ = 256;
};

class PlayerScreen {
public:
  void SetWindowPresenter(void (*paint)(void*), void* context) { paint_ = paint; context_ = context; }
  HRESULT CreateWindowed(HWND window, int width, int height, BOOL);
  HRESULT CreateFullScreen(HWND window, int w, int h, int) { return CreateWindowed(window,w,h,FALSE); }
  BOOL CheckIfVideoModeExists(int w, int h, int) const { return w > 0 && h > 0; }
  void CreateBackBufferInVRAM(BOOL) {}
  HRESULT Flip(BOOL, BOOL, BOOL);
  HRESULT FadeToSource(WORD milliseconds);
  HRESULT FadeToBlack(WORD milliseconds);
  PlayerSurface* GetFront() { return &front_; }
  PlayerSurface* GetBack() { return &back_; }
  HWND GetWindowHandle() const { return window_; }
  HRESULT Restore() const { return front_.Restore(); }
private:
  PlayerSurface front_, back_;
  HWND window_ = nullptr;
  void (*paint_)(void*) = nullptr;
  void* context_ = nullptr;
};
