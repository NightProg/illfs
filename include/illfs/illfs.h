#pragma once
#include <stdio.h>
#include <illfs/block.h>
#include <illfs/inode.h>


typedef struct {
    int fd;
    IllFSSuperblock super;
    IllFSBitmap block_bitmap;
    IllFSBitmap inode_bitmap;
    IllFSInode* inode_table;
    size_t inode_table_size;
} IllFS;


IllFS* illfs_open(int fd);
IllFS* illfs_mkfs(int fd);
void illfs_sync(IllFS* fs);
void illfs_block_read(IllFS* fs, uint64_t block_idx, IllFSBlock* block);
void illfs_block_write(IllFS* fs, uint64_t block_idx, const IllFSBlock* block);
IllFSInode* illfs_inode_open(IllFS* fs, uint64_t inode_idx);
IllFSDirectory* illfs_directory_open(IllFS* fs, uint64_t inode_idx);
uint64_t illfs_resolve_path(IllFS* fs, const char* path);
uint64_t illfs_allocate_block(IllFS* fs);
uint64_t illfs_allocate_inode(IllFS* fs);
uint64_t illfs_create_file(IllFS* fs, const char* path);
uint64_t illfs_create_dir(IllFS* fs, const char* path);

void illfs_read_inode(IllFS* fs, uint64_t inode_idx, void* buf, size_t size);
void illfs_write_inode(IllFS* fs, uint64_t inode_idx, const void* buf, size_t size);

void illfs_read_file(IllFS* fs, const char* path, void* buf, size_t size);
void illfs_write_file(IllFS* fs, const char* path, const void* buf, size_t size);

uint64_t illfs_size_of_file(IllFS* fs, const char* path);

int illfs_delete_file(IllFS* fs, const char* path);
int illfs_delete_dir_entry(IllFS* fs, const char* path);
int illfs_delete_dir(IllFS* fs, const char* path);
int illfs_delete(IllFS* fs, const char* path);

int illfs_copy_file(IllFS* fs, const char* src_path, const char* dest_path);
int illfs_copy_dir(IllFS* fs, const char* src_path, const char* dest_path);
int illfs_copy(IllFS* fs, const char* src_path, const char* dest_path);

void illfs_list_directory(IllFS* fs, const char* path);
void illfs_close(IllFS* fs);