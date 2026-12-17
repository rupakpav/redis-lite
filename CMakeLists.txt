cmake_minimum_required(VERSION 3.20)
project(redis_lite LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Redis Lite requires Windows and Winsock 2.2")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(server src/server.cpp src/protocol.cpp src/store.cpp src/network.cpp)
add_executable(client src/client.cpp src/network.cpp)
target_link_libraries(server PRIVATE ws2_32)
target_link_libraries(client PRIVATE ws2_32)

include(CTest)
if(BUILD_TESTING)
    add_executable(unit_tests tests/unit_tests.cpp src/store.cpp src/protocol.cpp)
    target_include_directories(unit_tests PRIVATE src)
    add_test(NAME cpp_unit_tests COMMAND unit_tests)
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    add_test(NAME tcp_acceptance COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/acceptance.py"
        "$<TARGET_FILE:server>" "$<TARGET_FILE:client>")
    set_tests_properties(tcp_acceptance PROPERTIES TIMEOUT 60)
endif()
