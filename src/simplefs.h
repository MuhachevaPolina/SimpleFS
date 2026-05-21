#ifndef SIMPLEFS_H
#define SIMPLEFS_H

#include "params.h"
#include "simplefs_ioctl.h"

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/blkdev.h>
#include <linux/bio.h>
#include <linux/buffer_head.h>
#include <linux/fs.h>
#include <linux/highmem.h>
#include <linux/kdev_t.h>
#include <linux/kstrtox.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/timekeeping.h>
#include <linux/uaccess.h>

int simplefs_read_sector(struct block_device *bdev, sector_t sector, void *buf);
int simplefs_write_sector(struct block_device *bdev, sector_t sector, const void *buf);

u32 simplefs_checksum(const void *data, size_t len);
u32 simplefs_superblock_checksum(const struct simplefs_superblock *sb);
int simplefs_validate_superblock(const struct simplefs_superblock *sb,
                                 sector_t total_sectors);

int simplefs_format_disk(struct block_device *bdev);
void simplefs_print_superblock(const struct simplefs_superblock *sb);

int simplefs_read_super(struct super_block *sb, struct simplefs_superblock *out);
sector_t simplefs_file_start_sector(const struct simplefs_superblock *sb,
                                    u32 file_index);
int simplefs_name_to_index(const char *name, u32 num_files, u32 *index);
int simplefs_zero_file(struct super_block *sb, u32 file_index);
int simplefs_zero_all_files(struct super_block *sb);
int simplefs_erase_filesystem(struct super_block *sb);
int simplefs_calc_file_checksum(struct super_block *sb, u32 file_index,
                                u32 *checksum);

int simplefs_register_vfs(void);
void simplefs_unregister_vfs(void);

extern const struct inode_operations simplefs_file_inode_ops;
extern const struct file_operations simplefs_file_ops;

#endif
