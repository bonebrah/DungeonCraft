// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "car_codec.hpp"
#include <array>
#include <iterator>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace dc { namespace archive {
namespace {
constexpr unsigned clear_code = 8190, end_code = 8191;
constexpr std::size_t block_bytes = 52, block_codes = 32;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// Each native block stores 32 little-endian 13-bit codes in 52 bytes.
unsigned code_at(const std::uint8_t* block, unsigned index) {
    unsigned bit = index * 13;
    unsigned byte = bit / 8;
    unsigned packed = block[byte] | (static_cast<unsigned>(block[byte + 1]) << 8);
    if (bit % 8 > 3) packed |= static_cast<unsigned>(block[byte + 2]) << 16;
    return (packed >> (bit % 8)) & end_code;
}

class CodeWriter {
    Bytes bytes_;
    unsigned used_ = 0;
public:
    void put(unsigned code) {
        if (used_ == 0) bytes_.resize(bytes_.size() + block_bytes, 0);
        unsigned bit = used_ * 13;
        auto index = bytes_.size() - block_bytes + bit / 8;
        unsigned packed = code << (bit % 8);
        bytes_[index] |= static_cast<std::uint8_t>(packed);
        bytes_[index + 1] |= static_cast<std::uint8_t>(packed >> 8);
        if (bit % 8 > 3) bytes_[index + 2] |= static_cast<std::uint8_t>(packed >> 16);
        used_ = (used_ + 1) % block_codes;
    }
    Bytes finish() {
        do { put(end_code); } while (used_);
        return std::move(bytes_);
    }
};

} // namespace

Bytes decode_car(const Bytes& file, std::size_t offset, std::size_t limit) {
    require(offset <= file.size() && (file.size() - offset) % block_bytes == 0,
            "truncated CAR block");
    std::array<std::uint16_t, clear_code> prefix{};
    std::array<std::uint8_t, clear_code> suffix{}, reverse{};
    unsigned next = 256, previous = end_code;
    Bytes output;
    for (auto pos = offset; pos < file.size(); pos += block_bytes) {
        const auto* block = file.data() + pos;
        for (unsigned i = 0; i < block_codes; ++i) {
            const unsigned code = code_at(block, i);
            if (code == end_code) {
                require(pos + block_bytes == file.size(), "data after CAR end block");
                // Native writers fill with end codes; historical regression
                // writers used a single end code followed by zero bits.
                if (++i < block_codes) {
                    const auto padding = code_at(block, i);
                    require(padding == 0 || padding == end_code, "invalid CAR end padding");
                    for (++i; i < block_codes; ++i)
                        require(code_at(block, i) == padding, "inconsistent CAR end padding");
                }
                return output;
            }
            if (code == clear_code) {
                next = 256;
                previous = end_code;
                continue;
            }
            require(next < clear_code && code <= next, "invalid CAR dictionary code");
            const bool extend_previous = code == next;
            require(previous != end_code || code < 256, "first CAR code must be literal");
            unsigned entry = extend_previous ? previous : code;
            std::size_t length = 0;
            while (entry >= 256) {
                // Entries always point to a lower-numbered prefix.
                reverse[length++] = suffix[entry];
                entry = prefix[entry];
            }
            const auto first = static_cast<std::uint8_t>(entry);
            reverse[length++] = first;
            require(length + extend_previous <= limit - output.size(),
                    "expanded CAR exceeds configured limit");
            output.insert(output.end(), std::make_reverse_iterator(reverse.begin() + length),
                          std::make_reverse_iterator(reverse.begin()));
            if (extend_previous) output.push_back(first);
            if (previous != end_code) {
                prefix[next] = static_cast<std::uint16_t>(previous);
                suffix[next++] = first;
            }
            previous = code;
        }
    }
    throw std::runtime_error("missing CAR end marker");
}

Bytes encode_car(const Bytes& plain) {
    CodeWriter writer;
    if (plain.empty()) return writer.finish();
    std::unordered_map<unsigned, unsigned> dictionary;
    dictionary.reserve(clear_code);
    unsigned word = plain.front();
    for (std::size_t i = 1; i < plain.size(); ++i) {
        if (dictionary.size() == clear_code - 256) {
            writer.put(word);
            writer.put(clear_code);
            dictionary.clear();
            word = plain[i];
            continue;
        }
        const unsigned pair = (word << 8) | plain[i];
        const auto entry = dictionary.emplace(pair, static_cast<unsigned>(256 + dictionary.size()));
        if (entry.second) {
            writer.put(word);
            word = plain[i];
        } else {
            word = entry.first->second;
        }
    }
    writer.put(word);
    return writer.finish();
}

} }
