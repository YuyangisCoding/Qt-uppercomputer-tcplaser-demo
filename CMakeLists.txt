cmake_minimum_required(VERSION 3.21)

project(QtTcpMotionDemo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

qt_standard_project_setup()

qt_add_executable(controller_app
    controller/main.cpp
    controller/ControllerWindow.cpp
    controller/ControllerWindow.hpp
    shared/LineProtocol.hpp
    shared/UiText.hpp
)

target_include_directories(controller_app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(controller_app PRIVATE
    Qt6::Widgets
    Qt6::Network
)

qt_add_executable(hardware_simulator
    hardware_simulator/main.cpp
    hardware_simulator/HardwareSimulatorWindow.cpp
    hardware_simulator/HardwareSimulatorWindow.hpp
    hardware_simulator/StageView.cpp
    hardware_simulator/StageView.hpp
    shared/LineProtocol.hpp
    shared/UiText.hpp
)

target_include_directories(hardware_simulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(hardware_simulator PRIVATE
    Qt6::Widgets
    Qt6::Network
)

set_target_properties(controller_app hardware_simulator PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

if(MSVC)
    target_compile_options(controller_app PRIVATE /W4 /permissive-)
    target_compile_options(hardware_simulator PRIVATE /W4 /permissive-)
else()
    target_compile_options(controller_app PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hardware_simulator PRIVATE -Wall -Wextra -Wpedantic)
endif()
