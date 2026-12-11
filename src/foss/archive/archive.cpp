// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "archive.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace dc::archive {
namespace {
constexpr std::size_t size_limit = 128 * 1024 * 1024;
constexpr std::uint64_t design_magic = 0xfabcdefabcdefabfULL;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

class Reader {
    const Bytes& data_;
    std::size_t pos_ = 0;
public:
    explicit Reader(const Bytes& bytes) : data_(bytes) {}
    std::size_t position() const { return pos_; }
    void skip(std::size_t n) {
        require(n <= data_.size() - pos_, "truncated archive record");
        pos_ += n;
    }
    std::uint64_t integer(unsigned size) {
        auto start = pos_;
        skip(size);
        std::uint64_t n = 0;
        for (unsigned i = 0; i < size; ++i)
            n |= static_cast<std::uint64_t>(data_[start + i]) << (8 * i);
        return n;
    }
    int i32() {
        auto n = static_cast<std::int64_t>(integer(4));
        return static_cast<int>(n >= 0x80000000LL ? n - 0x100000000LL : n);
    }
    int byte() { return static_cast<int>(integer(1)); }
    double version() {
        static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
        auto n = integer(8);
        double v;
        std::memcpy(&v, &n, sizeof(v));
        return v;
    }
    std::string first_car_string() {
        require(integer(4) == 0, "invalid reference for first CAR string");
        auto n = integer(4);
        require(n <= 1000000, "CAR string exceeds native length limit");
        auto start = pos_;
        skip(static_cast<std::size_t>(n));
        return std::string(data_.begin() + start, data_.begin() + pos_);
    }
};

void check_version(double version) {
    require(version >= 0.998101 && version <= 5.29, "unsupported archive version");
}

Kind file_kind(const std::filesystem::path& p) {
    auto ext = p.extension().string();
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (ext == ".lvl") return Kind::level;
    if (ext == ".pty") return Kind::save;
    if (ext == ".dat") {
        auto name = p.stem().string();
        for (char& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (name == "spells" || name == "monsters" || name == "items") return Kind::database;
        return Kind::design;
    }
    throw std::runtime_error("expected a modern game, spell, monster or item .dat, level .lvl or save .pty");
}
} // namespace

Archive Archive::open(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input.good(), "cannot open archive");
    auto length = input.tellg();
    require(length >= 0 && length <= static_cast<std::streamoff>(size_limit),
            "archive exceeds supported size");
    Bytes file(static_cast<std::size_t>(length));
    input.seekg(0);
    if (!file.empty()) input.read(reinterpret_cast<char*>(file.data()), length);
    require(input.good(), "cannot read complete archive");
    return parse(file_kind(path), file);
}

Archive Archive::parse(Kind kind, const Bytes& file) {
    Archive archive;
    Info& info = archive.info_;
    info.kind = kind;
    Reader frame(file);
    if (kind == Kind::save) {
        info.version = frame.version();
        info.qualified_spell_ids = info.version == -1.0;
        if (info.qualified_spell_ids) info.version = frame.version();
    } else {
        require(frame.integer(8) == design_magic, "missing modern design header");
        info.version = frame.version();
    }
    check_version(info.version);
    if (kind == Kind::level) {
        const auto start = frame.position();
        info.width = frame.byte();
        info.height = frame.byte();
        require(info.width > 0 && info.width <= 100 && info.height > 0 && info.height <= 100,
                "invalid level dimensions");
        frame.skip(15 * info.width * info.height);
        require(frame.position() < file.size(), "missing level records after grid");
        archive.header_.assign(file.begin(), file.begin() + start);
        archive.payload_.assign(file.begin() + start, file.end());
        return archive;
    }

    const auto type = frame.byte();
    require(type == 1 || type == 2, "unsupported CAR compression marker");
    archive.header_.assign(file.begin(), file.begin() + frame.position());
    archive.payload_ = decode_car(file, frame.position(), size_limit);
    Reader body(archive.payload_);
    if (kind == Kind::database) {
        // The three native serializers start with a signed count. Each record
        // uses at least one byte. Keep the complete record table (including
        // interning and the item ammunition table) intact when rewriting.
        info.records = body.i32();
        require(info.records >= 0 && static_cast<std::size_t>(info.records) <=
                archive.payload_.size() - body.position(), "invalid database record count");
        return archive;
    }
    if (kind == Kind::design) {
        const auto inner_version = body.version();
        check_version(inner_version);
        // The player uses the inner version to interpret its records.
        info.version = inner_version;
        info.name = body.first_car_string();
        info.level = body.i32();
        info.x = body.byte();
        info.y = body.byte();
        archive.facing_at_ = body.position();
        info.facing = body.byte();
        const int hhmm = body.i32();
        info.hours = hhmm / 100;
        info.minutes = hhmm % 100;
    } else {
        const auto frames = body.integer(4);
        require(frames <= 30, "invalid party event stack length");
        for (unsigned i = 0; i < frames; ++i) {
            body.skip(8); // task ID and flags
            auto count = body.byte();
            require(count <= 5, "invalid party event frame");
            body.skip(count * 4);
        }
        info.days = body.i32();
        info.hours = body.i32();
        archive.minutes_at_ = body.position();
        info.minutes = body.i32();
        body.skip(4); // drink points
        info.name = body.first_car_string();
        if (info.name == "*") info.name.clear();
        body.skip(12); // three Win32 BOOL flags
        info.level = body.byte();
        body.skip(1); // speed
        info.x = body.i32();
        info.y = body.i32();
        body.skip(8); // previous position
        archive.facing_at_ = body.position();
        info.facing = body.byte();
        body.skip(9); // active character, item, trade IDs, quantity, skill
        info.characters = body.byte();
        body.skip(4); // pooled money flag
    }
    require(body.position() < archive.payload_.size(), "missing trailing gameplay records");
    return archive;
}

Cell Archive::cell(int x, int y) const {
    require(info_.kind == Kind::level && x >= 0 && x < info_.width && y >= 0 && y < info_.height,
            "cell outside level");
    auto p = payload_.data() + 2 + 15 * (y * info_.width + x);
    Cell cell{};
    cell.background_flags = p[0];
    std::copy_n(p + 1, 4, cell.backgrounds.begin());
    cell.zone = p[5];
    cell.has_event = p[6] != 0;
    std::copy_n(p + 7, 4, cell.walls.begin());
    std::copy_n(p + 11, 4, cell.blockage.begin());
    return cell;
}

void Archive::set_facing(int facing) {
    require((info_.kind == Kind::design || info_.kind == Kind::save) && facing >= 0 && facing < 4, "invalid facing");
    payload_.at(facing_at_) = static_cast<std::uint8_t>(facing);
    info_.facing = facing;
}

void Archive::set_minutes(int minutes) {
    require(info_.kind == Kind::save && minutes >= 0 && minutes <= 59, "invalid save minute");
    // The positive value fits in a byte, but the field occupies four bytes.
    std::fill_n(payload_.begin() + minutes_at_, 4, 0);
    payload_[minutes_at_] = static_cast<std::uint8_t>(minutes);
    info_.minutes = minutes;
}

Bytes Archive::serialize() const {
    Bytes file = header_;
    if (info_.kind == Kind::level) {
        file.insert(file.end(), payload_.begin(), payload_.end());
    } else {
        const auto compressed = encode_car(payload_);
        file.insert(file.end(), compressed.begin(), compressed.end());
    }
    return file;
}

void Archive::write_new(const std::filesystem::path& path) const {
    const auto data = serialize();
#ifdef _WIN32
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, 0, nullptr,
                              CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(file != INVALID_HANDLE_VALUE, "cannot create output (must be a new file)");
    DWORD written = 0;
    const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr)
                 && written == data.size() && FlushFileBuffers(file);
    if (!ok) {
        FILE_DISPOSITION_INFO discard{TRUE};
        SetFileInformationByHandle(file, FileDispositionInfo, &discard, sizeof(discard));
    }
    const bool closed = CloseHandle(file);
    require(ok && closed, "failed writing archive");
#else
    FILE* file = std::fopen(path.c_str(), "wbx");
    require(file != nullptr, "cannot create output (must be a new file)");
    const bool ok = std::fwrite(data.data(), 1, data.size(), file) == data.size();
    const bool closed = std::fclose(file) == 0;
    if (!ok || !closed) {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        throw std::runtime_error("failed writing archive");
    }
#endif
}
} // namespace dc::archive
