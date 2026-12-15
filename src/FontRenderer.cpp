#include "FontRenderer.h"

#include <GL/glut.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <vector>

namespace {

std::size_t weightIndex(FontWeight weight) {
    return static_cast<std::size_t>(weight);
}

unsigned char glyphCoverage(const FT_Bitmap& bitmap, unsigned int row,
                            unsigned int column) {
    int pitch = bitmap.pitch;
    const unsigned char* rowData = pitch >= 0
        ? bitmap.buffer + row * static_cast<unsigned int>(pitch)
        : bitmap.buffer + (bitmap.rows - 1 - row) * static_cast<unsigned int>(-pitch);

    if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO) {
        return (rowData[column >> 3] & (0x80 >> (column & 7))) ? 255 : 0;
    }
    return rowData[column];
}

}

bool FontRenderer::initialize(const std::array<std::string, 4>& fontPaths) {
    FT_Library library = nullptr;
    if (FT_Init_FreeType(&library) != 0) return false;

    for (std::size_t i = 0; i < fontPaths.size(); ++i) {
        FT_Face face = nullptr;
        if (fontPaths[i].empty() ||
            FT_New_Face(library, fontPaths[i].c_str(), 0, &face) != 0) {
            for (void* loadedFace : faces_) {
                if (loadedFace) FT_Done_Face(static_cast<FT_Face>(loadedFace));
            }
            FT_Done_FreeType(library);
            faces_.fill(nullptr);
            return false;
        }
        faces_[i] = face;
    }

    library_ = library;
    return true;
}

void FontRenderer::drawText(int x, int y, const std::string& text,
                            float r, float g, float b, int pixelSize,
                            FontWeight weight, float alpha) {
    FT_Face face = static_cast<FT_Face>(faces_[weightIndex(weight)]);
    if (!face || FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixelSize)) != 0) return;

    GLint oldUnpackAlignment = 4;
    GLboolean wasBlending = glIsEnabled(GL_BLEND);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldUnpackAlignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    int penX = x;
    for (unsigned char character : text) {
        if (FT_Load_Char(face, character, FT_LOAD_RENDER) != 0) continue;

        FT_GlyphSlot glyph = face->glyph;
        const FT_Bitmap& bitmap = glyph->bitmap;
        if (bitmap.width > 0 && bitmap.rows > 0) {
            std::vector<unsigned char> rgba(
                static_cast<std::size_t>(bitmap.width) * bitmap.rows * 4);
            for (unsigned int row = 0; row < bitmap.rows; ++row) {
                for (unsigned int column = 0; column < bitmap.width; ++column) {
                    unsigned char coverage = glyphCoverage(bitmap, row, column);
                    std::size_t target =
                        (static_cast<std::size_t>(bitmap.rows - 1 - row) * bitmap.width + column) * 4;
                    rgba[target] = static_cast<unsigned char>(r * 255.0f);
                    rgba[target + 1] = static_cast<unsigned char>(g * 255.0f);
                    rgba[target + 2] = static_cast<unsigned char>(b * 255.0f);
                    rgba[target + 3] = static_cast<unsigned char>(coverage * alpha);
                }
            }

            glRasterPos2i(penX + glyph->bitmap_left, y - glyph->bitmap_top);
            glDrawPixels(static_cast<GLsizei>(bitmap.width),
                         static_cast<GLsizei>(bitmap.rows),
                         GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        }
        penX += static_cast<int>(glyph->advance.x >> 6);
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, oldUnpackAlignment);
    if (!wasBlending) glDisable(GL_BLEND);
}

int FontRenderer::textWidth(const std::string& text, int pixelSize,
                            FontWeight weight) const {
    FT_Face face = static_cast<FT_Face>(faces_[weightIndex(weight)]);
    if (!face || FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixelSize)) != 0) return 0;

    int width = 0;
    for (unsigned char character : text) {
        if (FT_Load_Char(face, character, FT_LOAD_DEFAULT) == 0) {
            width += static_cast<int>(face->glyph->advance.x >> 6);
        }
    }
    return width;
}

void FontRenderer::shutdown() {
    for (void*& face : faces_) {
        if (face) FT_Done_Face(static_cast<FT_Face>(face));
        face = nullptr;
    }
    if (library_) FT_Done_FreeType(static_cast<FT_Library>(library_));
    library_ = nullptr;
}
