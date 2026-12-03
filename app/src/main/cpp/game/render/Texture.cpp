#include "Texture.h"

namespace neon {

namespace {
GLuint makeTexture(const uint8_t* rgba, int w, int h, bool linear) {
    GLuint t = 0;
    glGenTextures(1, &t);
    if (!t) return 0;
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    const GLint f = linear ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
}  // namespace

void TextureManager::upload(Page& p) {
    if (p.tex) glDeleteTextures(1, &p.tex);
    p.tex = makeTexture(p.atlas.pixels().data(), p.atlas.size(), p.atlas.size(), true);
    p.dirty = false;
}

void TextureManager::init() {
    // The old GL objects died with the previous context: forget the ids and rebuild from CPU copies.
    for (auto& p : pages_) {
        p->tex = 0;
        p->dirty = true;
    }
    for (size_t i = 0; i < standalone_.size(); i++)
        standalone_[i] = makeTexture(standaloneSrc_[i].rgba.data(), standaloneSrc_[i].w, standaloneSrc_[i].h,
                                     standaloneLinear_[i]);
    commit();
}

void TextureManager::shutdown() {
    for (auto& p : pages_)
        if (p->tex) glDeleteTextures(1, &p->tex), p->tex = 0, p->dirty = true;
    for (auto& t : standalone_)
        if (t) glDeleteTextures(1, &t), t = 0;
}

GLuint TextureManager::createTexture(const Image& img, bool linear) {
    if (!img.valid()) return 0;
    const GLuint t = makeTexture(img.rgba.data(), img.w, img.h, linear);
    if (!t) return 0;
    standalone_.push_back(t);
    standaloneSrc_.push_back(img);
    standaloneLinear_.push_back(linear);
    return t;
}

bool TextureManager::addImage(const std::string& name, const Image& img) {
    if (sprites_.count(name)) return true;
    if (!img.valid() || img.w + 2 > atlasSize_ || img.h + 2 > atlasSize_) return false;  // can never fit a page
    for (size_t i = 0; i <= pages_.size(); i++) {
        if (i == pages_.size()) pages_.push_back(std::make_unique<Page>(atlasSize_));
        AtlasRect r;
        if (pages_[i]->atlas.add(img, r)) {
            pages_[i]->dirty = true;
            Sprite s;
            s.page = static_cast<int>(i);
            s.rect = r;
            sprites_[name] = s;
            return true;
        }
    }
    return false;
}

bool TextureManager::loadPng(const std::string& name) {
    if (sprites_.count(name)) return true;
    std::vector<uint8_t> bytes;
    const bool ok = loader_ ? loader_(name, bytes) : readFileBytes(name.c_str(), bytes);
    if (!ok) return false;
    Image img;
    if (!decodePng(bytes.data(), bytes.size(), img)) return false;
    return addImage(name, img);
}

Sprite TextureManager::find(const std::string& name) const {
    auto it = sprites_.find(name);
    return it == sprites_.end() ? Sprite() : it->second;
}

void TextureManager::commit() {
    for (auto& p : pages_)
        if (p->dirty) upload(*p);
}

GLuint TextureManager::pageTexture(int page) const {
    return page >= 0 && page < static_cast<int>(pages_.size()) ? pages_[page]->tex : 0;
}

}  // namespace neon
