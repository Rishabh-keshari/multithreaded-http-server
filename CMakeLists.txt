
cmake_minimum_required(VERSION 3.16)

project(MultithreadedHTTPServer
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(http_server
    src/server.cpp
    src/http.cpp
    src/thread_pool.cpp
)

target_include_directories(http_server PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(http_server PRIVATE
    Threads::Threads
)

target_compile_options(http_server PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
