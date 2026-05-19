cmake_minimum_required(VERSION 3.16)

project(
    server
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SERVER_SOURCES
    src/main.cpp
    src/manager.cpp
    src/collector.cpp
    src/crowserver.cpp
)

include(FetchContent)

FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG        asio-1-28-0
)

FetchContent_MakeAvailable(asio)

set(ASIO_INCLUDE_DIR ${asio_SOURCE_DIR}/asio/include CACHE PATH "" FORCE)

FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG        v1.2.0
)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
)

FetchContent_MakeAvailable(crow nlohmann_json)

add_executable(server ${SERVER_SOURCES})

target_include_directories(server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(server SYSTEM PRIVATE
    ${asio_SOURCE_DIR}/asio/include
    ${nlohmann_json_SOURCE_DIR}/include
    ${crow_SOURCE_DIR}/include
)

find_package(Threads REQUIRED)

target_link_libraries(server
    PRIVATE
        SystemMonitor::common
        Threads::Threads
        Crow::Crow
        nlohmann_json::nlohmann_json
)