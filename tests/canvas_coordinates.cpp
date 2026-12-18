#include "Canvas.h"
#include <cassert>

int main() {
    Canvas canvas;
    canvas.setBounds({100, 50, 200, 100});

    assert(canvas.contains(100, 50));
    assert(canvas.contains(299, 149));
    assert(!canvas.contains(300, 149));
    assert(!canvas.contains(299, 150));

    Point origin = canvas.toCanvasPoint(100, 50);
    assert(origin.x == 0 && origin.y == 0);

    canvas.setView(2.0f, 10, -5);
    Point zoomed = canvas.toCanvasPoint(150, 105);
    assert(zoomed.x == 20 && zoomed.y == 30);

    Point clamped = canvas.clampToCanvas({-10, 200});
    assert(clamped.x == 0 && clamped.y == 49);
    clamped = canvas.clampToCanvas({120, 10});
    assert(clamped.x == 99 && clamped.y == 10);
    return 0;
}
