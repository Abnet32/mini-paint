#pragma once

#include "Shape.h"

struct Rect {
    int x;
    int y;
    int width;
    int height;

    bool contains(int px, int py) const;
};

class Canvas {
public:
    void setBounds(const Rect& bounds);
    void setView(float zoom, int panX, int panY);
    const Rect& bounds() const;
    bool contains(int px, int py) const;

    Point toCanvasPoint(int px, int py) const;
    Point clampToCanvas(const Point& point) const;
    void drawShape(Shape& shape) const;
    std::vector<FillSpan> floodFillSpans(const Point& seed, const Color& color) const;
    void drawRasterPreview(const std::vector<Point>& pixels, const Color& color,
                           int width, bool dashed) const;

private:
    Rect bounds_{};
    float zoom_ = 1.0f;
    int panX_ = 0;
    int panY_ = 0;
};
