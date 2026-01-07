#pragma once
#include <stdint.h>
#include <illfs/block.h>

#define ILLFS_MAX_BLOCKS_PER_INODE 12
#define ILLFS_MAX_STRING_SIZE 30

typedef enum {
    ILLFS_INODE_TYPE_FILE,
    ILLFS_INODE_TYPE_DIR
} IllFSInodeType;

typedef struct {
    uint8_t used;
    IllFSInodeType type;
    uint64_t size;
    uint64_t block_count;
    uint64_t blocks[ILLFS_MAX_BLOCKS_PER_INODE];
} IllFSInode;


typedef struct {
    uint64_t inode;
    char name[ILLFS_MAX_STRING_SIZE];
} IllFSDirectoryEntry;

typedef struct {
    uint64_t inode_count;
    IllFSDirectoryEntry entries[];
} IllFSDirectory;
