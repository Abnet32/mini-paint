cmake_minimum_required(VERSION 3.16)
project(MiniPaint LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FREEGLUT REQUIRED glut)
pkg_check_modules(LIBPNG REQUIRED libpng)
pkg_check_modules(FREETYPE REQUIRED freetype2)

execute_process(
    COMMAND fc-match -f %{file} "Lexend Deca:style=Regular"
    OUTPUT_VARIABLE LEXEND_FONT_PATH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT LEXEND_FONT_PATH)
    set(LEXEND_FONT_PATH "")
endif()
add_definitions(-DLEXEND_FONT_PATH="${LEXEND_FONT_PATH}")

add_executable(mini-paint
    src/main.cpp
    src/Application.cpp
    src/Canvas.cpp
    src/DrawingAlgorithms.cpp
    src/FontRenderer.cpp
)

target_include_directories(mini-paint PRIVATE
    include
    ${FREEGLUT_INCLUDE_DIRS}
    ${LIBPNG_INCLUDE_DIRS}
    ${FREETYPE_INCLUDE_DIRS}
)

target_link_libraries(mini-paint PRIVATE
    OpenGL::GL
    ${FREEGLUT_LIBRARIES}
    ${LIBPNG_LIBRARIES}
    ${FREETYPE_LIBRARIES}
)

enable_testing()
add_executable(algorithm-tests
    tests/algorithm_tests.cpp
    src/DrawingAlgorithms.cpp
)
target_include_directories(algorithm-tests PRIVATE include)
add_test(NAME drawing-algorithms COMMAND algorithm-tests)

