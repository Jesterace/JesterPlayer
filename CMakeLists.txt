cmake_minimum_required(VERSION 3.16)

project(JesterPlayer VERSION 0.9.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

if(WIN32)
    set(ENABLE_TAGLIB_DEFAULT OFF)
else()
    set(ENABLE_TAGLIB_DEFAULT ON)
endif()

option(ENABLE_TAGLIB "Enable TagLib metadata support" ${ENABLE_TAGLIB_DEFAULT})

if(ENABLE_TAGLIB)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TAGLIB REQUIRED taglib)
endif()

add_executable(jesterplayer WIN32
    src/main.cpp
    src/MainWindow.cpp
    src/TrackInfo.cpp
)

target_include_directories(jesterplayer PRIVATE
    src
)

target_link_libraries(jesterplayer PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
)

if(ENABLE_TAGLIB)
    target_include_directories(jesterplayer PRIVATE ${TAGLIB_INCLUDE_DIRS})
    target_link_libraries(jesterplayer PRIVATE ${TAGLIB_LIBRARIES})
    target_compile_options(jesterplayer PRIVATE ${TAGLIB_CFLAGS_OTHER})
    target_compile_definitions(jesterplayer PRIVATE JESTERPLAYER_HAS_TAGLIB)
endif()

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
