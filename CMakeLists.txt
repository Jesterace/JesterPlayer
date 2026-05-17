cmake_minimum_required(VERSION 3.16)

project(JesterPlayer VERSION 0.8.4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)
find_package(PkgConfig REQUIRED)
pkg_check_modules(TAGLIB REQUIRED taglib)

add_executable(jesterplayer
    src/main.cpp
    src/MainWindow.cpp
    src/TrackInfo.cpp
)

target_include_directories(jesterplayer PRIVATE
    src
    ${TAGLIB_INCLUDE_DIRS}
)

target_link_libraries(jesterplayer PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    ${TAGLIB_LIBRARIES}
)

target_compile_options(jesterplayer PRIVATE ${TAGLIB_CFLAGS_OTHER})

configure_file(
    packaging/jesterplayer.desktop.in
    ${CMAKE_BINARY_DIR}/jesterplayer.desktop
    @ONLY
)

install(TARGETS jesterplayer
    RUNTIME DESTINATION bin
)

install(FILES ${CMAKE_BINARY_DIR}/jesterplayer.desktop
    DESTINATION share/applications
)

install(FILES icons/jesterplayer.svg
    DESTINATION share/icons/hicolor/scalable/apps
)
