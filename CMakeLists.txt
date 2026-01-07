cmake_minimum_required(VERSION 4.0)
project(illfs C)

include_directories(include)
set(CMAKE_C_STANDARD 17)

add_library(illfs STATIC src/illfs.c
        include/illfs/inode.h
        include/illfs/block.h
        src/block.c)
add_executable(illfs_exe src/repl.c)
target_link_libraries(illfs_exe illfs)
