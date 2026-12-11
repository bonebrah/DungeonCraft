// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "PlayerFont.h"
#include "PlayerGraphics.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <limits>

namespace {
// Deselect owned GDI objects before deleting them, even when a later allocation fails.
struct GlyphDC {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP metricBitmap = nullptr;
    HGDIOBJ stockBitmap = nullptr;
    HFONT font = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ oldFont = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    ~GlyphDC() {
        if (oldBitmap) SelectObject(dc, oldBitmap);
        if (stockBitmap) SelectObject(dc, stockBitmap);
        if (metricBitmap) DeleteObject(metricBitmap);
        if (oldFont) SelectObject(dc, oldFont);
        if (bitmap) DeleteObject(bitmap);
        if (font) DeleteObject(font);
        if (dc) DeleteDC(dc);
    }
};
}

PlayerFont::PlayerFont(PlayerScreen*, const LOGFONTA* font, int foreground, int key,
                       int background, int) {
    if (font) Build(*font, foreground, key, background);
}

PlayerFont::PlayerFont(PlayerScreen*, const char* face, int height, int foreground,
                       int key, int background, int weight, int) {
    LOGFONTA font{};
    font.lfHeight = height;
    font.lfWeight = weight;
    font.lfCharSet = DEFAULT_CHARSET;
    if (face) lstrcpynA(font.lfFaceName, face, LF_FACESIZE);
    Build(font, foreground, key, background);
}

void PlayerFont::Build(const LOGFONTA& description, COLORREF foreground,
                       COLORREF key, COLORREF background) {
    GlyphDC gdi;
    if (!gdi.dc) return;
    gdi.font = CreateFontIndirectA(&description);
    if (!gdi.font || !(gdi.oldFont = SelectObject(gdi.dc, gdi.font))) return;

    // A newly created memory DC contains a monochrome bitmap. Realize fonts
    // on a color DC just as they will be drawn on the logical game surface.
    BITMAPINFO sample{};
    sample.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    sample.bmiHeader.biWidth = 1;
    sample.bmiHeader.biHeight = -1;
    sample.bmiHeader.biPlanes = 1;
    sample.bmiHeader.biBitCount = 32;
    void* samplePixel = nullptr;
    gdi.metricBitmap = CreateDIBSection(gdi.dc, &sample, DIB_RGB_COLORS, &samplePixel, nullptr, 0);
    if (!gdi.metricBitmap || !(gdi.stockBitmap = SelectObject(gdi.dc, gdi.metricBitmap))) return;
    for (unsigned i = 0; i < metrics_.size(); ++i) {
        const char ch = static_cast<char>(i);
        SIZE extent{};
        if (!GetTextExtentPoint32A(gdi.dc, &ch, 1, &extent)) continue;
        // GDI treats several ANSI control bytes as formatting in a text run;
        // the game stores and indexes single-character advances for them.
        int controlAdvance;
        if (i < 32 && GetCharWidth32A(gdi.dc, i, i, &controlAdvance))
            extent.cx = controlAdvance;
        metrics_[i] = extent;
        m_MaxCharWidth = (std::max)(m_MaxCharWidth, static_cast<int>(extent.cx));
        m_MaxCharHeight = (std::max)(m_MaxCharHeight, static_cast<int>(extent.cy));
    }
    if (!m_MaxCharWidth || !m_MaxCharHeight ||
        m_MaxCharWidth > INT_MAX / 16 || m_MaxCharHeight > INT_MAX / 16) return;
    const int width = m_MaxCharWidth * 16, height = m_MaxCharHeight * 16;
    BITMAPINFO dib{};
    dib.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    dib.bmiHeader.biWidth = width;
    dib.bmiHeader.biHeight = -height;
    dib.bmiHeader.biPlanes = 1;
    dib.bmiHeader.biBitCount = 32;
    dib.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    gdi.bitmap = CreateDIBSection(gdi.dc, &dib, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!gdi.bitmap || !(gdi.oldBitmap = SelectObject(gdi.dc, gdi.bitmap))) return;
    SetTextAlign(gdi.dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    SetTextColor(gdi.dc, foreground);
    SetBkColor(gdi.dc, background);
    SetBkMode(gdi.dc, OPAQUE);
    for (unsigned i = 0; i < metrics_.size(); ++i) {
        const LONG x = (i % 16) * m_MaxCharWidth, y = (i / 16) * m_MaxCharHeight;
        const RECT area{x, y, x + metrics_[i].cx, y + metrics_[i].cy};
        const char ch = static_cast<char>(i);
        ExtTextOutA(gdi.dc, x, y, ETO_CLIPPED, &area, &ch, 1, nullptr);
    }
    GdiFlush();
    atlas_ = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888);
    if (!atlas_) return;
    for (int y = 0; y < height; ++y)
        std::memcpy(static_cast<BYTE*>(atlas_->pixels) + size_t(y) * atlas_->pitch,
                    static_cast<BYTE*>(pixels) + size_t(y) * width * 4, size_t(width) * 4);
    // The engine passes its screen-format pixel for the transparent key.
    // The foreground and background parameters above are Windows COLORREFs.
    keyPixel_ = key & 0x00ffffffu;
}

PlayerFont::~PlayerFont() { SDL_DestroySurface(atlas_); }
int PlayerFont::GetCharacterWidth(char ch) const { return metrics_[static_cast<BYTE>(ch)].cx; }
int PlayerFont::GetCharacterHeight(char ch) const { return metrics_[static_cast<BYTE>(ch)].cy; }

int PlayerFont::GetTextWidth(const char* text, int length) const {
    if (!text) return 0;
    int width = 0;
    for (int i = 0; (length < 0 || i < length) && text[i]; ++i) {
        const int advance = GetCharacterWidth(text[i]);
        if (width > INT_MAX - advance) return INT_MAX;
        width += advance;
    }
    return width;
}

HRESULT PlayerFont::Blit(int x, int y, const char* text, PlayerSurface* target,
                         int length, bool keyed) {
    if (!atlas_ || !target || !target->Pixels() || !text) return E_FAIL;
    if (keyed_ != keyed) {
        if (!SDL_SetSurfaceColorKey(atlas_, keyed, keyPixel_)) return E_FAIL;
        keyed_ = keyed;
    }
    for (int i = 0; (length < 0 || i < length) && text[i]; ++i) {
        const int index = static_cast<BYTE>(text[i]);
        SDL_Rect src{(index % 16) * m_MaxCharWidth, (index / 16) * m_MaxCharHeight,
                     metrics_[index].cx, metrics_[index].cy};
        SDL_Rect dst{x, y, src.w, src.h};
        if (!SDL_BlitSurface(atlas_, &src, target->Pixels(), &dst)) return E_FAIL;
        x += src.w;
    }
    return S_OK;
}

HRESULT PlayerFont::Draw(int x, int y, const char* text, PlayerSurface* target, int length) {
    return Blit(x, y, text, target, length, false);
}
HRESULT PlayerFont::DrawTrans(int x, int y, const char* text, PlayerSurface* target, int length) {
    return Blit(x, y, text, target, length, true);
}
