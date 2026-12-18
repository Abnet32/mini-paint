#include "Application.h"
#include "DrawingAlgorithms.h"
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
    glutDisplayFunc(displayCallback);
    glutReshapeFunc(reshapeCallback);
    glutMouseFunc(mouseCallback);
    glutMotionFunc(motionCallback);
    glutPassiveMotionFunc(motionCallback);
    glutKeyboardFunc(keyboardCallback);
    glutSpecialFunc(specialCallback);
    glClearColor(0.067f, 0.075f, 0.094f, 1.0f);
    glutMainLoop();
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
    if (onboardingState_ == OnboardingState::Tour) {
        if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
            handleOnboardingMouse(x, glY);
        }
        glutPostRedisplay();
        return;
    }
    if (onboardingState_ == OnboardingState::Welcome &&
        button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        int cardWidth = std::min(500, std::max(1, windowWidth_ - 32));
        int cardHeight = std::min(300, std::max(1, windowHeight_ - 32));
        int cardX = (windowWidth_ - cardWidth) / 2;
        int cardY = (windowHeight_ - cardHeight) / 2;
        bool startTour = pointInRect(x, glY, cardX + 34, cardY + 28, 158, 42);
        bool skipTour = pointInRect(x, glY, cardX + 218, cardY + 28, 130, 42);
        if (startTour || skipTour) {
            handleOnboardingMouse(x, glY);
            glutPostRedisplay();
            return;
        }
        completeOnboarding();
    }

    if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN &&
        tool_ == Tool::Polygon) {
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
        if (pointInRect(x, glY, 144, windowHeight_ - 50, 44, 24)) {
            shapes_.clear();
            redo_.clear();
            polygonVertices_.clear();
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 198, windowHeight_ - 50, 48, 24)) {
            if (!shapes_.empty()) {
                redo_.push_back(shapes_.back());
                shapes_.pop_back();
            }
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 252, windowHeight_ - 50, 48, 24)) {
            if (!redo_.empty()) {
                shapes_.push_back(redo_.back());
                redo_.pop_back();
            }
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 306, windowHeight_ - 50, 48, 24)) {
            savePng();
            return;
        }
        if (pointInRect(x, glY, 360, windowHeight_ - 50, 48, 24)) {
            confirmClear_ = true;
            glutPostRedisplay();
            return;
        }
        if (pointInRect(x, glY, 414, windowHeight_ - 50, 54, 24)) {
            savePng();
            return;
        }
        if (pointInRect(x, glY, 474, windowHeight_ - 50, 48, 24)) {
            replayTutorial();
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

    if (state == GLUT_UP) {
        if (dragging_) {
            Point point = canvas_.clampToCanvas(canvas_.toCanvasPoint(x, glY));
            if (tool_ == Tool::Pencil || tool_ == Tool::Eraser) {
                if (draft_.points.empty() ||
                    draft_.points.back().x != point.x ||
                    draft_.points.back().y != point.y) {
                    draft_.points.push_back(point);
                }
            } else if (tool_ == Tool::Line || tool_ == Tool::Rectangle) {
                if (draft_.points.size() >= 2) draft_.points[1] = point;
            } else if (tool_ == Tool::Circle) {
                int dx = point.x - draft_.center.x;
                int dy = point.y - draft_.center.y;
                draft_.radius = static_cast<int>(std::sqrt(dx * dx + dy * dy));
            }
            if (tool_ == Tool::Pencil || tool_ == Tool::Eraser ||
                tool_ == Tool::Line || tool_ == Tool::Rectangle ||
                tool_ == Tool::Circle) {
                pushShape(draft_);
            }
        }
        dragging_ = false;
        draft_ = Shape{};
        glutPostRedisplay();
        return;
    }

    if (!canvas_.contains(x, glY)) {
        return;
    }
    Point point = canvas_.clampToCanvas(canvas_.toCanvasPoint(x, glY));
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

    if (dragging_) {
        Point point = canvas_.clampToCanvas(canvas_.toCanvasPoint(x, glY));
        if (tool_ == Tool::Pencil || tool_ == Tool::Eraser) {
            if (draft_.points.empty() ||
                draft_.points.back().x != point.x ||
                draft_.points.back().y != point.y) {
                draft_.points.push_back(point);
            }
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
    if (bounds.width <= 0 || bounds.height <= 0) {
        std::cerr << "Cannot export PNG: canvas has invalid dimensions.\n";
        return;
    }

    GLint previousDrawBuffer = GL_BACK;
    GLint previousReadBuffer = GL_BACK;
    GLint previousScissor[4]{};
    GLboolean scissorEnabled = glIsEnabled(GL_SCISSOR_TEST);
    GLfloat previousClearColor[4]{};
    glGetIntegerv(GL_DRAW_BUFFER, &previousDrawBuffer);
    glGetIntegerv(GL_READ_BUFFER, &previousReadBuffer);
    glGetIntegerv(GL_SCISSOR_BOX, previousScissor);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, previousClearColor);
    glDrawBuffer(GL_BACK);
    glEnable(GL_SCISSOR_TEST);
    glScissor(bounds.x, bounds.y, bounds.width, bounds.height);
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    for (Shape& shape : shapes_) {
        canvas_.drawShape(shape);
    }

    std::vector<unsigned char> rgba(static_cast<size_t>(bounds.width * bounds.height * 4));
    glReadBuffer(GL_BACK);
    glReadPixels(bounds.x, bounds.y, bounds.width, bounds.height,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glDrawBuffer(static_cast<GLenum>(previousDrawBuffer));
    glReadBuffer(static_cast<GLenum>(previousReadBuffer));
    glScissor(previousScissor[0], previousScissor[1],
              previousScissor[2], previousScissor[3]);
    if (!scissorEnabled) glDisable(GL_SCISSOR_TEST);
    glClearColor(previousClearColor[0], previousClearColor[1],
                 previousClearColor[2], previousClearColor[3]);

    FILE* file = std::fopen("mini-paint.png", "wb");
    if (!file) {
        std::perror("Cannot export mini-paint.png");
        return;
    }

    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png) {
        std::cerr << "Cannot export PNG: failed to create the libpng writer.\n";
        std::fclose(file);
        return;
    }
    png_infop info = png_create_info_struct(png);
    if (!info) {
        std::cerr << "Cannot export PNG: failed to create libpng image metadata.\n";
        png_destroy_write_struct(&png, nullptr);
        std::fclose(file);
        return;
    }
    if (setjmp(png_jmpbuf(png))) {
        std::cerr << "Cannot export PNG: libpng failed while writing the image.\n";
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

void drawRoundedRect(int x, int y, int width, int height, float radius,
                     float r, float g, float b) {
    radius = std::min(radius, std::min(width, height) / 2.0f);
    glColor3f(r, g, b);
    glBegin(GL_POLYGON);
    const float centers[4][2] = {
        {x + radius, y + radius},
        {x + width - radius, y + radius},
        {x + width - radius, y + height - radius},
        {x + radius, y + height - radius}
    };
    const float starts[] = {180.0f, 270.0f, 0.0f, 90.0f};
    for (int corner = 0; corner < 4; ++corner) {
        for (int step = 0; step <= 5; ++step) {
            float angle = (starts[corner] + 18.0f * step) * 0.0174532925f;
            glVertex2f(centers[corner][0] + std::cos(angle) * radius,
                       centers[corner][1] + std::sin(angle) * radius);
        }
    }
    glEnd();
}

void drawTranslucentRect(int x, int y, int width, int height, float alpha) {
    if (width <= 0 || height <= 0) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.04f, 0.05f, 0.07f, alpha);
    glBegin(GL_QUADS);
    glVertex2i(x, y);
    glVertex2i(x + width, y);
    glVertex2i(x + width, y + height);
    glVertex2i(x, y + height);
    glEnd();
    glDisable(GL_BLEND);
}

void drawText(int x, int y, const std::string& text,
              FontWeight weight, int pixelSize);

int textWidth(const std::string& text, int pixelSize, FontWeight weight) {
    void* font = pixelSize >= 16 ? GLUT_BITMAP_HELVETICA_18 : GLUT_BITMAP_HELVETICA_12;
    int width = 0;
    for (unsigned char character : text) {
        width += glutBitmapWidth(font, character);
    }
    return width + (weight == FontWeight::Bold ? 2 :
                    weight == FontWeight::Regular ? 0 : 1);
}

void drawOnboardingButton(int x, int y, int width, int height,
                          const std::string& label, bool primary, bool enabled = true) {
    if (primary && enabled) {
        drawRoundedRect(x, y, width, height, 6.0f, 0.310f, 0.549f, 1.0f);
    } else {
        drawRoundedRect(x, y, width, height, 6.0f,
                        enabled ? 0.153f : 0.12f,
                        enabled ? 0.173f : 0.13f,
                        enabled ? 0.216f : 0.16f);
        drawBorder(x, y, width, height, 0.20f, 0.23f, 0.28f);
    }
    if (enabled) {
        glColor3f(0.957f, 0.961f, 0.969f);
    } else {
        glColor3f(0.45f, 0.48f, 0.54f);
    }
    int labelWidth = textWidth(label, 13, FontWeight::Medium);
    drawText(x + (width - labelWidth) / 2, y + (height - 13) / 2 + 3,
             label, FontWeight::Medium, 13);
}

std::vector<std::string> wrapOnboardingText(const std::string& text, int maxWidth) {
    std::vector<std::string> lines;
    std::string line;
    std::string word;
    auto appendWord = [&]() {
        if (word.empty()) return;
        std::string candidate = line.empty() ? word : line + " " + word;
        int candidateWidth = textWidth(candidate, 13, FontWeight::Regular);
        if (!line.empty() && candidateWidth > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char character : text) {
        if (character == ' ') appendWord();
        else word.push_back(character);
    }
    appendWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void drawText(int x, int y, const std::string& text,
              FontWeight weight = FontWeight::Medium, int pixelSize = 14) {
    void* font = pixelSize >= 16 ? GLUT_BITMAP_HELVETICA_18 : GLUT_BITMAP_HELVETICA_12;
    int fontHeight = pixelSize >= 16 ? 18 : 12;
    auto drawAt = [&](int offsetX, int offsetY) {
        glRasterPos2i(x + offsetX, y - fontHeight + 2 + offsetY);
        for (unsigned char character : text) {
            glutBitmapCharacter(font, character);
        }
    };

    drawAt(0, 0);
    if (weight != FontWeight::Regular) drawAt(1, 0);
    if (weight == FontWeight::SemiBold || weight == FontWeight::Bold) {
        drawAt(0, 1);
    }
    if (weight == FontWeight::Bold) drawAt(1, 1);
}

}

void Application::completeOnboarding() {
    onboardingCompleted_ = true;
    onboardingState_ = OnboardingState::Hidden;
    saveOnboardingSettings();
}

Rect Application::tourTargetRect() const {
    switch (onboardingStep_) {
    case 0:
        return {0, windowHeight_ - 68, windowWidth_, 68};
    case 1:
        return {0, 30, 104, windowHeight_ - 98};
    case 2:
        return canvas_.bounds();
    case 3:
        return {windowWidth_ - 208, windowHeight_ - 250, 192, 90};
    case 4:
        return {windowWidth_ - 220, 30, 220, windowHeight_ - 98};
    case 5:
        return {198, windowHeight_ - 68, 102, 68};
    case 6:
        return {306, windowHeight_ - 68, 162, 68};
    case 7:
        return {0, 0, windowWidth_, 30};
    default:
        return {0, 0, 0, 0};
    }
}

Rect Application::tourPopoverRect() const {
    int preferredWidth = onboardingStep_ == 2 ? 198 : 380;
    int preferredHeight = onboardingStep_ == 2 ? 318 : 238;
    int width = std::min(preferredWidth, std::max(1, windowWidth_ - 32));
    int height = std::min(preferredHeight, std::max(1, windowHeight_ - 32));
    int x = 120;
    int y = (windowHeight_ - height) / 2;

    switch (onboardingStep_) {
    case 0:
        x = 160;
        y = windowHeight_ - height - 84;
        break;
    case 1:
        x = 120;
        break;
    case 2:
        x = windowWidth_ - width - 12;
        break;
    case 3:
    case 4:
    case 6:
        x = 120;
        break;
    case 5:
        x = windowWidth_ - width - 24;
        break;
    case 7:
        x = (windowWidth_ - width) / 2;
        y = 42;
        break;
    default:
        break;
    }

    int maxX = std::max(0, windowWidth_ - width);
    int maxY = std::max(0, windowHeight_ - height);
    x = std::clamp(x, 0, maxX);
    y = std::clamp(y, 0, maxY);
    return {x, y, width, height};
}

bool Application::handleOnboardingMouse(int x, int glY) {
    if (onboardingState_ == OnboardingState::Welcome) {
        int cardWidth = std::min(500, std::max(1, windowWidth_ - 32));
        int cardHeight = std::min(300, std::max(1, windowHeight_ - 32));
        int cardX = (windowWidth_ - cardWidth) / 2;
        int cardY = (windowHeight_ - cardHeight) / 2;
        if (pointInRect(x, glY, cardX + 34, cardY + 28, 158, 42)) {
            onboardingStep_ = 0;
            onboardingState_ = OnboardingState::Tour;
        } else if (pointInRect(x, glY, cardX + 218, cardY + 28, 130, 42)) {
            completeOnboarding();
        }
        return true;
    }

    if (onboardingState_ != OnboardingState::Tour) return true;
    if (onboardingStep_ >= 8) {
        int cardWidth = std::min(470, std::max(1, windowWidth_ - 32));
        int cardHeight = std::min(250, std::max(1, windowHeight_ - 32));
        int cardX = (windowWidth_ - cardWidth) / 2;
        int cardY = (windowHeight_ - cardHeight) / 2;
        if (pointInRect(x, glY, cardX + cardWidth - 150, cardY + 18, 132, 40)) {
            completeOnboarding();
        } else if (pointInRect(x, glY, cardX + 18, cardY + 18, 90, 40)) {
            onboardingStep_ = 7;
        }
        return true;
    }

    Rect card = tourPopoverRect();
    int previousX = card.x + (onboardingStep_ == 2 ? 10 : 18);
    int previousWidth = onboardingStep_ == 2 ? 54 : 82;
    int skipX = card.x + (onboardingStep_ == 2 ? 70 : 108);
    int skipWidth = onboardingStep_ == 2 ? 44 : 82;
    int nextX = card.x + (onboardingStep_ == 2 ? card.width - 60 : card.width - 100);
    int nextWidth = onboardingStep_ == 2 ? 50 : 82;
    if (pointInRect(x, glY, previousX, card.y + 16, previousWidth, 38)) {
        if (onboardingStep_ > 0) --onboardingStep_;
    } else if (pointInRect(x, glY, skipX, card.y + 16, skipWidth, 38)) {
        completeOnboarding();
    } else if (pointInRect(x, glY, nextX, card.y + 16, nextWidth, 38)) {
        ++onboardingStep_;
    }
    return true;
}

void Application::drawOnboarding() {
    static const char* stepTitles[] = {
        "Top Toolbar", "Drawing Tools", "Drawing Canvas", "Color Palette",
        "Properties Panel", "Undo and Redo", "Save and Export", "Status Bar"
    };
    static const char* stepMessages[] = {
        "Your workspace controls live here. Create a new drawing, undo or redo actions, save your artwork, and access other useful commands.",
        "Choose your drawing tool here. You can draw points, freehand strokes, lines, rectangles, circles, polygons, and erase unwanted parts.",
        "This is your creative space. Click or drag to draw. Your artwork stays here while you switch between tools.",
        "Choose your favorite color or customize your own RGB color to personalize your artwork.",
        "Customize your selected tool here. Adjust stroke thickness, point size, line styles, and other drawing settings.",
        "Made a mistake? Undo your last action or redo it whenever you need.",
        "Save your creative work and export your drawing as an image so you can share it.",
        "Keep track of your selected tool, cursor coordinates, canvas dimensions, and zoom level."
    };

    if (onboardingState_ == OnboardingState::Hidden) return;
    if (onboardingState_ == OnboardingState::Welcome) {
        drawTranslucentRect(0, 0, windowWidth_, windowHeight_, 0.78f);
        int width = std::min(500, std::max(1, windowWidth_ - 32));
        int height = std::min(300, std::max(1, windowHeight_ - 32));
        int x = (windowWidth_ - width) / 2;
        int y = (windowHeight_ - height) / 2;
        drawRoundedRect(x, y, width, height, 8.0f, 0.133f, 0.153f, 0.192f);
        drawBorder(x, y, width, height, 0.20f, 0.23f, 0.29f);
        drawRoundedRect(x + 32, y + height - 86, 46, 46, 8.0f,
                        0.310f, 0.549f, 1.0f);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(x + 43, y + height - 57, "M", FontWeight::Bold, 24);
        glColor3f(0.957f, 0.961f, 0.969f);
        drawText(x + 94, y + height - 56, "Welcome to Mini Paint!",
                 FontWeight::Bold, 22);
        glColor3f(0.631f, 0.655f, 0.702f);
        auto lines = wrapOnboardingText(
            "Your creative workspace is ready. Let's take a quick tour to discover the tools and features.",
            width - 64);
        int lineY = y + height - 112;
        for (const std::string& line : lines) {
            drawText(x + 34, lineY, line, FontWeight::Regular, 14);
            lineY -= 22;
        }
        drawOnboardingButton(x + 34, y + 28, 158, 42, "Start Tour", true);
        glColor3f(0.631f, 0.655f, 0.702f);
        drawText(x + 230, y + 42, "Skip Tour", FontWeight::Medium, 13);
        return;
    }

    if (onboardingStep_ == 8) {
        drawTranslucentRect(0, 0, windowWidth_, windowHeight_, 0.76f);
        int width = std::min(470, std::max(1, windowWidth_ - 32));
        int height = std::min(250, std::max(1, windowHeight_ - 32));
        int x = (windowWidth_ - width) / 2;
        int y = (windowHeight_ - height) / 2;
        drawRoundedRect(x, y, width, height, 8.0f, 0.133f, 0.153f, 0.192f);
        drawBorder(x, y, width, height, 0.20f, 0.23f, 0.29f);
        drawRoundedRect(x + 30, y + height - 78, 42, 42, 8.0f,
                        0.310f, 0.549f, 1.0f);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(x + 39, y + height - 52, "M", FontWeight::Bold, 22);
        glColor3f(0.957f, 0.961f, 0.969f);
        drawText(x + 88, y + height - 52, "You're all set!",
                 FontWeight::Bold, 21);
        glColor3f(0.631f, 0.655f, 0.702f);
        auto lines = wrapOnboardingText(
            "You now know the essentials of Mini Paint. Have fun creating!",
            width - 60);
        int lineY = y + height - 112;
        for (const std::string& line : lines) {
            drawText(x + 30, lineY, line, FontWeight::Regular, 14);
            lineY -= 22;
        }
        drawRoundedRect(x + 30, y + 74, width - 60, 4, 2.0f,
                        0.18f, 0.21f, 0.26f);
        drawRoundedRect(x + 30, y + 74, width - 60, 4, 2.0f,
                        0.310f, 0.549f, 1.0f);
        drawOnboardingButton(x + width - 150, y + 18, 132, 40,
                             "Finish Tour", true);
        glColor3f(0.631f, 0.655f, 0.702f);
        drawText(x + 24, y + 32, "Previous", FontWeight::Medium, 13);
        glColor3f(0.631f, 0.655f, 0.702f);
        drawText(x + 30, y + height - 32, "Step 9 of 9", FontWeight::Medium, 12);
        return;
    }

    Rect target = tourTargetRect();
    int targetX = std::clamp(target.x, 0, windowWidth_);
    int targetY = std::clamp(target.y, 0, windowHeight_);
    int targetRight = std::clamp(target.x + target.width, 0, windowWidth_);
    int targetTop = std::clamp(target.y + target.height, 0, windowHeight_);
    drawTranslucentRect(0, targetTop, windowWidth_, windowHeight_ - targetTop, 0.72f);
    drawTranslucentRect(0, 0, windowWidth_, targetY, 0.72f);
    drawTranslucentRect(0, targetY, targetX, targetTop - targetY, 0.72f);
    drawTranslucentRect(targetRight, targetY, windowWidth_ - targetRight,
                        targetTop - targetY, 0.72f);
    glColor3f(0.310f, 0.549f, 1.0f);
    glLineWidth(3.0f);
    drawBorder(targetX - 2, targetY - 2, targetRight - targetX + 4,
               targetTop - targetY + 4, 0.310f, 0.549f, 1.0f);
    glLineWidth(1.0f);

    Rect card = tourPopoverRect();
    drawRoundedRect(card.x, card.y, card.width, card.height, 7.0f,
                    0.133f, 0.153f, 0.192f);
    drawBorder(card.x, card.y, card.width, card.height,
               0.20f, 0.23f, 0.29f);
    drawRoundedRect(card.x + 18, card.y + card.height - 14,
                    card.width - 36, 4, 2.0f, 0.18f, 0.21f, 0.26f);
    drawRoundedRect(card.x + 18, card.y + card.height - 14,
                    static_cast<int>((card.width - 36) *
                                     static_cast<float>(onboardingStep_ + 1) / 9.0f),
                    4, 2.0f, 0.310f, 0.549f, 1.0f);

    std::string stepText = "Step " + std::to_string(onboardingStep_ + 1) + " of 9";
    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(card.x + 20, card.y + card.height - 42, stepText,
             FontWeight::Medium, 12);
    glColor3f(0.957f, 0.961f, 0.969f);
    drawText(card.x + 20, card.y + card.height - 68,
             stepTitles[onboardingStep_], FontWeight::SemiBold, 17);
    glColor3f(0.78f, 0.80f, 0.84f);
    int textWidth = card.width - 40;
    auto lines = wrapOnboardingText(stepMessages[onboardingStep_], textWidth);
    int lineY = card.y + card.height - 98;
    for (const std::string& line : lines) {
        drawText(card.x + 20, lineY, line, FontWeight::Regular, 13);
        lineY -= 19;
    }

    if (onboardingStep_ == 2) {
        drawOnboardingButton(card.x + 10, card.y + 16, 54, 38,
                             "Prev", false, onboardingStep_ > 0);
        drawOnboardingButton(card.x + 70, card.y + 16, 44, 38,
                             "Skip", false);
        drawOnboardingButton(card.x + card.width - 60, card.y + 16, 50, 38,
                             "Next", true);
    } else {
        drawOnboardingButton(card.x + 18, card.y + 16, 82, 38,
                             "Previous", false, onboardingStep_ > 0);
        drawOnboardingButton(card.x + 108, card.y + 16, 82, 38,
                             "Skip", false);
        drawOnboardingButton(card.x + card.width - 100, card.y + 16, 82, 38,
                             "Next", true);
    }
}

namespace {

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
    drawText(18, windowHeight_ - 44, "Mini Paint", FontWeight::Bold, 20);
    glColor3f(0.631f, 0.655f, 0.702f);
    drawText(144, windowHeight_ - 43, "New");
    drawText(198, windowHeight_ - 43, "Undo");
    drawText(252, windowHeight_ - 43, "Redo");
    drawText(306, windowHeight_ - 43, "Save");
    drawText(360, windowHeight_ - 43, "Clear");
    drawText(414, windowHeight_ - 43, "Export");
    drawText(474, windowHeight_ - 43, "Help", FontWeight::Medium, 13);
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

    for (Shape& shape : shapes_) {
        canvas_.drawShape(shape);
    }
    if (tool_ == Tool::Polygon && !polygonVertices_.empty()) {
        Shape polygonPreview;
        polygonPreview.type = ShapeType::Freehand;
        polygonPreview.points = polygonVertices_;
        polygonPreview.color = color_;
        polygonPreview.width = strokeWidth_;
        polygonPreview.dashed = dashed_;
        canvas_.drawShape(polygonPreview);
        std::vector<Point> previewEdge;
        DrawingAlgorithms::ddaLine(polygonVertices_.back(),
                                   {mouseCanvasX_, mouseCanvasY_}, previewEdge);
        canvas_.drawRasterPreview(previewEdge, color_, strokeWidth_, dashed_);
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
        drawText(18, toolY - 25, toolLabels[i], FontWeight::Medium, 13);
        toolY -= 42;
    }

    int panelX = windowWidth_ - 208;
    glColor3f(0.957f, 0.961f, 0.969f);
    drawText(panelX, windowHeight_ - 96, "Properties", FontWeight::SemiBold, 16);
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
    switch (tool_) {
    case Tool::Point:
        drawText(windowWidth_ - 500, 9, "Click the canvas to place a point");
        break;
    case Tool::Line:
        drawText(windowWidth_ - 500, 9, "Drag between the line endpoints");
        break;
    case Tool::Circle:
        drawText(windowWidth_ - 500, 9, "Drag from the center to set radius");
        break;
    case Tool::Rectangle:
        drawText(windowWidth_ - 500, 9, "Drag between opposite corners");
        break;
    case Tool::Polygon:
        drawText(windowWidth_ - 500, 9, "Click vertices; right-click or Enter to finish");
        break;
    case Tool::Fill:
        drawText(windowWidth_ - 500, 9, "Click a canvas area to fill it");
        break;
    case Tool::Eraser:
        drawText(windowWidth_ - 500, 9, "Drag across a stroke to erase it");
        break;
    case Tool::Pencil:
        drawText(windowWidth_ - 500, 9, "Drag on the canvas to draw freely");
        break;
    case Tool::Select:
        drawText(windowWidth_ - 500, 9, "Click a shape, then Delete to remove");
        break;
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

    drawOnboarding();
    glutSwapBuffers();
}
