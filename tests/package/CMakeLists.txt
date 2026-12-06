# Consumer of the installed package (Package job): find_package(lever) then a test.
cmake_minimum_required(VERSION 3.28)
project(lever_consumer LANGUAGES CXX)

find_package(lever REQUIRED)
add_executable(consumer consumer.cpp)
target_link_libraries(consumer PRIVATE lever::lever)

enable_testing()
add_test(NAME consumer COMMAND consumer)
