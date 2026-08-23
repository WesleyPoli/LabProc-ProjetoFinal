cmake_minimum_required(VERSION 3.16)
project(raspberry_remote_car LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(raspberry_car
    src/main.cpp
    src/hardware.cpp
    src/ultrasonic_sensor.cpp
    src/controller.cpp
    src/web_control_server.cpp
)

target_include_directories(raspberry_car PRIVATE include)
target_compile_options(raspberry_car PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(raspberry_car PRIVATE pthread)

include(CTest)
if(BUILD_TESTING)
    add_executable(controller_safety_test
        tests/test_controller.cpp
        src/controller.cpp
    )
    target_include_directories(controller_safety_test PRIVATE include)
    target_compile_options(controller_safety_test PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME controller_safety COMMAND controller_safety_test)
endif()

install(TARGETS raspberry_car RUNTIME DESTINATION bin)
