// SPDX-License-Identifier: GPL-2.0-or-later
#include "design_identity.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>

namespace {
struct CloseDesign {
    void operator()(void* file) const { CloseHandle(file); }
};
}

bool ReadDesignIdentity(const char* path, DesignIdentity& identity) {
    HANDLE handle = CreateFileA(path, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    std::unique_ptr<void, CloseDesign> lease(handle);
    std::array<unsigned char, 16> header{};
    std::array<unsigned char, 4096> block;
    size_t prefix = 0;
    std::uint32_t signature = 67;
    for (;;) {
        DWORD bytes = 0;
        if (!ReadFile(handle, block.data(), static_cast<DWORD>(block.size()), &bytes, nullptr)) return false;
        if (!bytes) break;
        const size_t take = (std::min)(header.size() - prefix, static_cast<size_t>(bytes));
        std::memcpy(header.data() + prefix, block.data(), take);
        prefix += take;
        for (DWORD i = 0; i < bytes; ++i) {
            const int signedByte = block[i] < 128 ? block[i] : block[i] - 256;
            signature = signature * 3u + signedByte;
        }
    }
    std::uint64_t marker = 0;
    if (prefix < sizeof(marker)) return false;
    std::memcpy(&marker, header.data(), sizeof(marker));
    const size_t offset = marker == 0xfabcdefabcdefabfULL ? sizeof(marker) : 0;
    if (prefix < offset + sizeof(double)) return false;
    std::memcpy(&identity.version, header.data() + offset, sizeof(double));
    identity.signature = signature;
    return true;
}
