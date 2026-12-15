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

find_program(FONTCONFIG_EXECUTABLE fc-match REQUIRED)
execute_process(
    COMMAND ${FONTCONFIG_EXECUTABLE} -f "%{family}" "Inter:style=Regular"
    OUTPUT_VARIABLE MATCHED_FONT_FAMILY
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(MATCHED_FONT_FAMILY MATCHES "^Inter([,]|$)")
    set(MINI_PAINT_FONT_FAMILY "Inter")
else()
    set(MINI_PAINT_FONT_FAMILY "Noto Sans")
endif()

foreach(FONT_WEIGHT IN ITEMS REGULAR MEDIUM SEMIBOLD BOLD)
    if(FONT_WEIGHT STREQUAL "REGULAR")
        set(FONT_STYLE "Regular")
    elseif(FONT_WEIGHT STREQUAL "MEDIUM")
        set(FONT_STYLE "Medium")
    elseif(FONT_WEIGHT STREQUAL "SEMIBOLD")
        set(FONT_STYLE "SemiBold")
    else()
        set(FONT_STYLE "Bold")
    endif()
    execute_process(
        COMMAND ${FONTCONFIG_EXECUTABLE} -f "%{file}" "${MINI_PAINT_FONT_FAMILY}:style=${FONT_STYLE}"
        OUTPUT_VARIABLE FONT_${FONT_WEIGHT}_PATH
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endforeach()

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(include/FontPaths.h.in
               "${CMAKE_CURRENT_BINARY_DIR}/generated/FontPaths.h" @ONLY)

add_executable(mini-paint
    src/main.cpp
    src/Application.cpp
    src/Canvas.cpp
    src/DrawingAlgorithms.cpp
    src/FontRenderer.cpp
)

target_include_directories(mini-paint PRIVATE
    include
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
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

