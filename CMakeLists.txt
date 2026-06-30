cmake_minimum_required(VERSION 3.14)
project(MiniKV)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_skiplist
        test/test_skiplist.cpp
        src/skiplist.cpp
        src/db.cpp
        test/test_db.cpp
)

add_executable(test_wal
        test/test_wal.cpp
        src/wal.cpp
        src/db.cpp
        src/skiplist.cpp
)

add_executable(test_db
        test/test_db.cpp
        src/db.cpp
        src/wal.cpp
        src/skiplist.cpp
        test/test_sstable.cpp
)

add_executable(test_sstable
        test/test_sstable.cpp
        src/sstable.cpp
)

target_include_directories(test_skiplist PRIVATE include)
target_include_directories(test_wal PRIVATE include)
target_include_directories(test_db PRIVATE include)
target_include_directories(test_sstable PRIVATE include)