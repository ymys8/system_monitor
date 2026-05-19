cmake_minimum_required(VERSION 3.16)

project(
    backend
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(BACKEND_SOURCES
    src/main.cpp
    src/collectmanager.cpp
    src/collector.cpp
    src/pusher.cpp
)

add_executable(backend ${BACKEND_SOURCES})

target_include_directories(backend PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

find_package(Threads REQUIRED)

target_link_libraries(backend
    PRIVATE
        SystemMonitor::common
        Threads::Threads
)
