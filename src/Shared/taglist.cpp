// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "Taglist.h"

#include <algorithm>
#include <climits>
#include <stdexcept>

TAG_LIST::TAG_LIST(int capacity)
{
    if (capacity < 0)
        throw std::invalid_argument("Negative path capacity");
    occupied_.resize(capacity == 0 ? 64 : capacity);
}

void TAG_LIST::Clear()
{
    std::fill(occupied_.begin(), occupied_.end(), 0);
    searchStart_ = 0;
    nextSet_ = 0;
}

void TAG_LIST::Set(int slot)
{
    if (slot >= 0 && slot < static_cast<int>(occupied_.size()))
        occupied_[slot] = 1;
}

void TAG_LIST::Clear(int slot)
{
    if (slot >= 0 && slot < static_cast<int>(occupied_.size()))
    {
        occupied_[slot] = 0;
        // Path IDs historically prefer the first available slot in the
        // group of eight most recently released, then search forward.
        searchStart_ = slot - slot % 8;
    }
}

int TAG_LIST::Get(int slot) const
{
    return slot >= 0 && slot < static_cast<int>(occupied_.size()) && occupied_[slot];
}

int TAG_LIST::FindOpenTag()
{
    const auto start = occupied_.begin() + searchStart_;
    auto free = std::find(start, occupied_.end(), 0);
    if (free == occupied_.end())
    {
        free = std::find(occupied_.begin(), start, 0);
        if (free == start)
            return -1;
    }
    const int index = static_cast<int>(free - occupied_.begin());
    searchStart_ = index - index % 8;
    return index;
}

int TAG_LIST::CountSet() const
{
    return static_cast<int>(std::count(occupied_.begin(), occupied_.end(), 1));
}

int TAG_LIST::FindFirstSet()
{
    nextSet_ = 0;
    return FindNextSet();
}

int TAG_LIST::FindNextSet()
{
    auto it = std::find(occupied_.begin() + nextSet_, occupied_.end(), 1);
    nextSet_ = static_cast<int>(it - occupied_.begin());
    if (it == occupied_.end())
        return -1;
    return nextSet_++;
}

TAG_LIST_2D::TAG_LIST_2D(int width, int height) : width_(width), height_(height)
{
    if (width < 0 || height < 0 || (height != 0 && width > INT_MAX / height))
        throw std::invalid_argument("Invalid visited grid dimensions");
    const int cells = width * height;
    // The historical zero-area constructor reserved the default 64 cells.
    bytes_.resize((cells == 0 ? 64 : cells) / 8 + 1);
}

bool TAG_LIST_2D::contains(int x, int y) const
{
    return x >= 0 && y >= 0 && x < width_ && y < height_;
}

int TAG_LIST_2D::Get(int x, int y) const
{
    if (!contains(x, y))
        return 1;
    const int index = y * width_ + x;
    return (bytes_[index / 8] >> (index % 8)) & 1;
}

void TAG_LIST_2D::Set(int x, int y)
{
    if (contains(x, y))
    {
        const int index = y * width_ + x;
        bytes_[index / 8] |= static_cast<unsigned char>(1u << (index % 8));
    }
}

void TAG_LIST_2D::Clear(int x, int y)
{
    if (contains(x, y))
    {
        const int index = y * width_ + x;
        bytes_[index / 8] &= static_cast<unsigned char>(~(1u << (index % 8)));
    }
}

void TAG_LIST_2D::Clear()
{
    std::fill(bytes_.begin(), bytes_.end(), 0);
}
