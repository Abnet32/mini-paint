#include <GL/glut.h>

void display()
{
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glPointSize(12.0f);

    glBegin(GL_POINTS);

        // Red point
        glColor3f(1.0f, 0.0f, 0.0f);
        glVertex2f(0.0f, 0.0f);
        // Green point  and  what about other
        // 
        glColor3f(0.0f, 1.0f, 0.0f);
        glVertex2f(-0.5f, 0.5f);

        // Blue point
        glColor3f(0.0f, 0.0f, 1.0f);
        glVertex2f(0.5f, -0.5f);

    glEnd();

    glFlush();
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_SINGLE | GLUT_RGB);
    glutInitWindowSize(900, 600);
    glutCreateWindow("Mini Paint");

    glutDisplayFunc(display);
    glutMainLoop();

    return 0;
}
