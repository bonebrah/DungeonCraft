// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "../foss/archive/car_codec.hpp"
#include <cstring>
#include <exception>

// One lifetime per player-slot transaction. The existing serializers retain
// ownership of the envelope, string interning, gameplay records and commit.
class FossPartySlotStream
{
public:
  explicit FossPartySlotStream(bool party = true)
      : party_(party), limit(party ? 128u * 1024u * 1024u : 0x7fffffffu) {}

  static bool Enabled()
  {

    return true;





  }

  void Begin(CArchive& file, char& type)
  {
    bytes_.clear();
    position_ = 0;
    if (file.IsStoring())
    {
      type = 2;
      file.Write(&type, 1);
      return;
    }
    if (file.Read(&type, 1) != 1 || (type != 1 && type != 2))
      throw CString(party_ ? "Unsupported or missing party archive compression type." : "Unsupported or missing design archive compression type.");

    dc::archive::Bytes encoded;
    unsigned char chunk[8192];
    for (;;)
    {
      const UINT count = file.Read(chunk, sizeof(chunk));
      if (count == 0) break;
      if (count > limit - encoded.size())
        throw CString(party_ ? "Compressed party archive exceeds the 128 MiB limit." : "Design archive exceeds the Win32 size limit.");
      encoded.insert(encoded.end(), chunk, chunk + count);
    }
    try
    {
      bytes_ = dc::archive::decode_car(encoded, 0, limit);
    }
    catch (const std::exception& error)
    {
      throw CString(error.what());
    }
  }

  void Append(const char* data, int count)
  {
    if (count < 0 || static_cast<size_t>(count) > limit - bytes_.size())
      throw CString(party_ ? "Party archive exceeds the 128 MiB limit." : "Design archive exceeds the Win32 size limit.");
    if (count > 0) bytes_.insert(bytes_.end(), data, data + count);
  }

  void Require(int count) const
  {
    if (count < 0 || static_cast<size_t>(count) > bytes_.size() - position_)
      throw CString(party_ ? "Truncated party archive record." : "Truncated design archive record.");
  }

  void Read(char* data, int count)
  {
    Require(count);
    if (count > 0)
    {
      std::memcpy(data, bytes_.data() + position_, count);
      position_ += count;
    }
  }

  DWORD Position() const { return static_cast<DWORD>(position_); }

  void Finish(CArchive& file)
  {
    auto encoded = dc::archive::encode_car(bytes_);
    if (encoded.size() > limit)
      throw CString(party_ ? "Compressed party archive exceeds the 128 MiB limit." : "Design archive exceeds the Win32 size limit.");
    file.Write(encoded.data(), static_cast<UINT>(encoded.size()));
  }

private:
  bool party_;
  const size_t limit;
  dc::archive::Bytes bytes_;
  size_t position_ = 0;
};

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
