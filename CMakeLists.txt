

cmake_minimum_required(VERSION 3.20)

project(OS_DLK_10_Group5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(OS_DLK_10
    src/gui/main.cpp
)

target_link_libraries(OS_DLK_10 PRIVATE Qt6::Widgets)
