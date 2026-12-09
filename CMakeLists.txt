cmake_minimum_required(VERSION 3.16)
project(nova-snip VERSION 1.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport DBus)
find_package(X11 REQUIRED)

add_executable(nova-snip
    src/main.cpp
    src/app.cpp
    src/common.cpp
    src/overlay.cpp
    src/canvas.cpp
    src/editor.cpp
    src/recorder.cpp
    src/mainwindow.cpp
    src/icons.cpp
    src/notifier.cpp
    src/style.cpp
    src/settingsdialog.cpp
    src/videowindow.cpp
)

target_include_directories(nova-snip PRIVATE ${X11_INCLUDE_DIR})
target_link_libraries(nova-snip PRIVATE Qt6::Widgets Qt6::PrintSupport Qt6::DBus ${X11_LIBRARIES})

install(TARGETS nova-snip RUNTIME DESTINATION bin)
