// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace dc { namespace gpdl {
class ReadError : public std::runtime_error {
public:
  ReadError() : std::runtime_error("Incomplete GPDL bytecode record") {}
};

// GPDL memory archives are little-endian uint32 fields. A string has a
// uint32 byte count followed by exactly that many bytes, including any NUL.
class BytecodeBuffer {
public:
  void clear() { bytes_.clear(); position_ = 0; }
  void assign(const void* input, size_t length) {
    if (!length) { clear(); return; }
    if (!input || length > INT_MAX) throw std::length_error("Invalid GPDL bytecode size");
    const auto* begin = static_cast<const uint8_t*>(input);
    bytes_.assign(begin,begin+length);
    position_ = 0;
  }
  const std::vector<uint8_t>& bytes() const { return bytes_; }
  size_t remaining() const { return bytes_.size()-position_; }
  void write(const void* input, size_t length) {
    if (!length) return;
    if (!input || length > INT_MAX - bytes_.size()) throw std::length_error("Invalid GPDL write size");
    const auto* begin = static_cast<const uint8_t*>(input);
    bytes_.insert(bytes_.end(),begin,begin+length);
  }
  void writeWord(uint32_t value) {
    const uint8_t word[] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value>>8),
                            static_cast<uint8_t>(value>>16), static_cast<uint8_t>(value>>24)};
    write(word,sizeof word);
  }
  void writeString(const char* input, size_t length) {
    if (length > INT_MAX-4 || bytes_.size() > INT_MAX-4-length || (length && !input))
      throw std::length_error("Invalid GPDL string size");
    // Roll back the prefix if allocation of the payload fails.
    const size_t before = bytes_.size();
    writeWord(static_cast<uint32_t>(length));
    try { write(input,length); }
    catch (...) { bytes_.resize(before); throw; }
  }
  void read(void* output, size_t length) {
    if (length > remaining() || (length && !output)) throw ReadError();
    if (length) std::memcpy(output,bytes_.data()+position_,length);
    position_ += length;
  }
  uint32_t readWord() {
    uint32_t result = peekWord();
    position_ += 4;
    return result;
  }
  std::string readString() {
    const size_t length = peekWord();
    if (length > remaining()-4) throw ReadError();
    std::string text(reinterpret_cast<const char*>(bytes_.data()+position_+4),length);
    position_ += 4+length;
    return text;
  }
private:
  uint32_t peekWord() const {
    if (remaining()<4) throw ReadError();
    const auto* p=bytes_.data()+position_;
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
  }
  std::vector<uint8_t> bytes_;
  size_t position_ = 0;
};
} }
