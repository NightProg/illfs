#include <stdlib.h>
#include <illfs/block.h>

void illfs_bitmap_init(IllFSBitmap* bitmap, size_t bitmap_bsize) {
    bitmap->bitmap = malloc(bitmap_bsize);

    for (size_t i = 0; i < bitmap_bsize; i++) {
        bitmap->bitmap[i] = 0;
    }
}

void illfs_bitmap_toggle(IllFSBitmap* bitmap, size_t idx) {
    size_t byte_idx = idx / 8;
    size_t bit_idx = idx % 8;

    bitmap->bitmap[byte_idx] ^= 1 << bit_idx;
}

void illfs_bitmap_set(IllFSBitmap* bitmap, size_t idx, bool value) {
    size_t byte_idx = idx / 8;
    size_t bit_idx = idx % 8;

    if (value) {
        bitmap->bitmap[byte_idx] |= 1 << bit_idx;
    } else {
        bitmap->bitmap[byte_idx] &= ~(1 << bit_idx);
    }
}

bool illfs_bitmap_get(const IllFSBitmap* bitmap, size_t idx) {
    size_t byte_idx = idx / 8;
    size_t bit_idx = idx % 8;

    return (bitmap->bitmap[byte_idx] >> bit_idx) & 1;
}

