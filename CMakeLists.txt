cmake_minimum_required(VERSION 3.16)

project(JesterPlayer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(jesterplayer
    src/main.cpp
)

target_link_libraries(jesterplayer PRIVATE Qt6::Widgets)
