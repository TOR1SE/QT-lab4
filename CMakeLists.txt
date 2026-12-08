cmake_minimum_required(VERSION 3.16)

project(QT_Lab4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# 本工程位于中文目录（QT实验4）。Qt Creator 默认的中文构建目录会让 moc
# 生成 AUTOGEN 临时文件时失败，这里把 AUTOGEN 目录挪到纯 ASCII 的系统临时目录。
string(REGEX MATCH "[^A-Za-z0-9:/_. +-\\\\]" NON_ASCII_IN_BINARY "${CMAKE_CURRENT_BINARY_DIR}")
if(NON_ASCII_IN_BINARY)
    set(_autogen "$ENV{TEMP}/qtlab4_autogen")
    if(_autogen MATCHES "[^A-Za-z0-9:/_. +-\\\\]")
        set(_autogen "C:/Windows/Temp/qtlab4_autogen")
    endif()
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network Concurrent)

add_subdirectory(chatserver)
add_subdirectory(chatclient)
add_subdirectory(chatdemo)
