#pragma once

#include "Shape.h"

namespace DrawingAlgorithms {

// Digital Differential Analyzer line rasterization.
void ddaLine(Point start, Point end, std::vector<Point>& pixels);

// Midpoint circle rasterization with eight-way symmetry.
void midpointCircle(Point center, int radius, std::vector<Point>& pixels);

void rectangleOutline(Point first, Point opposite, std::vector<Point>& pixels);
void polygonOutline(const std::vector<Point>& vertices, std::vector<Point>& pixels);

}
