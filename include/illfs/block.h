#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ILLFS_BLOCK_SIZE 4096
#define ILLFS_MAGIC 0x494C4C4653000000ULL  // "ILLFS\0\0\0"
#define ILLFS_VERSION 1

typedef struct {
    uint64_t block;
    int64_t next;
} IllFSBlockNode;

typedef struct {
    uint64_t magic;
    uint64_t version;
    uint64_t block_size;
    uint64_t block_count;
    uint64_t inode_count;
    uint64_t blocks_start;
    uint64_t block_bitmap_start;
    uint64_t block_bitmap_blocks;
    uint64_t inode_bitmap_start;
    uint64_t inode_bitmap_blocks;
    uint64_t inode_table_start;
    uint64_t inode_table_blocks;
} IllFSSuperblock;




typedef struct {
    uint8_t data[ILLFS_BLOCK_SIZE];
    uint64_t size_used;
} IllFSBlock;

typedef struct {
    uint8_t* bitmap;
    size_t bitmap_bsize;
} IllFSBitmap;

void illfs_bitmap_init(IllFSBitmap* bitmap, size_t bitmap_bsize);
void illfs_bitmap_toggle(IllFSBitmap* bitmap, size_t idx);
void illfs_bitmap_set(IllFSBitmap* bitmap, size_t idx, bool value);
bool illfs_bitmap_get(const IllFSBitmap* bitmap, size_t idx);


