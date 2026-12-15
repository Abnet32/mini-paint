#include "DrawingAlgorithms.h"
#include <cassert>
#include <vector>

int main() {
    std::vector<Point> line;
    DrawingAlgorithms::ddaLine({0, 0}, {10, 0}, line);
    assert(line.size() == 11);
    assert(line.front().x == 0 && line.front().y == 0);
    assert(line.back().x == 10 && line.back().y == 0);

    line.clear();
    DrawingAlgorithms::ddaLine({5, 5}, {5, 5}, line);
    assert(line.size() == 1);
    assert(line[0].x == 5 && line[0].y == 5);

    std::vector<Point> circle;
    DrawingAlgorithms::midpointCircle({20, 20}, 10, circle);
    assert(!circle.empty());
    assert(circle.size() >= 36);

    std::vector<Point> rectangle;
    DrawingAlgorithms::rectangleOutline({0, 0}, {10, 10}, rectangle);
    assert(!rectangle.empty());

    std::vector<Point> polygon;
    DrawingAlgorithms::polygonOutline({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, polygon);
    assert(!polygon.empty());
    return 0;
}
