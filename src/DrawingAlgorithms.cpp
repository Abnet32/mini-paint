#include "DrawingAlgorithms.h"
#include <algorithm>
#include <cmath>

namespace DrawingAlgorithms {

void ddaLine(Point start, Point end, std::vector<Point>& pixels) {
    int dx = end.x - start.x;
    int dy = end.y - start.y;
    int steps = std::max(std::abs(dx), std::abs(dy));

    if (steps == 0) {
        pixels.push_back(start);
        return;
    }

    float xIncrement = static_cast<float>(dx) / steps;
    float yIncrement = static_cast<float>(dy) / steps;
    float x = static_cast<float>(start.x);
    float y = static_cast<float>(start.y);

    for (int i = 0; i <= steps; ++i) {
        pixels.push_back({static_cast<int>(std::round(x)),
                          static_cast<int>(std::round(y))});
        x += xIncrement;
        y += yIncrement;
    }
}

void midpointCircle(Point center, int radius, std::vector<Point>& pixels) {
    if (radius <= 0) {
        pixels.push_back(center);
        return;
    }

    int x = 0;
    int y = radius;
    int p = 1 - radius;

    auto symmetryPoints = [&]() {
        pixels.push_back({center.x + x, center.y + y});
        pixels.push_back({center.x - x, center.y + y});
        pixels.push_back({center.x + x, center.y - y});
        pixels.push_back({center.x - x, center.y - y});
        pixels.push_back({center.x + y, center.y + x});
        pixels.push_back({center.x - y, center.y + x});
        pixels.push_back({center.x + y, center.y - x});
        pixels.push_back({center.x - y, center.y - x});
    };

    symmetryPoints();
    while (x < y) {
        x++;
        if (p < 0) {
            p += 2 * x + 1;
        } else {
            y--;
            p += 2 * (x - y) + 1;
        }
        symmetryPoints();
    }
}

void rectangleOutline(Point first, Point opposite, std::vector<Point>& pixels) {
    Point a{first.x, first.y};
    Point b{opposite.x, first.y};
    Point c{opposite.x, opposite.y};
    Point d{first.x, opposite.y};
    ddaLine(a, b, pixels);
    ddaLine(b, c, pixels);
    ddaLine(c, d, pixels);
    ddaLine(d, a, pixels);
}

void polygonOutline(const std::vector<Point>& vertices, std::vector<Point>& pixels) {
    if (vertices.empty()) return;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        std::size_t next = (i + 1) % vertices.size();
        ddaLine(vertices[i], vertices[next], pixels);
    }
}

}
