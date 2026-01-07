#include <illfs/illfs.h>

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void split_path(const char* path, char** dir, char** file) {
    if (!path || path[0] == '\0') {
        *dir = NULL;
        *file = NULL;
        return;
    }

    const char* last_slash = strrchr(path, '/');
    if (!last_slash) {
        *dir = strdup("");
        *file = strdup(path);
        return;
    }

    if (last_slash == path) {
        *dir = strdup("/");             // racine
        *file = strdup(path + 1);       // peut être vide
        return;
    }

    size_t dir_len = last_slash - path + 1;
    *dir = (char*)malloc(dir_len + 1);
    strncpy(*dir, path, dir_len);
    (*dir)[dir_len] = '\0';

    *file = strdup(last_slash + 1);
}


IllFS* illfs_open(int fd) {
    IllFS* fs = malloc(sizeof(IllFS));
    fs->fd = fd;

    // Read superblock
    pread(fd, &fs->super, sizeof(IllFSSuperblock), 0);
    if (fs->super.magic != ILLFS_MAGIC) {
        fprintf(stderr, "Error: Invalid filesystem magic number\n");
        free(fs);
        return NULL;
    }
    if (fs->super.version != ILLFS_VERSION) {
        fprintf(stderr, "Error: Incompatible filesystem version\n");
        free(fs);
        return NULL;
    }

    // Initialize block bitmap
    size_t block_bitmap_bsize = fs->super.block_bitmap_blocks * ILLFS_BLOCK_SIZE;
    illfs_bitmap_init(&fs->block_bitmap, block_bitmap_bsize);
    pread(fd, fs->block_bitmap.bitmap, block_bitmap_bsize, fs->super.block_bitmap_start * ILLFS_BLOCK_SIZE);

    // Initialize inode bitmap
    size_t inode_bitmap_bsize = fs->super.inode_bitmap_blocks * ILLFS_BLOCK_SIZE;
    illfs_bitmap_init(&fs->inode_bitmap, inode_bitmap_bsize);
    pread(fd, fs->inode_bitmap.bitmap, inode_bitmap_bsize, fs->super.inode_bitmap_start * ILLFS_BLOCK_SIZE);

    // Load inode table
    fs->inode_table_size = fs->super.inode_table_blocks * ILLFS_BLOCK_SIZE / sizeof(IllFSInode);
    fs->inode_table = malloc(fs->inode_table_size * sizeof(IllFSInode));
    pread(fd, fs->inode_table, fs->inode_table_size * sizeof(IllFSInode), fs->super.inode_table_start * ILLFS_BLOCK_SIZE);

    return fs;
}

IllFS* illfs_mkfs(int fd) {
    IllFS* fs = malloc(sizeof(IllFS));
    fs->fd = fd;
    // get the size of the device
    off_t size = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);

    // Setup superblock
    fs->super.magic = ILLFS_MAGIC;
    fs->super.version = ILLFS_VERSION;
    fs->super.block_size = ILLFS_BLOCK_SIZE;
    fs->super.block_count = size / ILLFS_BLOCK_SIZE;
    fs->super.inode_count = fs->super.block_count / 4; // 1 inode per 4 blocks

    // Calculate bitmap and inode table sizes
    size_t block_bitmap_bsize = (fs->super.block_count + 7) / 8;
    size_t inode_bitmap_bsize = (fs->super.inode_count + 7) / 8;
    size_t inode_table_bsize = fs->super.inode_count * sizeof(IllFSInode);

    fs->super.block_bitmap_start = 1; // Superblock is at block 0
    fs->super.block_bitmap_blocks = (block_bitmap_bsize + ILLFS_BLOCK_SIZE - 1) / ILLFS_BLOCK_SIZE;
    fs->super.inode_bitmap_start = fs->super.block_bitmap_start + fs->super.block_bitmap_blocks;
    fs->super.inode_bitmap_blocks = (inode_bitmap_bsize + ILLFS_BLOCK_SIZE - 1) / ILLFS_BLOCK_SIZE;
    fs->super.inode_table_start = fs->super.inode_bitmap_start + fs->super.inode_bitmap_blocks;
    fs->super.inode_table_blocks = (inode_table_bsize + ILLFS_BLOCK_SIZE - 1) / ILLFS_BLOCK_SIZE;

    // Write superblock
    pwrite(fd, &fs->super, sizeof(IllFSSuperblock), 0);

    // Initialize and write block bitmap
    illfs_bitmap_init(&fs->block_bitmap, block_bitmap_bsize);
    pwrite(fd, fs->block_bitmap.bitmap, block_bitmap_bsize, fs->super.block_bitmap_start * ILLFS_BLOCK_SIZE);

    // Initialize and write inode bitmap
    illfs_bitmap_init(&fs->inode_bitmap, inode_bitmap_bsize);
    pwrite(fd, fs->inode_bitmap.bitmap, inode_bitmap_bsize, fs->super.inode_bitmap_start * ILLFS_BLOCK_SIZE);

    // Initialize and write inode table
    fs->inode_table_size = fs->super.inode_count;
    fs->inode_table = calloc(fs->inode_table_size, sizeof(IllFSInode));
    fs->super.blocks_start = fs->super.inode_table_start + fs->super.inode_table_blocks;
    // write inode 1 as used (root directory)
    fs->inode_table[1].used = 1;
    fs->inode_table[1].size = sizeof(IllFSDirectory);
    fs->inode_table[1].block_count = 1;
    fs->inode_table[1].blocks[0] = fs->super.inode_table_start + fs->super.inode_table_blocks; // first data block
    illfs_bitmap_set(&fs->block_bitmap, fs->inode_table[1].blocks[0], true); // mark first data block as used
    IllFSDirectory root_dir;
    root_dir.inode_count = 0;
    pwrite(fd, &root_dir, sizeof(IllFSDirectory), fs->inode_table[1].blocks[0] * ILLFS_BLOCK_SIZE);
    pwrite(fd, fs->inode_table, inode_table_bsize, fs->super.inode_table_start * ILLFS_BLOCK_SIZE);
    return fs;
}


void illfs_sync(IllFS* fs) {
    // Write superblock
    pwrite(fs->fd, &fs->super, sizeof(IllFSSuperblock), 0);

    // Write block bitmap
    size_t block_bitmap_bsize = fs->super.block_bitmap_blocks * ILLFS_BLOCK_SIZE;
    pwrite(fs->fd, fs->block_bitmap.bitmap, block_bitmap_bsize, fs->super.block_bitmap_start * ILLFS_BLOCK_SIZE);

    // Write inode bitmap
    size_t inode_bitmap_bsize = fs->super.inode_bitmap_blocks * ILLFS_BLOCK_SIZE;
    pwrite(fs->fd, fs->inode_bitmap.bitmap, inode_bitmap_bsize, fs->super.inode_bitmap_start * ILLFS_BLOCK_SIZE);

    // Write inode table
    size_t inode_table_bsize = fs->inode_table_size * sizeof(IllFSInode);
    pwrite(fs->fd, fs->inode_table, inode_table_bsize, fs->super.inode_table_start * ILLFS_BLOCK_SIZE);
}


void illfs_block_read(IllFS* fs, uint64_t block_idx, IllFSBlock* block) {
    pread(fs->fd, block->data, ILLFS_BLOCK_SIZE, block_idx * ILLFS_BLOCK_SIZE);
}

void illfs_block_write(IllFS* fs, uint64_t block_idx, const IllFSBlock* block) {
    pwrite(fs->fd, block->data, ILLFS_BLOCK_SIZE, block_idx * ILLFS_BLOCK_SIZE);
}

IllFSInode* illfs_inode_open(IllFS* fs, uint64_t inode_idx) {
    if (inode_idx >= fs->inode_table_size) {
        return NULL;
    }
    return &fs->inode_table[inode_idx];
}

IllFSDirectory* illfs_directory_open(IllFS* fs, uint64_t inode_idx) {
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return NULL;
    }

    IllFSDirectory* dir = malloc(inode->size);

    IllFSBlock block;
    illfs_block_read(fs, inode->blocks[0], &block);
    // read the inode data into the directory structure
    memcpy(dir, &block.data, inode->size);
    return dir;
}

uint64_t illfs_resolve_path(IllFS* fs, const char* path) {
    if (path[0] != '/') {
        return UINT64_MAX; // Invalid path
    }

    if (strlen(path) == 1) {
        return 1; // Root directory
    }

    char* path_copy = strdup(path);
    char* token = strtok(path_copy, "/");
    uint64_t current_inode_idx = 1; // Start at root inode

    while (token) {
        IllFSDirectory* dir = illfs_directory_open(fs, current_inode_idx);
        if (!dir) {
            free(path_copy);
            return UINT64_MAX; // Directory not found
        }

        bool found = false;
        for (uint64_t i = 0; i < dir->inode_count; i++) {
            if (strcmp(dir->entries[i].name, token) == 0) {
                current_inode_idx = dir->entries[i].inode;
                found = true;
                break;
            }
        }

        free(dir);

        if (!found) {
            free(path_copy);
            return UINT64_MAX; // Entry not found
        }

        token = strtok(NULL, "/");
    }

    free(path_copy);
    return current_inode_idx;
}

uint64_t illfs_allocate_block(IllFS* fs) {
    for (uint64_t i = fs->super.blocks_start; i < fs->super.block_count; i++) {
        if (!illfs_bitmap_get(&fs->block_bitmap, i)) {
            illfs_bitmap_set(&fs->block_bitmap, i, true);
            return i;
        }
    }
    return UINT64_MAX; // No free block available
}

uint64_t illfs_allocate_inode(IllFS* fs) {
    for (uint64_t i = 2; i < fs->super.inode_count; i++) {
        if (!illfs_bitmap_get(&fs->inode_bitmap, i)) {
            illfs_bitmap_set(&fs->inode_bitmap, i, true);
            return i;
        }
    }
    return UINT64_MAX; // No free inode available
}

uint64_t illfs_create_file(IllFS* fs, const char* path) {
    if (path[0] != '/') {
        return UINT64_MAX; // Invalid path
    }
    char* parent_path = NULL;
    char* filename = NULL;
    split_path(path, &parent_path, &filename);
    if (!filename || strlen(filename) == 0) {
        free(parent_path);
        free(filename);
        return UINT64_MAX; // Invalid filename
    }
    uint64_t inode_idx = illfs_resolve_path(fs, parent_path);
    IllFSInode* root_inode = illfs_inode_open(fs, inode_idx);
    IllFSDirectory* root_dir = illfs_directory_open(fs, inode_idx);
    uint64_t root_block_idx = root_inode->blocks[0];
    if (!root_dir) {
        return UINT64_MAX; // Root directory not found
    }

    // Check if file already exists
    for (uint64_t i = 0; i < root_dir->inode_count; i++) {
        if (strcmp(root_dir->entries[i].name, filename) == 0) {
            free(root_dir);
            return UINT64_MAX; // File already exists
        }
    }

    // Find a free inode
    uint64_t new_inode_idx = illfs_allocate_inode(fs);
    if (new_inode_idx == UINT64_MAX) {
        free(root_dir);
        return UINT64_MAX; // No free inode available
    }

    // Initialize new inode
    IllFSInode* new_inode = &fs->inode_table[new_inode_idx];
    new_inode->used = 1;
    new_inode->type = ILLFS_INODE_TYPE_FILE;
    new_inode->size = 0;
    new_inode->block_count = 0;

    root_inode->size = sizeof(IllFSDirectory) + (root_dir->inode_count+1) * sizeof(IllFSDirectoryEntry);

    void* tmp = realloc(root_dir, root_inode->size);
    if (!tmp) {
        free(root_dir);
        return UINT64_MAX; // Memory allocation failed
    }
    root_dir = tmp;
    IllFSDirectoryEntry* new_entry = &root_dir->entries[root_dir->inode_count++];
    new_entry->inode = new_inode_idx;
    strncpy(new_entry->name, filename, ILLFS_MAX_STRING_SIZE - 1);
    new_entry->name[ILLFS_MAX_STRING_SIZE - 1] = '\0';


    IllFSBlock block = {0};
    memcpy(block.data, root_dir, root_inode->size);
    illfs_block_write(fs, root_block_idx, &block);
    return new_inode_idx;
}

uint64_t illfs_create_dir(IllFS* fs, const char* path) {
    if (path[0] != '/') {
        return UINT64_MAX; // Invalid path
    }
    char* parent_path = NULL;
    char* filename = NULL;
    split_path(path, &parent_path, &filename);
    if (!filename || strlen(filename) == 0) {
        free(parent_path);
        free(filename);
        return UINT64_MAX; // Invalid filename
    }
    uint64_t inode_idx = illfs_resolve_path(fs, parent_path);
    IllFSInode* root_inode = illfs_inode_open(fs, inode_idx);
    IllFSDirectory* root_dir = illfs_directory_open(fs, inode_idx);
    uint64_t root_block_idx = root_inode->blocks[0];
    if (!root_dir) {
        return UINT64_MAX; // Root directory not found
    }

    // Check if file already exists
    for (uint64_t i = 0; i < root_dir->inode_count; i++) {
        if (strcmp(root_dir->entries[i].name, filename) == 0) {
            free(root_dir);
            return UINT64_MAX; // File already exists
        }
    }

    // Find a free inode
    uint64_t new_inode_idx = illfs_allocate_inode(fs);
    if (new_inode_idx == UINT64_MAX) {
        free(root_dir);
        return UINT64_MAX; // No free inode available
    }

    uint64_t new_block_id = illfs_allocate_block(fs);
    if (new_block_id == UINT64_MAX) {
        free(root_dir);
        return UINT64_MAX; // No free block available
    }
    // Initialize new inode
    IllFSInode* new_inode = &fs->inode_table[new_inode_idx];
    new_inode->used = 1;
    new_inode->type = ILLFS_INODE_TYPE_DIR;
    new_inode->size = sizeof(IllFSDirectory);
    new_inode->block_count = 1;
    new_inode->blocks[0] = new_block_id;

    IllFSBlock new_block = {0};
    IllFSDirectory new_dir;
    new_dir.inode_count = 0;
    memcpy(new_block.data, &new_dir, sizeof(IllFSDirectory));
    illfs_block_write(fs, new_block_id, &new_block);

    root_inode->size = sizeof(IllFSDirectory) + (root_dir->inode_count+1) * sizeof(IllFSDirectoryEntry);

    void* tmp = realloc(root_dir, root_inode->size);
    if (!tmp) {
        free(root_dir);
        return UINT64_MAX; // Memory allocation failed
    }
    root_dir = tmp;
    IllFSDirectoryEntry* new_entry = &root_dir->entries[root_dir->inode_count++];
    new_entry->inode = new_inode_idx;
    strncpy(new_entry->name, filename, ILLFS_MAX_STRING_SIZE - 1);
    new_entry->name[ILLFS_MAX_STRING_SIZE - 1] = '\0';


    IllFSBlock block = {0};
    memcpy(block.data, root_dir, root_inode->size);
    illfs_block_write(fs, root_block_idx, &block);
    return new_inode_idx;
}

void illfs_list_directory(IllFS* fs, const char* path) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        fprintf(stderr, "Error: Path not found\n");
        return;
    }

    IllFSDirectory* dir = illfs_directory_open(fs, inode_idx);
    if (!dir) {
        fprintf(stderr, "Error: Not a directory\n");
        return;
    }

    for (uint64_t i = 0; i < dir->inode_count; i++) {
        printf("%s\n", dir->entries[i].name);
    }

    free(dir);
}

void illfs_read_inode(IllFS* fs, uint64_t inode_idx, void* buf, size_t size) {
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return;
    }
    if (inode->type != ILLFS_INODE_TYPE_FILE) {
        return; // Only files can be read
    }

    size_t bytes_read = 0;
    for (uint64_t i = 0; i < inode->block_count && bytes_read < size; i++) {
        IllFSBlock block;
        illfs_block_read(fs, inode->blocks[i], &block);
        size_t to_copy = (size < bytes_read + ILLFS_BLOCK_SIZE) ? (size - bytes_read) : ILLFS_BLOCK_SIZE;
        memcpy((uint8_t*)buf + bytes_read, block.data, to_copy);
        bytes_read += to_copy;
    }
}

void illfs_write_inode(IllFS* fs, uint64_t inode_idx, const void* buf, size_t size) {
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return;
    }
    if (inode->type != ILLFS_INODE_TYPE_FILE) {
        return; // Only files can be written to
    }

    inode->size = size;

    size_t bytes_written = 0;
    while (bytes_written < size) {
        uint64_t block_idx;
        if (inode->block_count < ILLFS_MAX_BLOCKS_PER_INODE) {
            block_idx = illfs_allocate_block(fs);
            if (block_idx == UINT64_MAX) {
                return; // No free block available
            }
            inode->blocks[inode->block_count++] = block_idx;
        } else {
            block_idx = inode->blocks[inode->block_count - 1];
        }

        IllFSBlock block = {0};
        size_t to_copy = (size < bytes_written + ILLFS_BLOCK_SIZE) ? (size - bytes_written) : ILLFS_BLOCK_SIZE;
        memcpy(block.data, (uint8_t*)buf + bytes_written, to_copy);
        illfs_block_write(fs, block_idx, &block);
        bytes_written += to_copy;
    }
}

void illfs_read_file(IllFS* fs, const char* path, void* buf, size_t size) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return;
    }
    illfs_read_inode(fs, inode_idx, buf, size);
}

void illfs_write_file(IllFS* fs, const char* path, const void* buf, size_t size) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return;
    }
    illfs_write_inode(fs, inode_idx, buf, size);
}

uint64_t illfs_size_of_file(IllFS* fs, const char* path) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }
    return inode->size;
}

int illfs_delete_file(IllFS* fs, const char* path) {
    char* parent_path = NULL;
    char* filename = NULL;
    split_path(path, &parent_path, &filename);
    if (!parent_path || strlen(parent_path) == 0) {
        free(parent_path);
        return -1;  // Invalid parent path
    }
    if (!filename || strlen(filename) == 0) {
        free(parent_path);
        return -1;  // Invalid filename
    }

    uint64_t parent_inode_idx = illfs_resolve_path(fs, parent_path);
    IllFSInode* parent_inode = illfs_inode_open(fs, parent_inode_idx);
    IllFSDirectory* parent_dir = illfs_directory_open(fs, parent_inode_idx);
    uint64_t parent_block_idx = parent_inode->blocks[0];
    if (!parent_dir) {
        free(parent_path);
    }


    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }

    // remove directory entry
    for (uint64_t i = 0; i < parent_dir->inode_count; i++) {
        if (strcmp(parent_dir->entries[i].name, filename) == 0) {
            // shift entries
            for (uint64_t j = i; j < parent_dir->inode_count - 1; j++) {
                parent_dir->entries[j] = parent_dir->entries[j + 1];
            }
            parent_dir->inode_count--;
            break;
        }
    }

    inode->used = 0;
    illfs_bitmap_set(&fs->inode_bitmap, inode_idx, false);
    parent_inode->size = sizeof(IllFSDirectory) + parent_dir->inode_count * sizeof(IllFSDirectoryEntry);
    IllFSBlock block = {0};
    memcpy(block.data, parent_dir, parent_inode->size);
    illfs_block_write(fs, parent_block_idx, &block);

    for (uint64_t i = 0; i < inode->block_count; i++) {
        illfs_bitmap_set(&fs->block_bitmap, inode->blocks[i], false);
    }

    return 0;
}

int illfs_delete_dir_entry(IllFS* fs, const char* path) {
    char* parent_path = NULL;
    char* dir = NULL;
    split_path(path, &parent_path, &dir);
    if (!dir || strlen(dir) == 0) {
        free(parent_path);
        return -1;  // Invalid dir
    }

    uint64_t parent_inode_idx = illfs_resolve_path(fs, parent_path);
    IllFSInode* parent_inode = illfs_inode_open(fs, parent_inode_idx);
    IllFSDirectory* parent_dir = illfs_directory_open(fs, parent_inode_idx);
    uint64_t parent_block_idx = parent_inode->blocks[0];
    if (!parent_dir) {
        free(parent_path);
    }


    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }

    // remove directory entry
    for (uint64_t i = 0; i < parent_dir->inode_count; i++) {
        if (strcmp(parent_dir->entries[i].name, dir) == 0) {
            // shift entries
            for (uint64_t j = i; j < parent_dir->inode_count - 1; j++) {
                parent_dir->entries[j] = parent_dir->entries[j + 1];
            }
            parent_dir->inode_count--;
            break;
        }
    }

    inode->used = 0;
    illfs_bitmap_set(&fs->inode_bitmap, inode_idx, false);
    parent_inode->size = sizeof(IllFSDirectory) + parent_dir->inode_count * sizeof(IllFSDirectoryEntry);
    IllFSBlock block = {0};
    memcpy(block.data, parent_dir, parent_inode->size);
    illfs_block_write(fs, parent_block_idx, &block);

    illfs_bitmap_set(&fs->block_bitmap, inode->blocks[0], false);

    return 0;
}

int illfs_delete(IllFS* fs, const char* path) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }

    if (inode->type == ILLFS_INODE_TYPE_FILE) {
        return illfs_delete_file(fs, path);
    } else if (inode->type == ILLFS_INODE_TYPE_DIR) {
        return illfs_delete_dir_entry(fs, path);
    }

    return -1;
}

int illfs_delete_dir(IllFS* fs, const char* path) {
    uint64_t inode_idx = illfs_resolve_path(fs, path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }
    if (inode->type != ILLFS_INODE_TYPE_DIR) {
        return -1; // Not a directory
    }
    IllFSDirectory* dir = illfs_directory_open(fs, inode_idx);
    for (uint64_t i = 0; i < dir->inode_count; i++) {
        char child_path[512];
        snprintf(child_path, sizeof(child_path), "%s/%s", path, dir->entries[i].name);
        illfs_delete(fs, child_path);
    }
    free(dir);
    return illfs_delete_dir_entry(fs, path);
}

int illfs_copy_file(IllFS* fs, const char* src_path, const char* dest_path) {
    uint64_t res = illfs_create_file(fs, dest_path);
    if (res == UINT64_MAX) {
        return -1;
    }
    uint64_t size = illfs_size_of_file(fs, src_path);
    if (size == (uint64_t)-1) {
        return -1;
    }
    void* buffer = malloc(size);
    illfs_read_file(fs, src_path, buffer, size);
    illfs_write_file(fs, dest_path, buffer, size);
    free(buffer);
    return 0;
}

int illfs_copy_dir(IllFS* fs, const char* src_path, const char* dest_path) {
    uint64_t res = illfs_create_dir(fs, dest_path);
    if (res == UINT64_MAX) {
        return -1;
    }
    uint64_t inode_idx = illfs_resolve_path(fs, src_path);
    IllFSDirectory* dir = illfs_directory_open(fs, inode_idx);
    for (uint64_t i = 0; i < dir->inode_count; i++) {
        char child_src_path[512];
        char child_dest_path[512];
        snprintf(child_src_path, sizeof(child_src_path), "%s/%s", src_path, dir->entries[i].name);
        snprintf(child_dest_path, sizeof(child_dest_path), "%s/%s", dest_path, dir->entries[i].name);
        illfs_copy(fs, child_src_path, child_dest_path);
    }
    free(dir);
    return 0;
}

int illfs_copy(IllFS* fs, const char* src_path, const char* dest_path) {
    uint64_t inode_idx = illfs_resolve_path(fs, src_path);
    if (inode_idx == UINT64_MAX) {
        return -1;
    }
    IllFSInode* inode = illfs_inode_open(fs, inode_idx);
    if (!inode || !inode->used) {
        return -1;
    }

    if (inode->type == ILLFS_INODE_TYPE_FILE) {
        return illfs_copy_file(fs, src_path, dest_path);
    } else if (inode->type == ILLFS_INODE_TYPE_DIR) {
        return illfs_copy_dir(fs, src_path, dest_path);
    }

    return -1;
}


void illfs_close(IllFS* fs) {
    if (fs) {
        free(fs->block_bitmap.bitmap);
        free(fs->inode_bitmap.bitmap);
        free(fs->inode_table);
        close(fs->fd);
        free(fs);
    }
}
