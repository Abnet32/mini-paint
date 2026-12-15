#pragma once

struct Color {
    float r;
    float g;
    float b;

    static constexpr Color rgb(float red, float green, float blue) {
        return {red, green, blue};
    }

    static const Color Red();
    static const Color Green();
    static const Color Blue();
    static const Color Yellow();
    static const Color Black();
    static const Color White();
};
