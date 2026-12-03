#include "Image.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace neon {

bool decodePng(const uint8_t* data, size_t size, Image& out) {
    out = Image();
    if (!data || size == 0) return false;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
    if (!px) return false;
    out.w = w;
    out.h = h;
    out.rgba.assign(px, px + static_cast<size_t>(w) * h * 4);
    stbi_image_free(px);
    return true;
}

bool readFileBytes(const char* path, std::vector<uint8_t>& out) {
    out.clear();
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    uint8_t buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return !out.empty();
}

AtlasPage::AtlasPage(int size) : size_(size), pixels_(static_cast<size_t>(size) * size * 4, 0) {}

bool AtlasPage::add(const Image& img, AtlasRect& out) {
    if (!img.valid()) return false;
    const int pw = img.w + 2, ph = img.h + 2;  // 1px extruded border on every side
    if (pw > size_ || ph > size_) return false;
    if (shelfX_ + pw > size_) {  // next shelf
        shelfY_ += shelfH_;
        shelfX_ = 0;
        shelfH_ = 0;
    }
    if (shelfY_ + ph > size_) return false;
    const int ox = shelfX_, oy = shelfY_;
    for (int y = 0; y < ph; y++) {
        const int sy = std::min(std::max(y - 1, 0), img.h - 1);
        for (int x = 0; x < pw; x++) {
            const int sx = std::min(std::max(x - 1, 0), img.w - 1);
            std::memcpy(&pixels_[(static_cast<size_t>(oy + y) * size_ + (ox + x)) * 4],
                        &img.rgba[(static_cast<size_t>(sy) * img.w + sx) * 4], 4);
        }
    }
    shelfX_ += pw;
    shelfH_ = std::max(shelfH_, ph);
    out.x = ox + 1;
    out.y = oy + 1;
    out.w = img.w;
    out.h = img.h;
    const float inv = 1.0f / static_cast<float>(size_);
    out.u0 = out.x * inv;
    out.v0 = out.y * inv;
    out.u1 = (out.x + out.w) * inv;
    out.v1 = (out.y + out.h) * inv;
    return true;
}

}  // namespace neon
