// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <array>

struct SDL_Surface;
class PlayerSurface;
class PlayerScreen;

// One byte of game text corresponds to one separately measured Windows glyph.
class PlayerFont {
public:
    PlayerFont(PlayerScreen*, const LOGFONTA* description, int foreground, int key,
               int background, int memory);
    PlayerFont(PlayerScreen*, const char* face, int height, int foreground, int key,
               int background, int weight, int memory);
    ~PlayerFont();
    PlayerFont(const PlayerFont&) = delete;
    PlayerFont& operator=(const PlayerFont&) = delete;

    int GetCharacterWidth(char ch) const;
    int GetCharacterHeight(char ch) const;
    int GetTextWidth(const char* text, int length = -1) const;
    HRESULT Draw(int x, int y, const char* text, PlayerSurface* target, int length = -1);
    HRESULT DrawTrans(int x, int y, const char* text, PlayerSurface* target, int length = -1);
    bool Valid() const { return atlas_ != nullptr; }
    int m_MaxCharWidth = 0;
    int m_MaxCharHeight = 0;
private:
    void Build(const LOGFONTA& font, COLORREF foreground, COLORREF key, COLORREF background);
    HRESULT Blit(int x, int y, const char* text, PlayerSurface* target, int length, bool keyed);
    std::array<SIZE, 256> metrics_{};
    SDL_Surface* atlas_ = nullptr;
    unsigned keyPixel_ = 0;
    bool keyed_ = false;
};
