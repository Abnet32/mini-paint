#pragma once

#include <array>
#include <string>

enum class FontWeight {
    Regular,
    Medium,
    SemiBold,
    Bold
};

class FontRenderer {
public:
    bool initialize(const std::array<std::string, 4>& fontPaths);
    void drawText(int x, int y, const std::string& text,
                  float r, float g, float b, int pixelSize = 14,
                  FontWeight weight = FontWeight::Regular, float alpha = 1.0f);
    int textWidth(const std::string& text, int pixelSize = 14,
                  FontWeight weight = FontWeight::Regular) const;
    void shutdown();

private:
    void* library_ = nullptr;
    std::array<void*, 4> faces_{};
};
