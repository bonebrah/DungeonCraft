// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "PlayerImage.h"
#include <windows.h>
#include <wincodec.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using Bytes = std::vector<std::uint8_t>;
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
constexpr std::size_t maxBytes = 512u * 1024 * 1024;

void need(bool valid, const char* why) {
    if (!valid) throw std::runtime_error(why);
}
unsigned little16(const std::uint8_t* p) { return p[0] | (unsigned(p[1]) << 8); }
Uint32 rgb(unsigned r, unsigned g, unsigned b) { return r << 16 | g << 8 | b; }

Surface makeSurface(unsigned w, unsigned h) {
    need(w && h && w <= maxBytes / 4 / h, "invalid artwork dimensions");
    Surface result(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface);
    need(bool(result), "unable to allocate artwork surface");
    return result;
}
Uint32* row(SDL_Surface* s, unsigned y) {
    return reinterpret_cast<Uint32*>(static_cast<Uint8*>(s->pixels) + size_t(y) * s->pitch);
}

class Cursor {
public:
    Cursor(const Bytes& file, size_t start, size_t end) : file_(file), pos_(start), end_(end) {
        need(start <= end && end <= file.size(), "invalid image offsets");
    }
    const Uint8* get(size_t count) {
        need(count <= end_ - pos_, "truncated artwork");
        const Uint8* result = file_.data() + pos_;
        pos_ += count;
        return result;
    }
    Uint8 byte() { return *get(1); }
private:
    const Bytes& file_;
    size_t pos_, end_;
};

// ZSoft PCX. Padded planar scanlines can contain runs which cross plane boundaries.
// https://www.fileformat.info/format/pcx/egff.htm
Surface pcx(const Bytes& bytes) {
    need(bytes.size() >= 128 && bytes[0] == 10 && bytes[2] <= 1, "invalid PCX header");
    const unsigned bits = bytes[3], planes = bytes[65], pitch = little16(&bytes[66]);
    const unsigned xmin = little16(&bytes[4]), ymin = little16(&bytes[6]);
    const unsigned xmax = little16(&bytes[8]), ymax = little16(&bytes[10]);
    need(xmax >= xmin && ymax >= ymin, "invalid PCX bounds");
    const unsigned w = xmax - xmin + 1, h = ymax - ymin + 1;
    const bool direct = bits == 8 && (planes == 3 || planes == 4);
    const bool vga = bits == 8 && planes == 1;
    const bool ega = (bits == 1 || bits == 2 || bits == 4) && planes && bits * planes <= 4;
    need((direct || vga || ega) && pitch >= (w * bits + 7) / 8, "unsupported PCX planes");
    size_t end = bytes.size();
    const Uint8* palette = &bytes[16];
    if (vga) {
        need(end >= 128 + 769 && bytes[end - 769] == 12, "missing PCX VGA palette");
        palette = &bytes[end - 768];
        end -= 769;
    }
    Cursor src(bytes, 128, end);
    Surface out = makeSurface(w, h);
    Bytes scan(size_t(pitch) * planes);
    for (unsigned y = 0; y < h; ++y) {
        for (size_t pos = 0; pos < scan.size();) {
            unsigned count = 1, value = src.byte();
            if (bytes[2] && (value & 192) == 192) {
                count = value & 63;
                value = src.byte();
            }
            need(count && count <= scan.size() - pos, "invalid PCX scanline run");
            std::fill_n(scan.data() + pos, count, static_cast<Uint8>(value));
            pos += count;
        }
        Uint32* dest = row(out.get(), y);
        for (unsigned x = 0; x < w; ++x) {
            if (direct) {
                dest[x] = rgb(scan[x], scan[pitch + x], scan[2 * pitch + x]);
            } else {
                unsigned index = 0;
                const unsigned shift = 8 - bits - ((x * bits) % 8);
                for (unsigned p = 0; p < planes; ++p) {
                    const unsigned b = scan[p * pitch + (x * bits) / 8];
                    index |= ((b >> shift) & ((1u << bits) - 1)) << (p * bits);
                }
                dest[x] = rgb(palette[index*3], palette[index*3+1], palette[index*3+2]);
            }
        }
    }
    return out;
}

Uint32 tgaColor(Cursor& src, unsigned depth) {
    if (depth == 15 || depth == 16) {
        const unsigned word = little16(src.get(2));
        auto expand = [](unsigned value) { value &= 31; return (value << 3) | (value >> 2); };
        return rgb(expand(word >> 10), expand(word >> 5), expand(word));
    }
    need(depth == 24 || depth == 32, "unsupported TGA color depth");
    const auto* p = src.get(depth / 8);
    return rgb(p[2], p[1], p[0]);
}

// Truevision TGA types 1/2/3 and 9/10/11, including both origin bits.
// https://www.fileformat.info/format/tga/egff.htm
Surface tga(const Bytes& bytes) {
    need(bytes.size() >= 18 && bytes[1] <= 1, "invalid TGA header");
    const unsigned type = bytes[2], mode = type & 7, depth = bytes[16], flags = bytes[17];
    need((type >> 3) <= 1 && mode >= 1 && mode <= 3 && (flags >> 6) < 3, "unsupported TGA type");
    const unsigned w = little16(&bytes[12]), h = little16(&bytes[14]);
    Cursor src(bytes, 18 + bytes[0], bytes.size());
    const unsigned first = little16(&bytes[3]), colors = little16(&bytes[5]);
    std::vector<Uint32> palette;
    if (bytes[1]) {
        palette.reserve(colors);
        for (unsigned i = 0; i < colors; ++i) palette.push_back(tgaColor(src, bytes[7]));
    }
    need(mode != 1 || (!palette.empty() && (depth == 8 || depth == 16)), "invalid TGA color table");
    need(mode != 3 || depth == 8 || depth == 16, "invalid TGA grayscale depth");
    auto sample = [&]() -> Uint32 {
        if (mode == 2) return tgaColor(src, depth);
        if (mode == 3) {
            const unsigned g = src.get(depth / 8)[0];
            return rgb(g,g,g);
        }
        const unsigned i = depth == 8 ? src.byte() : little16(src.get(2));
        need(i >= first && i - first < palette.size(), "invalid TGA palette index");
        return palette[i - first];
    };
    Surface out = makeSurface(w,h);
    std::vector<unsigned> lines;
    const unsigned interleave = 1u << (flags >> 6);
    for (unsigned offset = 0; offset < interleave; ++offset)
        for (unsigned y = offset; y < h; y += interleave)
            lines.push_back((flags & 32) ? y : h - 1 - y);
    const unsigned total = w * h;
    for (unsigned i = 0; i < total;) {
        const unsigned header = type >= 8 ? src.byte() : 0;
        const unsigned count = (header & 127) + 1;
        need(count <= total - i, "invalid TGA packet");
        const bool repeated = (header & 128) != 0;
        const Uint32 color = repeated ? sample() : 0;
        for (unsigned n = 0; n < count; ++n, ++i) {
            const unsigned x = i % w;
            row(out.get(), lines[i / w])[(flags & 16) ? w - 1 - x : x] = repeated ? color : sample();
        }
    }
    return out;
}

struct Release { void operator()(IUnknown* obj) const { obj->Release(); } };
template<class T> using Interface = std::unique_ptr<T, Release>;
template<class T, class F> Interface<T> acquire(F fn) {
    T* p = nullptr;
    need(SUCCEEDED(fn(&p)) && p, "Windows image codec failure");
    return Interface<T>(p);
}
struct Apartment {
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() { if (SUCCEEDED(status)) CoUninitialize(); }
};
Surface jpeg(Bytes& data) {
    Apartment com;
    need(SUCCEEDED(com.status) || com.status == RPC_E_CHANGED_MODE, "unable to initialize Windows image codec");
    auto factory = acquire<IWICImagingFactory>([](IWICImagingFactory** p) {
        return CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(p));
    });
    auto stream = acquire<IWICStream>([&](IWICStream** p) { return factory->CreateStream(p); });
    need(SUCCEEDED(stream->InitializeFromMemory(data.data(), static_cast<DWORD>(data.size()))), "invalid JPEG stream");
    auto decoder = acquire<IWICBitmapDecoder>([&](IWICBitmapDecoder** p) {
        return factory->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnDemand, p);
    });
    auto frame = acquire<IWICBitmapFrameDecode>([&](IWICBitmapFrameDecode** p) { return decoder->GetFrame(0,p); });
    auto image = acquire<IWICFormatConverter>([&](IWICFormatConverter** p) { return factory->CreateFormatConverter(p); });
    need(SUCCEEDED(image->Initialize(frame.get(), GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone,
                                     nullptr, 0.0, WICBitmapPaletteTypeCustom)), "cannot convert JPEG colors");
    UINT w = 0, h = 0;
    need(SUCCEEDED(image->GetSize(&w, &h)), "invalid JPEG dimensions");
    Surface out = makeSurface(w,h);
    need(SUCCEEDED(image->CopyPixels(nullptr, out->pitch, out->pitch * h, static_cast<BYTE*>(out->pixels))),
         "cannot read JPEG pixels");
    return out;
}

Surface sdlImage(const Bytes& data, bool png) {
    SDL_IOStream* stream = SDL_IOFromConstMem(data.data(), data.size());
    need(stream != nullptr, "unable to open artwork stream");
    Surface src(png ? SDL_LoadPNG_IO(stream, true) : SDL_LoadBMP_IO(stream, true), SDL_DestroySurface);
    need(bool(src), "invalid PNG/BMP artwork");
    SDL_SetSurfaceColorKey(src.get(), false, 0);
    SDL_SetSurfaceBlendMode(src.get(), SDL_BLENDMODE_NONE);
    Surface result(SDL_ConvertSurface(src.get(), SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface);
    need(bool(result), "unable to expand PNG/BMP palette");
    SDL_SetSurfaceColorKey(result.get(), false, 0);
    return result;
}
}

SDL_Surface* LoadPlayerImage(const char* filename) {
    try {
        need(filename && *filename, "missing artwork path");
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        need(file.good(), "cannot open artwork");
        const auto size = file.tellg();
        need(size >= 18 && static_cast<std::uint64_t>(size) <= maxBytes, "invalid artwork size");
        Bytes bytes(static_cast<size_t>(size));
        file.seekg(0);
        need(bool(file.read(reinterpret_cast<char*>(bytes.data()), size)), "incomplete artwork");
        const bool png = std::memcmp(bytes.data(), "\x89PNG\r\n\x1a\n", 8) == 0;
        if (png || (bytes[0] == 'B' && bytes[1] == 'M')) return sdlImage(bytes, png).release();
        if (bytes[0] == 0xff && bytes[1] == 0xd8) return jpeg(bytes).release();
        if (bytes[0] == 10 && bytes[1] <= 5 && bytes[2] <= 1 && bytes[3] != 0)
            return pcx(bytes).release();
        return tga(bytes).release();
    } catch (const std::exception& error) {
        SDL_SetError("%s: %s", filename ? filename : "(null)", error.what());
        return nullptr;
    }
}
