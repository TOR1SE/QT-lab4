cmake_minimum_required(VERSION 3.16)

project(QT_Lab4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network Concurrent)

add_subdirectory(chatserver)
add_subdirectory(chatclient)
