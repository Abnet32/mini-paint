#include "Canvas.h"
#include "DrawingAlgorithms.h"
#include <GL/glut.h>
#include <queue>
#include <cstdlib>
#include <algorithm>
#include <vector>

bool Rect::contains(int px, int py) const {
    return px >= x && px < x + width && py >= y && py < y + height;
}

void Canvas::setBounds(const Rect& bounds) {
    bounds_ = bounds;
}

void Canvas::setView(float zoom, int panX, int panY) {
    zoom_ = zoom;
    panX_ = panX;
    panY_ = panY;
}

const Rect& Canvas::bounds() const {
    return bounds_;
}

bool Canvas::contains(int px, int py) const {
    return bounds_.contains(px, py);
}

Point Canvas::toCanvasPoint(int px, int py) const {
    return {static_cast<int>((px - bounds_.x - panX_) / zoom_),
            static_cast<int>((py - bounds_.y - panY_) / zoom_)};
}

Point Canvas::clampToCanvas(const Point& point) const {
    int canvasWidth = std::max(1, static_cast<int>(bounds_.width / zoom_));
    int canvasHeight = std::max(1, static_cast<int>(bounds_.height / zoom_));
    return {std::clamp(point.x, 0, canvasWidth - 1),
            std::clamp(point.y, 0, canvasHeight - 1)};
}

void Canvas::drawRasterPreview(const std::vector<Point>& pixels, const Color& color,
                               int width, bool dashed) const {
    GLboolean scissorEnabled = glIsEnabled(GL_SCISSOR_TEST);
    GLint previousScissor[4]{};
    glGetIntegerv(GL_SCISSOR_BOX, previousScissor);
    glEnable(GL_SCISSOR_TEST);
    glScissor(bounds_.x, bounds_.y, bounds_.width, bounds_.height);

    glColor3f(color.r, color.g, color.b);
    glPointSize(static_cast<float>(width) * zoom_);
    glBegin(GL_POINTS);
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (dashed && (i / 5) % 2 == 1) continue;
        int x = bounds_.x + panX_ + static_cast<int>(pixels[i].x * zoom_);
        int y = bounds_.y + panY_ + static_cast<int>(pixels[i].y * zoom_);
        if (bounds_.contains(x, y)) {
            glVertex2i(x, y);
        }
    }
    glEnd();

    glScissor(previousScissor[0], previousScissor[1],
              previousScissor[2], previousScissor[3]);
    if (!scissorEnabled) glDisable(GL_SCISSOR_TEST);
}

void Canvas::drawShape(Shape& shape) const {
    std::vector<Point> pixels;

    switch (shape.type) {
    case ShapeType::Point:
        if (!shape.points.empty()) pixels = {shape.points.front()};
        break;
    case ShapeType::Line:
        if (shape.points.size() >= 2) {
            DrawingAlgorithms::ddaLine(shape.points[0], shape.points[1], pixels);
        }
        break;
    case ShapeType::Circle:
        DrawingAlgorithms::midpointCircle(shape.center, shape.radius, pixels);
        break;
    case ShapeType::Rectangle:
        if (shape.points.size() >= 2) {
            DrawingAlgorithms::rectangleOutline(shape.points[0], shape.points[1], pixels);
        }
        break;
    case ShapeType::Polygon:
    case ShapeType::Freehand:
    case ShapeType::Eraser:
        if (shape.points.size() == 1) {
            pixels = shape.points;
        } else {
            for (std::size_t i = 1; i < shape.points.size(); ++i) {
                DrawingAlgorithms::ddaLine(shape.points[i - 1], shape.points[i], pixels);
            }
        }
        break;
    case ShapeType::Fill:
        if (!shape.fillComputed && !shape.points.empty()) {
            shape.fillSpans = floodFillSpans(shape.points.front(), shape.color);
            shape.fillComputed = true;
        }
        {
        GLboolean scissorEnabled = glIsEnabled(GL_SCISSOR_TEST);
        GLint previousScissor[4]{};
        glGetIntegerv(GL_SCISSOR_BOX, previousScissor);
        glEnable(GL_SCISSOR_TEST);
        glScissor(bounds_.x, bounds_.y, bounds_.width, bounds_.height);
        glColor3f(shape.color.r, shape.color.g, shape.color.b);
        glBegin(GL_QUADS);
        for (const FillSpan& span : shape.fillSpans) {
            int x1 = bounds_.x + panX_ + static_cast<int>(span.startX * zoom_);
            int x2 = bounds_.x + panX_ + static_cast<int>(span.endX * zoom_);
            int y1 = bounds_.y + panY_ + static_cast<int>(span.y * zoom_);
            int y2 = bounds_.y + panY_ + static_cast<int>((span.y + 1) * zoom_);
            glVertex2i(x1, y1);
            glVertex2i(x2, y1);
            glVertex2i(x2, y2);
            glVertex2i(x1, y2);
        }
        glEnd();
        glScissor(previousScissor[0], previousScissor[1],
                  previousScissor[2], previousScissor[3]);
        if (!scissorEnabled) glDisable(GL_SCISSOR_TEST);
        return;
        }
    }

    if (shape.type == ShapeType::Polygon && shape.points.size() > 1) {
        pixels.clear();
        DrawingAlgorithms::polygonOutline(shape.points, pixels);
    }

    Color color = shape.color;
    if (shape.type == ShapeType::Eraser) {
        color = {1.0f, 1.0f, 1.0f};
    }
    drawRasterPreview(pixels, color, shape.width, shape.dashed);
}

std::vector<FillSpan> Canvas::floodFillSpans(const Point& seed, const Color& color) const {
    const int width = bounds_.width;
    const int height = bounds_.height;
    if (seed.x < 0 || seed.x >= width || seed.y < 0 || seed.y >= height) return {};

    std::vector<unsigned char> pixels(static_cast<size_t>(width * height * 4));
    glReadPixels(bounds_.x, bounds_.y, width, height,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    auto pixelIndex = [&](int x, int y) {
        return (static_cast<size_t>(y * width + x) * 4);
    };
    std::size_t seedIndex = pixelIndex(seed.x, seed.y);
    unsigned char targetR = pixels[seedIndex];
    unsigned char targetG = pixels[seedIndex + 1];
    unsigned char targetB = pixels[seedIndex + 2];

    int replacementR = static_cast<int>(color.r * 255.0f);
    int replacementG = static_cast<int>(color.g * 255.0f);
    int replacementB = static_cast<int>(color.b * 255.0f);
    if (targetR == replacementR && targetG == replacementG && targetB == replacementB) return {};

    std::vector<unsigned char> visited(static_cast<size_t>(width * height), 0);
    std::vector<unsigned char> matched(static_cast<size_t>(width * height), 0);
    std::queue<Point> pending;
    pending.push(seed);

    while (!pending.empty()) {
        Point p = pending.front();
        pending.pop();
        if (p.x < 0 || p.x >= width || p.y < 0 || p.y >= height) continue;

        std::size_t linear = static_cast<size_t>(p.y * width + p.x);
        if (visited[linear]) continue;
        visited[linear] = 1;

        std::size_t index = pixelIndex(p.x, p.y);
        if (pixels[index] != targetR ||
            pixels[index + 1] != targetG ||
            pixels[index + 2] != targetB) continue;

        matched[linear] = 1;
        pending.push({p.x - 1, p.y});
        pending.push({p.x + 1, p.y});
        pending.push({p.x, p.y - 1});
        pending.push({p.x, p.y + 1});
    }

    std::vector<FillSpan> spans;
    for (int y = 0; y < height; ++y) {
        int x = 0;
        while (x < width) {
            while (x < width && !matched[static_cast<size_t>(y * width + x)]) ++x;
            if (x == width) break;
            int startX = x;
            while (x < width && matched[static_cast<size_t>(y * width + x)]) ++x;
            spans.push_back({y, startX, x});
        }
    }
    return spans;
}
