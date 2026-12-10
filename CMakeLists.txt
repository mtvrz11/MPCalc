cmake_minimum_required(VERSION 3.20)
project(mpcalc VERSION 1.0 LANGUAGES CXX)

# Vyžadujeme čisté C++20 bez proprietárních rozšíření
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Hlavičková knihovna (INTERFACE target)
add_library(mpcalc_lib INTERFACE)
target_include_directories(mpcalc_lib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Spustitelný program (výsledkem bude mpcalc.exe na Windows a mpcalc na Linuxu)
add_executable(mpcalc src/main.cpp)
target_link_libraries(mpcalc PRIVATE mpcalc_lib)

# Přísná varování překladače pro Windows (MSVC) i Linux (GCC/Clang)
if(MSVC)
    target_compile_options(mpcalc PRIVATE /W4 /permissive-)
else()
    target_compile_options(mpcalc PRIVATE -Wall -Wextra -Wpedantic)
endif()