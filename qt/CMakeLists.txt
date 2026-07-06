cmake_minimum_required(VERSION 3.20)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

qt_add_executable(lab9_gui
    src/main.cpp
    src/main_window.cpp
    src/main_window.hpp
    src/api_client.cpp
    src/api_client.hpp
)

target_link_libraries(lab9_gui
    PRIVATE
        Qt6::Widgets
        Qt6::Network
)
