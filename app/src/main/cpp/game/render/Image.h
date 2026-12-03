// CPU-side images: PNG decode (stb_image) and a shelf-packed atlas page. No OpenGL here,
// so everything in this file is testable on the host (tests/texture_test.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace neon {

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // w*h*4, straight (non-premultiplied) alpha, origin top-left
    bool valid() const { return w > 0 && h > 0 && rgba.size() == static_cast<size_t>(w) * h * 4; }
};

// Decodes PNG bytes (any colour type) into RGBA8. Returns false on failure; `out` is left empty.
bool decodePng(const uint8_t* data, size_t size, Image& out);
// Reads a whole file into memory (for non-asset paths). Android assets go through an asset loader callback.
bool readFileBytes(const char* path, std::vector<uint8_t>& out);

struct AtlasRect {
    int x = 0, y = 0, w = 0, h = 0;   // pixel rect of the image itself (without padding)
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;  // texture coordinates of that rect
};

// One atlas page. Images are placed on shelves; each gets a 1px edge-extruded border
// so bilinear sampling never bleeds in a neighbour.
class AtlasPage {
public:
    explicit AtlasPage(int size = 1024);
    bool add(const Image& img, AtlasRect& out);  // false if it does not fit on this page
    int size() const { return size_; }
    const std::vector<uint8_t>& pixels() const { return pixels_; }

private:
    int size_;
    int shelfX_ = 0, shelfY_ = 0, shelfH_ = 0;
    std::vector<uint8_t> pixels_;
};

}  // namespace neon
