// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "car_codec.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

namespace dc::archive {
enum class Kind { design, save, level, database };

struct Info {
    Kind kind;
    double version = 0;
    bool qualified_spell_ids = false;
    std::string name;
    int level = 0, x = 0, y = 0, facing = 0;
    int days = 0, hours = 0, minutes = 0, characters = 0;
    int width = 0, height = 0;
    int records = 0; // Top-level spell, monster or item count for a database.
};

struct Cell {
    std::uint8_t background_flags;
    std::array<std::uint8_t, 4> backgrounds; // north, east, south, west
    std::uint8_t zone;
    bool has_event;
    std::array<std::uint8_t, 4> walls, blockage; // north, south, east, west
};

// The interpreted prefix is specific to the modern adventure/party formats.
// Preserve all subsequent records and their existing string-table references.
class Archive {
public:
    static Archive open(const std::filesystem::path& path);
    static Archive parse(Kind kind, const Bytes& file);
    const Info& info() const { return info_; }
    Cell cell(int x, int y) const;
    void set_facing(int facing);
    void set_minutes(int minutes);
    Bytes serialize() const;
    void write_new(const std::filesystem::path& path) const;

private:
    Archive() = default;
    Info info_{};
    Bytes header_, payload_;
    std::size_t facing_at_ = 0, minutes_at_ = 0;
};

} // namespace dc::archive
