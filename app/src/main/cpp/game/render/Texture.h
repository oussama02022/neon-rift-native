// OpenGL ES texture manager: standalone textures + sprite atlas pages built from decoded PNGs.
// Keeps the CPU pixels of every page so textures can be rebuilt after an EGL context loss.
#pragma once

#include <GLES3/gl3.h>

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Image.h"

namespace neon {

struct Sprite {
    int page = -1;  // atlas page index, -1 = not found
    AtlasRect rect;
    bool valid() const { return page >= 0; }
};

class TextureManager {
public:
    // Reads a named asset (e.g. from Android's AssetManager). Set by the platform layer (G);
    // when unset, names are treated as plain file paths.
    using AssetLoader = std::function<bool(const std::string& name, std::vector<uint8_t>& bytes)>;

    explicit TextureManager(int atlasSize = 1024) : atlasSize_(atlasSize) {}

    void setAssetLoader(AssetLoader loader) { loader_ = std::move(loader); }

    // Call on the GL thread after every context (re)creation: re-uploads everything held on the CPU.
    void init();
    void shutdown();

    // Standalone texture from an image. Returns 0 on failure. Owned by the manager (freed in shutdown).
    GLuint createTexture(const Image& img, bool linear = true);

    // Decodes a PNG asset and adds it to the atlas under `name` (idempotent per name).
    bool loadPng(const std::string& name);
    // Adds an already decoded image (e.g. procedurally generated) to the atlas under `name`.
    bool addImage(const std::string& name, const Image& img);
    Sprite find(const std::string& name) const;

    // Uploads atlas pages changed since the last commit. Call before drawing with sprites.
    void commit();
    GLuint pageTexture(int page) const;
    int pageCount() const { return static_cast<int>(pages_.size()); }
    int pageSize() const { return atlasSize_; }

private:
    struct Page {
        AtlasPage atlas;
        GLuint tex = 0;
        bool dirty = true;
        explicit Page(int size) : atlas(size) {}
    };
    void upload(Page& p);

    int atlasSize_;
    AssetLoader loader_;
    std::vector<std::unique_ptr<Page>> pages_;
    std::unordered_map<std::string, Sprite> sprites_;
    std::vector<GLuint> standalone_;
    std::vector<Image> standaloneSrc_;  // kept for context-loss rebuild
    std::vector<bool> standaloneLinear_;
};

}  // namespace neon
