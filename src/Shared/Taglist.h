// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <vector>

// Occupied slots in PATH_MANAGER's array. Search is a query; the caller
// reserves a slot only when it successfully obtains a path.
class TAG_LIST
{
public:
    explicit TAG_LIST(int capacity = 64);
    void Clear();
    void Set(int slot);
    void Clear(int slot);
    int Get(int slot) const;
    int FindOpenTag();
    int CountSet() const;
    int FindFirstSet();
    int FindNextSet();

private:
    std::vector<unsigned char> occupied_;
    int searchStart_ = 0;
    int nextSet_ = 0;
};

using TAGptr = TAG_LIST*;

// Save-file representation of the explored squares on one dungeon level.
// Raw reads and writes include the final byte, even on an exact byte boundary.
class TAG_LIST_2D
{
public:
    TAG_LIST_2D(int width, int height);
    int Get(int x, int y) const;
    void Set(int x, int y);
    void Clear(int x, int y);
    void Clear();
    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }
    int GetByteSize() const { return static_cast<int>(bytes_.size()); }
    unsigned char* GetBytes() { return bytes_.data(); }
    const unsigned char* GetBytes() const { return bytes_.data(); }

private:
    int width_;
    int height_;
    std::vector<unsigned char> bytes_;

    bool contains(int x, int y) const;
};
