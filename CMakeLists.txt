cmake_minimum_required(VERSION 3.14)
project(MiniKV)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_skiplist
        test/test_skiplist.cpp
        src/skiplist.cpp
)

add_executable(test_wal
        test/test_wal.cpp
        src/wal.cpp
)

target_include_directories(test_skiplist PRIVATE include)
target_include_directories(test_wal PRIVATE include)