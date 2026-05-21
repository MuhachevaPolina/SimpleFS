#ifndef SIMPLEFS_IOCTL_H
#define SIMPLEFS_IOCTL_H

#ifdef __KERNEL__
#include <linux/ioctl.h>
#include <linux/types.h>
typedef __u32 simplefs_u32;
typedef __u64 simplefs_u64;
#else
#include <stdint.h>
#include <sys/ioctl.h>
typedef uint32_t simplefs_u32;
typedef uint64_t simplefs_u64;
#endif

#define SIMPLEFS_IOCTL_MAGIC 's'

#define SIMPLEFS_IOCTL_ZERO_FILES _IO(SIMPLEFS_IOCTL_MAGIC, 1)
#define SIMPLEFS_IOCTL_ERASE_FS _IO(SIMPLEFS_IOCTL_MAGIC, 2)
#define SIMPLEFS_IOCTL_GET_HASHES _IOWR(SIMPLEFS_IOCTL_MAGIC, 3, struct simplefs_hashes_arg)
#define SIMPLEFS_IOCTL_GET_MAP _IOWR(SIMPLEFS_IOCTL_MAGIC, 4, struct simplefs_map_arg)

struct simplefs_file_hash
{
  simplefs_u32 file_index;
  simplefs_u32 start_sector;
  simplefs_u32 sector_count;
  simplefs_u32 checksum;
};

struct simplefs_hashes_arg
{
  simplefs_u32 max_entries;
  simplefs_u32 count;
  simplefs_u64 entries;
};

struct simplefs_map_arg
{
  char name[32];
  simplefs_u32 start_sector;
  simplefs_u32 sector_count;
};

#endif
