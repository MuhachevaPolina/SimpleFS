#ifndef SIMPLEFS_PARAMS_H
#define SIMPLEFS_PARAMS_H

#include <linux/types.h>

#define SIMPLEFS_MAGIC 0x53494d50 /* "SIMP" */
#define SIMPLEFS_SECTOR_SIZE 512
#define SIMPLEFS_MAX_NAME 32

extern char *disk_name;
extern int sb2_offset;
extern int max_filename_len;
extern int file_size_sectors;

struct simplefs_superblock
{
  __le32 magic;
  __le32 checksum;
  __le32 sb2_offset;
  __le32 max_filename_len;
  __le32 file_size_sectors;
  __le32 num_files;
};

#endif
