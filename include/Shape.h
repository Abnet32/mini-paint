#pragma once

#include "Color.h"
#include <vector>

struct Point {
    int x;
    int y;
};

struct FillSpan {
    int y;
    int startX;
    int endX;
};

enum class ShapeType {
    Point,
    Line,
    Circle,
    Rectangle,
    Polygon,
    Freehand,
    Eraser,
    Fill
};

struct Shape {
    ShapeType type = ShapeType::Point;
    std::vector<Point> points;
    std::vector<FillSpan> fillSpans;
    Point center{};
    int radius = 0;
    Color color{0.0f, 0.0f, 0.0f};
    int width = 2;
    bool dashed = false;
    bool fillComputed = false;
};
