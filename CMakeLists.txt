cmake_minimum_required(VERSION 3.20)
project(mpcalc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp" "include/*.hpp")

add_executable(mpcalc ${SOURCES})
target_include_directories(mpcalc PRIVATE include)

if(MSVC)
    target_compile_options(mpcalc PRIVATE /W4 /permissive-)
else()
    target_compile_options(mpcalc PRIVATE -Wall -Wextra -Wpedantic)
endif()