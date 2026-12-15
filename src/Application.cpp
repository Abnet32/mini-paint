#include "Application.h"
#include "DrawingAlgorithms.h"
#include "FontRenderer.h"
#include "FontPaths.h"
#include <GL/glut.h>
#include <png.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

Application* Application::instance = nullptr;
FontRenderer* activeFontRenderer = nullptr;

bool pointInRect(int px, int py, int x, int y, int width, int height) {
    return px >= x && px < x + width && py >= y && py < y + height;
}

Application::Application() {
    instance = this;
    loadOnboardingSettings();
}

void Application::run(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(windowWidth_, windowHeight_);
    glutCreateWindow("Mini Paint");
    const std::array<std::string, 4> fontPaths = {
        MINI_PAINT_FONT_REGULAR,
        MINI_PAINT_FONT_MEDIUM,
        MINI_PAINT_FONT_SEMIBOLD,
        MINI_PAINT_FONT_BOLD
    };
    if (!fontRenderer_.initialize(fontPaths)) {
        std::cerr << "Unable to load " << MINI_PAINT_FONT_FAMILY
                  << " font files. Re-run CMake after installing Inter or Noto Sans.\n";
        std::exit(EXIT_FAILURE);
    }
    activeFontRenderer = &fontRenderer_;
    glutDisplayFunc(displayCallback);
    glutReshapeFunc(reshapeCallback);
    glutMouseFunc(mouseCallback);
    glutMotionFunc(motionCallback);
    glutPassiveMotionFunc(motionCallback);
    glutKeyboardFunc(keyboardCallback);
    glutSpecialFunc(specialCallback);
    glClearColor(0.067f, 0.075f, 0.094f, 1.0f);
    glutMainLoop();
    fontRenderer_.shutdown();
}

void Application::loadOnboardingSettings() {
    const char* configHome = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    std::filesystem::path settingsPath;
    if (configHome && *configHome) {
        settingsPath = std::filesystem::path(configHome) / "mini-paint" / "settings";
    } else if (home && *home) {
        settingsPath = std::filesystem::path(home) / ".config" / "mini-paint" / "settings";
    } else {
        std::cerr << "Cannot locate the user configuration directory; onboarding will show each launch.\n";
        return;
    }

    std::ifstream settings(settingsPath);
    std::string key;
    int completed = 0;
    while (settings >> key >> completed) {
        if (key == "onboarding_complete") {
            onboardingCompleted_ = completed == 1;
            onboardingState_ = onboardingCompleted_
                ? OnboardingState::Hidden : OnboardingState::Welcome;
            return;
        }
    }
    onboardingState_ = OnboardingState::Welcome;
}

void Application::saveOnboardingSettings() {
    const char* configHome = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    std::filesystem::path settingsPath;
    if (configHome && *configHome) {
        settingsPath = std::filesystem::path(configHome) / "mini-paint" / "settings";
    } else if (home && *home) {
        settingsPath = std::filesystem::path(home) / ".config" / "mini-paint" / "settings";
    } else {
        std::cerr << "Cannot save onboarding settings: no configuration directory is available.\n";
        return;
    }

    std::error_code error;
    std::filesystem::create_directories(settingsPath.parent_path(), error);
    if (error) {
        std::cerr << "Cannot create onboarding settings directory: " << error.message() << '\n';
        return;
    }
    std::ofstream settings(settingsPath, std::ios::trunc);
    if (!settings || !(settings << "onboarding_complete 1\n")) {
        std::cerr << "Cannot save onboarding completion setting to "
                  << settingsPath << '\n';
    }
}

void Application::replayTutorial() {
    onboardingState_ = OnboardingState::Tour;
    onboardingStep_ = 0;
    dragging_ = false;
    polygonVertices_.clear();
    glutPostRedisplay();
}

void Application::displayCallback() {
    instance->display();
}

void Application::reshapeCallback(int width, int height) {
    instance->reshape(width, height);
}

void Application::mouseCallback(int button, int state, int x, int y) {
    instance->mouse(button, state, x, y);
}

void Application::motionCallback(int x, int y) {
    instance->motion(x, y);
}

void Application::keyboardCallback(unsigned char key, int x, int y) {
    instance->keyboard(key, x, y);
}

void Application::specialCallback(int key, int x, int y) {
    instance->special(key, x, y);
}

void Application::updateLayout() {
    int left = 104;
    int right = 220;
    int top = 68;
    int bottom = 30;
    int canvasWidth = windowWidth_ - left - right;
    int canvasHeight = windowHeight_ - top - bottom;
    if (canvasWidth < 100) canvasWidth = 100;
    if (canvasHeight < 100) canvasHeight = 100;
    canvas_.setBounds({left + 12, bottom + 12,
                       canvasWidth - 24, canvasHeight - 24});
    canvas_.setView(zoom_, panX_, panY_);
}

void Application::pushShape(const Shape& shape) {
    shapes_.push_back(shape);
    redo_.clear();
}

void Application::reshape(int width, int height) {
    windowWidth_ = width;
    windowHeight_ = height;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    updateLayout();
    glutPostRedisplay();
}

void Application::mouse(int button, int state, int x, int y) {
    int glY = windowHeight_ - y;
    if (onboardingState_ != OnboardingState::Hidden) {
        if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
            handleOnboardingMouse(x, glY, glY);
        }
        glutPostRedisplay();
        return;
    }
    if (button != GLUT_LEFT_BUTTON) return;

    if (confirmClear_) {
        int boxW = 360;
        int boxH = 130;
        int boxX = (windowWidth_ - boxW) / 2;
        int boxY = (windowHeight_ - boxH) / 2;
        if (state == GLUT_DOWN &&
            pointInRect(x, glY, boxX + 20, boxY + 20, 100, 34)) {
            shapes_.clear();
            redo_.clear();
            polygonVertices_.clear();
            confirmClear_ = false;
        }
        if (state == GLUT_DOWN &&
            pointInRect(x, glY, boxX + 240, boxY + 20, 100, 34)) {
            confirmClear_ = false;
        }
        glutPostRedisplay();
        return;
    }

    if (state == GLUT_DOWN) {
        if (pointInRect(x, glY, 112, windowHeight_ - 50, 44, 24)) {
            shapes_.clear();
            redo_.clear();
            polygonVertices_.clear();
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 166, windowHeight_ - 50, 44, 24)) {
            if (!shapes_.empty()) {
                redo_.push_back(shapes_.back());
                shapes_.pop_back();
            }
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 220, windowHeight_ - 50, 44, 24)) {
            if (!redo_.empty()) {
                shapes_.push_back(redo_.back());
                redo_.pop_back();
            }
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 274, windowHeight_ - 50, 44, 24)) {
            savePng();
            return;
        }
        if (pointInRect(x, glY, 328, windowHeight_ - 50, 44, 24)) {
            confirmClear_ = true;
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 382, windowHeight_ - 50, 54, 24)) {
            savePng();
            return;
        }
        if (pointInRect(x, glY, windowWidth_ - 260, windowHeight_ - 50, 48, 24)) {
            zoom_ = zoom_ > 0.5f ? zoom_ - 0.1f : 0.5f;
            canvas_.setView(zoom_, panX_, panY_);
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, windowWidth_ - 170, windowHeight_ - 50, 28, 24)) {
            zoom_ = zoom_ < 3.0f ? zoom_ + 0.1f : 3.0f;
            canvas_.setView(zoom_, panX_, panY_);
            glutPostRedisplay();
            return;
        }

        int toolY = windowHeight_ - 116;
        for (int i = 0; i < 9; ++i) {
            if (pointInRect(x, glY, 8, toolY - 38, 88, 34)) {
                tool_ = static_cast<Tool>(i);
                dragging_ = false;
                polygonVertices_.clear();
                draft_ = Shape{};
                glutPostRedisplay();
                return;
            }
            toolY -= 42;
        }

        int panelX = windowWidth_ - 208;
        Color palette[] = {
            {1.0f, 0.0f, 0.0f}, {0.0f, 0.7f, 0.35f}, {0.2f, 0.45f, 1.0f},
            {1.0f, 0.75f, 0.1f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f},
            {0.49f, 0.42f, 1.0f}, {1.0f, 0.42f, 0.65f}
        };
        for (int i = 0; i < 8; ++i) {
            int paletteX = panelX + (i % 4) * 48;
            int paletteY = windowHeight_ - 190 - (i / 4) * 38;
            if (pointInRect(x, glY, paletteX, paletteY - 22, 38, 28)) {
                color_ = palette[i];
                glutPostRedisplay();
                return;
            }
        }

        int yProps = windowHeight_ - 268;
        if (pointInRect(x, glY, panelX + 75, yProps - 4, 28, 24)) {
            strokeWidth_ = strokeWidth_ == 12 ? 1 : strokeWidth_ + 1;
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, panelX, yProps - 34, 180, 20)) {
            dashed_ = !dashed_;
            glutPostRedisplay();
            return;
        }

        auto adjustChannel = [&](float& channel, bool increase) {
            int value = static_cast<int>(channel * 255.0f);
            value = increase ? value + 16 : value - 16;
            if (value < 0) value = 0;
            if (value > 255) value = 255;
            channel = value / 255.0f;
        };
        if (pointInRect(x, glY, panelX, yProps - 88, 22, 18)) {
            adjustChannel(color_.r, false);
        } else if (pointInRect(x, glY, panelX + 62, yProps - 88, 22, 18)) {
            adjustChannel(color_.r, true);
        } else if (pointInRect(x, glY, panelX, yProps - 112, 22, 18)) {
            adjustChannel(color_.g, false);
        } else if (pointInRect(x, glY, panelX + 62, yProps - 112, 22, 18)) {
            adjustChannel(color_.g, true);
        } else if (pointInRect(x, glY, panelX, yProps - 136, 22, 18)) {
            adjustChannel(color_.b, false);
        } else if (pointInRect(x, glY, panelX + 62, yProps - 136, 22, 18)) {
            adjustChannel(color_.b, true);
        } else if (pointInRect(x, glY, panelX, yProps - 164, 180, 18)) {
            pointSize_ = pointSize_ == 16 ? 1 : pointSize_ + 1;
        } else {
            return;
        }
        glutPostRedisplay();
        return;
    }

    if (!canvas_.contains(x, glY)) {
        return;
    }
    Point point = canvas_.toCanvasPoint(x, glY);
    mouseCanvasX_ = point.x;
    mouseCanvasY_ = point.y;

    if (state == GLUT_DOWN) {
        dragging_ = true;
        dragStart_ = point;
        draft_ = Shape{};
        draft_.color = color_;
        draft_.width = tool_ == Tool::Eraser ? 14 : strokeWidth_;
        draft_.dashed = dashed_;

        switch (tool_) {
        case Tool::Point:
            draft_.type = ShapeType::Point;
            draft_.points = {point};
            draft_.width = pointSize_;
            pushShape(draft_);
            dragging_ = false;
            break;
        case Tool::Pencil:
            draft_.type = ShapeType::Freehand;
            draft_.points = {point};
            break;
        case Tool::Line:
            draft_.type = ShapeType::Line;
            draft_.points = {point, point};
            break;
        case Tool::Circle:
            draft_.type = ShapeType::Circle;
            draft_.center = point;
            draft_.radius = 0;
            break;
        case Tool::Rectangle:
            draft_.type = ShapeType::Rectangle;
            draft_.points = {point, point};
            break;
        case Tool::Polygon:
            polygonVertices_.push_back(point);
            dragging_ = false;
            break;
        case Tool::Eraser:
            draft_.type = ShapeType::Eraser;
            draft_.points = {point};
            break;
        case Tool::Fill:
            draft_.type = ShapeType::Fill;
            draft_.points = {point};
            pushShape(draft_);
            dragging_ = false;
            break;
        case Tool::Select:
            selectedShapeIndex_ = -1;
            for (int i = static_cast<int>(shapes_.size()) - 1; i >= 0; --i) {
                const Shape& shape = shapes_[i];
                int minX = point.x;
                int maxX = point.x;
                int minY = point.y;
                int maxY = point.y;
                if (!shape.points.empty()) {
                    minX = maxX = shape.points[0].x;
                    minY = maxY = shape.points[0].y;
                    for (const Point& vertex : shape.points) {
                        minX = std::min(minX, vertex.x);
                        maxX = std::max(maxX, vertex.x);
                        minY = std::min(minY, vertex.y);
                        maxY = std::max(maxY, vertex.y);
                    }
                } else if (shape.type == ShapeType::Circle) {
                    minX = shape.center.x - shape.radius;
                    maxX = shape.center.x + shape.radius;
                    minY = shape.center.y - shape.radius;
                    maxY = shape.center.y + shape.radius;
                }
                if (point.x >= minX - shape.width &&
                    point.x <= maxX + shape.width &&
                    point.y >= minY - shape.width &&
                    point.y <= maxY + shape.width) {
                    selectedShapeIndex_ = i;
                    break;
                }
            }
            dragging_ = false;
            break;
        }
    } else if (state == GLUT_UP) {
        if (dragging_ && (tool_ == Tool::Pencil || tool_ == Tool::Eraser ||
                          tool_ == Tool::Line || tool_ == Tool::Rectangle ||
                          tool_ == Tool::Circle)) {
            pushShape(draft_);
        }
        dragging_ = false;
        draft_ = Shape{};
    }
    glutPostRedisplay();
}

void Application::motion(int x, int y) {
    int glY = windowHeight_ - y;
    if (canvas_.contains(x, glY)) {
        Point point = canvas_.toCanvasPoint(x, glY);
        mouseCanvasX_ = point.x;
        mouseCanvasY_ = point.y;
    }

    if (dragging_ && canvas_.contains(x, glY)) {
        Point point = canvas_.toCanvasPoint(x, glY);
        if (tool_ == Tool::Pencil || tool_ == Tool::Eraser) {
            draft_.points.push_back(point);
        } else if (tool_ == Tool::Line || tool_ == Tool::Rectangle) {
            if (draft_.points.size() >= 2) {
                draft_.points[1] = point;
            }
        } else if (tool_ == Tool::Circle) {
            int dx = point.x - draft_.center.x;
            int dy = point.y - draft_.center.y;
            draft_.radius = static_cast<int>(std::sqrt(dx * dx + dy * dy));
        }
    }
    glutPostRedisplay();
}

void Application::keyboard(unsigned char key, int x, int y) {
    (void)x;
    (void)y;
    if (onboardingState_ != OnboardingState::Hidden) {
        if (key == 27) completeOnboarding();
        glutPostRedisplay();
        return;
    }
    if (key == 27) {
        dragging_ = false;
        polygonVertices_.clear();
        draft_ = Shape{};
    } else if (key == 13 && tool_ == Tool::Polygon) {
        if (polygonVertices_.size() >= 3) {
            Shape polygon;
            polygon.type = ShapeType::Polygon;
            polygon.points = polygonVertices_;
            polygon.color = color_;
            polygon.width = strokeWidth_;
            polygon.dashed = dashed_;
            pushShape(polygon);
        }
        polygonVertices_.clear();
    } else if (key == 26) {
        if (!shapes_.empty()) {
            redo_.push_back(shapes_.back());
            shapes_.pop_back();
        }
    } else if (key == 25) {
        if (!redo_.empty()) {
            shapes_.push_back(redo_.back());
            redo_.pop_back();
        }
    } else if (key == 19) {
        savePng();
    } else if (key == 127) {
        if (tool_ == Tool::Select && selectedShapeIndex_ >= 0 &&
            selectedShapeIndex_ < static_cast<int>(shapes_.size())) {
            redo_.push_back(shapes_[selectedShapeIndex_]);
            shapes_.erase(shapes_.begin() + selectedShapeIndex_);
            selectedShapeIndex_ = -1;
        } else {
            confirmClear_ = true;
        }
    } else if (key == '+' || key == '=') {
        strokeWidth_ = strokeWidth_ < 12 ? strokeWidth_ + 1 : 12;
        pointSize_ = pointSize_ < 16 ? pointSize_ + 1 : 16;
    } else if (key == '-' || key == '_') {
        strokeWidth_ = strokeWidth_ > 1 ? strokeWidth_ - 1 : 1;
        pointSize_ = pointSize_ > 1 ? pointSize_ - 1 : 1;
    } else if (key == 30) {
        zoom_ = zoom_ < 3.0f ? zoom_ + 0.1f : 3.0f;
        canvas_.setView(zoom_, panX_, panY_);
    }
    glutPostRedisplay();
}

void Application::special(int key, int x, int y) {
    (void)x;
    (void)y;
    if (key == GLUT_KEY_F5) {
        savePng();
    } else if (key == GLUT_KEY_LEFT) {
        panX_ -= 16;
    } else if (key == GLUT_KEY_RIGHT) {
        panX_ += 16;
    } else if (key == GLUT_KEY_UP) {
        panY_ += 16;
    } else if (key == GLUT_KEY_DOWN) {
        panY_ -= 16;
    }
    canvas_.setView(zoom_, panX_, panY_);
    glutPostRedisplay();
}

void Application::savePng() {
    const Rect& bounds = canvas_.bounds();
    if (bounds.width <= 0 || bounds.height <= 0) return;

    std::vector<unsigned char> rgba(static_cast<size_t>(bounds.width * bounds.height * 4));
    glReadPixels(bounds.x, bounds.y, bounds.width, bounds.height,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    FILE* file = std::fopen("mini-paint.png", "wb");
    if (!file) return;

    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png) {
        std::fclose(file);
        return;
    }
    png_infop info = png_create_info_struct(png);
    if (!info) {
        png_destroy_write_struct(&png, nullptr);
        std::fclose(file);
        return;
    }
    if (setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        std::fclose(file);
        return;
    }

    png_init_io(png, file);
    png_set_IHDR(png, info, static_cast<png_uint_32>(bounds.width),
                 static_cast<png_uint_32>(bounds.height), 8,
                 PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);

    std::vector<unsigned char> row(static_cast<size_t>(bounds.width * 3));
    for (int y = 0; y < bounds.height; ++y) {
        int sourceY = bounds.height - 1 - y;
        for (int x = 0; x < bounds.width; ++x) {
            size_t source = static_cast<size_t>((sourceY * bounds.width + x) * 4);
            size_t target = static_cast<size_t>(x * 3);
            row[target] = rgba[source];
            row[target + 1] = rgba[source + 1];
            row[target + 2] = rgba[source + 2];
        }
        png_write_row(png, row.data());
    }

    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    std::fclose(file);
}

namespace {

void drawRect(int x, int y, int width, int height, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_QUADS);
    glVertex2i(x, y);
    glVertex2i(x + width, y);
    glVertex2i(x + width, y + height);
    glVertex2i(x, y + height);
    glEnd();
}

void drawBorder(int x, int y, int width, int height, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_LINE_LOOP);
    glVertex2i(x, y);
    glVertex2i(x + width, y);
    glVertex2i(x + width, y + height);
    glVertex2i(x, y + height);
    glEnd();
}

void drawText(int x, int y, const std::string& text,
              FontWeight weight = FontWeight::Regular, int pixelSize = 14) {
    if (activeFontRenderer) {
        GLfloat color[4] = {0.957f, 0.961f, 0.969f, 1.0f};
        glGetFloatv(GL_CURRENT_COLOR, color);
        activeFontRenderer->drawText(x, y, text, color[0], color[1], color[2],
                                     pixelSize, weight, color[3]);
    }
}

const char* toolName(Tool tool) {
    switch (tool) {
    case Tool::Select: return "Select";
    case Tool::Point: return "Point";
    case Tool::Pencil: return "Pencil";
    case Tool::Line: return "Line";
    case Tool::Circle: return "Circle";
    case Tool::Rectangle: return "Rectangle";
    case Tool::Polygon: return "Polygon";
    case Tool::Eraser: return "Eraser";
    case Tool::Fill: return "Fill";
    }
    return "";
}

}

void Application::display() {
    glClear(GL_COLOR_BUFFER_BIT);
    updateLayout();

    drawRect(0, windowHeight_ - 68, windowWidth_, 68, 0.114f, 0.129f, 0.165f);
    drawRect(0, 30, 104, windowHeight_ - 98, 0.094f, 0.106f, 0.133f);
    drawRect(windowWidth_ - 220, 30, 220, windowHeight_ - 98, 0.094f, 0.106f, 0.133f);
    drawRect(0, 0, windowWidth_, 30, 0.114f, 0.129f, 0.165f);

    glColor3f(0.957f, 0.961f, 0.969f);
    drawText(18, windowHeight_ - 43, "Mini Paint");
    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(112, windowHeight_ - 43, "New");
    drawText(166, windowHeight_ - 43, "Undo");
    drawText(220, windowHeight_ - 43, "Redo");
    drawText(274, windowHeight_ - 43, "Save");
    drawText(328, windowHeight_ - 43, "Clear");
    drawText(382, windowHeight_ - 43, "Export");
    drawText(windowWidth_ - 260, windowHeight_ - 43, "Zoom -");
    char zoomText[32];
    std::snprintf(zoomText, sizeof(zoomText), "%d%%", static_cast<int>(zoom_ * 100.0f));
    drawText(windowWidth_ - 210, windowHeight_ - 43, zoomText);
    drawText(windowWidth_ - 170, windowHeight_ - 43, " +");
    drawText(windowWidth_ - 130, windowHeight_ - 43, toolName(tool_));

    drawRect(canvas_.bounds().x - 1, canvas_.bounds().y - 1,
             canvas_.bounds().width + 2, canvas_.bounds().height + 2,
             0.173f, 0.192f, 0.235f);
    drawRect(canvas_.bounds().x, canvas_.bounds().y,
             canvas_.bounds().width, canvas_.bounds().height, 1.0f, 1.0f, 1.0f);

    for (const Shape& shape : shapes_) {
        canvas_.drawShape(shape);
    }
    if (tool_ == Tool::Polygon && !polygonVertices_.empty()) {
        Shape polygonPreview;
        polygonPreview.type = ShapeType::Polygon;
        polygonPreview.points = polygonVertices_;
        polygonPreview.color = color_;
        polygonPreview.width = strokeWidth_;
        polygonPreview.dashed = dashed_;
        canvas_.drawShape(polygonPreview);
    }
    if (dragging_) {
        canvas_.drawShape(draft_);
    }

    const char* toolLabels[] = {"Select", "Point", "Pencil", "Line", "Circle",
                                "Rectangle", "Polygon", "Eraser", "Fill"};
    int toolY = windowHeight_ - 116;
    for (int i = 0; i < 9; ++i) {
        Tool candidate = static_cast<Tool>(i);
        if (candidate == tool_) {
            drawRect(8, toolY - 38, 88, 34, 0.310f, 0.549f, 1.0f);
            glColor3f(1.0f, 1.0f, 1.0f);
        } else {
            drawRect(8, toolY - 38, 88, 34, 0.114f, 0.129f, 0.165f);
            drawBorder(8, toolY - 38, 88, 34, 0.173f, 0.192f, 0.235f);
            glColor3f(0.631f, 0.655f, 0.702f);
        }
        drawText(18, toolY - 25, toolLabels[i]);
        toolY -= 42;
    }

    int panelX = windowWidth_ - 208;
    glColor3f(0.957f, 0.961f, 0.969f);
    drawText(panelX, windowHeight_ - 96, "Properties");
    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(panelX, windowHeight_ - 124, std::string("Tool: ") + toolName(tool_));
    drawText(panelX, windowHeight_ - 150, "Color");

    Color palette[] = {
        {1.0f, 0.0f, 0.0f}, {0.0f, 0.7f, 0.35f}, {0.2f, 0.45f, 1.0f},
        {1.0f, 0.75f, 0.1f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f},
        {0.49f, 0.42f, 1.0f}, {1.0f, 0.42f, 0.65f}
    };
    for (int i = 0; i < 8; ++i) {
        int x = panelX + (i % 4) * 48;
        int y = windowHeight_ - 190 - (i / 4) * 38;
        drawRect(x, y - 22, 38, 28, palette[i].r, palette[i].g, palette[i].b);
        drawBorder(x, y - 22, 38, 28, 0.173f, 0.192f, 0.235f);
    }

    int yProps = windowHeight_ - 268;
    drawText(panelX, yProps, "Stroke");
    drawRect(panelX + 75, yProps - 4, 28, 24, 0.114f, 0.129f, 0.165f);
    drawBorder(panelX + 75, yProps - 4, 28, 24, 0.173f, 0.192f, 0.235f);
    glColor3f(0.957f, 0.961f, 0.969f);
    drawText(panelX + 83, yProps + 4, std::to_string(strokeWidth_));

    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(panelX, yProps - 34, dashed_ ? "Style: Dashed" : "Style: Solid");

    char rgbText[64];
    std::snprintf(rgbText, sizeof(rgbText), "RGB %d %d %d",
                  static_cast<int>(color_.r * 255),
                  static_cast<int>(color_.g * 255),
                  static_cast<int>(color_.b * 255));
    drawText(panelX, yProps - 62, rgbText);
    drawText(panelX, yProps - 88, "R -          +");
    drawText(panelX, yProps - 112, "G -          +");
    drawText(panelX, yProps - 136, "B -          +");
    drawText(panelX, yProps - 164,
             std::string("Point size: ") + std::to_string(pointSize_));

    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(12, 9, std::string("Tool: ") + toolName(tool_));
    char coordinateText[64];
    std::snprintf(coordinateText, sizeof(coordinateText),
                  "Cursor: %d, %d", mouseCanvasX_, mouseCanvasY_);
    drawText(180, 9, coordinateText);
    char sizeText[64];
    std::snprintf(sizeText, sizeof(sizeText), "Canvas: %d x %d",
                  canvas_.bounds().width, canvas_.bounds().height);
    drawText(320, 9, sizeText);
    char zoomStatus[32];
    std::snprintf(zoomStatus, sizeof(zoomStatus), "Zoom: %d%%",
                  static_cast<int>(zoom_ * 100.0f));
    drawText(470, 9, zoomStatus);

    glColor3f(0.631f, 0.655f, 0.702f);
    if (tool_ == Tool::Polygon) {
        drawText(windowWidth_ - 500, 9, "Polygon: click vertices, Enter closes");
    } else if (tool_ == Tool::Circle) {
        drawText(windowWidth_ - 500, 9, "Circle: drag from center to radius");
    } else {
        drawText(windowWidth_ - 500, 9, "Left click or drag to draw | Esc cancels");
    }

    if (confirmClear_) {
        int boxW = 360;
        int boxH = 130;
        int boxX = (windowWidth_ - boxW) / 2;
        int boxY = (windowHeight_ - boxH) / 2;
        drawRect(boxX, boxY, boxW, boxH, 0.094f, 0.106f, 0.133f);
        drawBorder(boxX, boxY, boxW, boxH, 0.173f, 0.192f, 0.235f);
        glColor3f(0.957f, 0.961f, 0.969f);
        drawText(boxX + 20, boxY + boxH - 38, "Clear the entire canvas?");
        drawRect(boxX + 20, boxY + 20, 100, 34, 0.310f, 0.549f, 1.0f);
        drawRect(boxX + 240, boxY + 20, 100, 34, 0.173f, 0.192f, 0.235f);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(boxX + 48, boxY + 32, "Clear");
        drawText(boxX + 272, boxY + 32, "Cancel");
    }

    glutSwapBuffers();
}
