cmake_minimum_required(VERSION 3.13)
project(umweltfuhler_protocol_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(protocol_test
    protocol_test.cpp
    ../src/protocol.cpp
)

target_include_directories(protocol_test PRIVATE ../include)
target_compile_options(protocol_test PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME protocol_test COMMAND protocol_test)
