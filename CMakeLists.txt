cmake_minimum_required(VERSION 3.10)
project(Girih LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(EGL REQUIRED egl)

add_executable(Girih 
  src/main.cpp
  lodepng/lodepng.cpp
  src/object/obj.cpp
  src/canvas/canvas.cpp
  src/param/parameter.cpp
  src/canvas/gpu_renderer_gl.cpp
)

target_compile_definitions(Girih PRIVATE GIRIH_USE_GPU)
target_include_directories(Girih PRIVATE ${OPENGL_INCLUDE_DIR} ${GLEW_INCLUDE_DIRS} ${EGL_INCLUDE_DIRS})
target_link_libraries(Girih PRIVATE ${OPENGL_LIBRARIES} ${GLEW_LIBRARIES} ${EGL_LIBRARIES})

