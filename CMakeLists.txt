cmake_minimum_required(VERSION 3.21)
project(SwitchToFreeBSD VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

add_executable(SwitchToFreeBSD
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)

target_link_libraries(SwitchToFreeBSD PRIVATE Qt6::Widgets)
target_compile_definitions(SwitchToFreeBSD PRIVATE
    SWITCH_SCRIPT_INSTALL_DIR="${CMAKE_INSTALL_PREFIX}/share/SwitchToFreeBSD"
)

install(TARGETS SwitchToFreeBSD RUNTIME DESTINATION bin)
install(PROGRAMS scripts/switch_vm DESTINATION share/SwitchToFreeBSD)
