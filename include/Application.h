#pragma once

#include "Canvas.h"
#include "Shape.h"
#include <vector>

enum class Tool {
    Select,
    Point,
    Pencil,
    Line,
    Circle,
    Rectangle,
    Polygon,
    Eraser,
    Fill
};

enum class OnboardingState {
    Welcome,
    Tour,
    Hidden
};

enum class FontWeight {
    Regular,
    Medium,
    SemiBold,
    Bold
};

class Application {
public:
    Application();
    void run(int argc, char** argv);

private:
    static Application* instance;

    Canvas canvas_;
    Tool tool_ = Tool::Pencil;
    Color color_{0.0f, 0.0f, 0.0f};
    int strokeWidth_ = 2;
    int pointSize_ = 6;
    bool dashed_ = false;
    int mouseCanvasX_ = 0;
    int mouseCanvasY_ = 0;
    bool confirmClear_ = false;
    bool onboardingCompleted_ = false;
    OnboardingState onboardingState_ = OnboardingState::Welcome;
    int onboardingStep_ = 0;
    float zoom_ = 1.0f;
    int panX_ = 0;
    int panY_ = 0;
    int selectedShapeIndex_ = -1;

    std::vector<Shape> shapes_;
    std::vector<Shape> redo_;
    Shape draft_;
    std::vector<Point> polygonVertices_;
    Point dragStart_{};
    bool dragging_ = false;

    void updateLayout();
    void pushShape(const Shape& shape);
    void savePng();
    void loadOnboardingSettings();
    void saveOnboardingSettings();
    void replayTutorial();
    Rect tourTargetRect() const;
    Rect tourPopoverRect() const;
    void completeOnboarding();
    bool handleOnboardingMouse(int x, int glY);
    void drawOnboarding();

    static void displayCallback();
    static void reshapeCallback(int width, int height);
    static void mouseCallback(int button, int state, int x, int y);
    static void motionCallback(int x, int y);
    static void keyboardCallback(unsigned char key, int x, int y);
    static void specialCallback(int key, int x, int y);

    void display();
    void reshape(int width, int height);
    void mouse(int button, int state, int x, int y);
    void motion(int x, int y);
    void keyboard(unsigned char key, int x, int y);
    void special(int key, int x, int y);

    int windowWidth_ = 1280;
    int windowHeight_ = 800;
};
