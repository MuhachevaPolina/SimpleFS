#include "simplefs.h"

static u32 simplefs_count_files(sector_t total_sectors, u32 sb2, u32 file_size)
{
  u32 before_sb2;
  u32 after_sb2;

  before_sb2 = (sb2 - 1) / file_size;
  after_sb2 = (total_sectors - sb2 - 1) / file_size;

  return before_sb2 + after_sb2;
}

int simplefs_format_disk(struct block_device *bdev)
{
  struct simplefs_superblock *sb;
  u8 *sector_buf;
  sector_t total_sectors = bdev_nr_sectors(bdev);
  u32 num_files;
  int ret;

  if (sb2_offset <= 0 || sb2_offset >= total_sectors)
  {
    pr_err("simplefs: bad sb2_offset=%d\n", sb2_offset);
    return -EINVAL;
  }

  if (file_size_sectors <= 0)
  {
    pr_err("simplefs: file_size_sectors must be positive\n");
    return -EINVAL;
  }

  if (max_filename_len <= 0 || max_filename_len > SIMPLEFS_MAX_NAME)
  {
    pr_err("simplefs: max_filename_len must be in range 1..%d\n",
           SIMPLEFS_MAX_NAME);
    return -EINVAL;
  }

  num_files = simplefs_count_files(total_sectors, sb2_offset,
                                   file_size_sectors);
  if (num_files == 0)
  {
    pr_err("simplefs: disk is too small\n");
    return -ENOSPC;
  }

  sector_buf = kzalloc(SIMPLEFS_SECTOR_SIZE, GFP_KERNEL);
  if (!sector_buf)
    return -ENOMEM;

  sb = (struct simplefs_superblock *)sector_buf;
  sb->magic = cpu_to_le32(SIMPLEFS_MAGIC);
  sb->sb2_offset = cpu_to_le32(sb2_offset);
  sb->max_filename_len = cpu_to_le32(max_filename_len);
  sb->file_size_sectors = cpu_to_le32(file_size_sectors);
  sb->num_files = cpu_to_le32(num_files);
  sb->checksum = cpu_to_le32(simplefs_superblock_checksum(sb));

  ret = simplefs_write_sector(bdev, 0, sector_buf);
  if (ret)
    goto out;

  ret = simplefs_write_sector(bdev, sb2_offset, sector_buf);
  if (ret)
    goto out;

  pr_info("simplefs: formatted device, files=%u, file_size=%d sectors\n",
          num_files, file_size_sectors);

out:
  kfree(sector_buf);
  return ret;
}

void simplefs_print_superblock(const struct simplefs_superblock *sb)
{
  pr_info("simplefs: magic=0x%x\n", le32_to_cpu(sb->magic));
  pr_info("simplefs: checksum=%u expected=%u\n",
          le32_to_cpu(sb->checksum), simplefs_superblock_checksum(sb));
  pr_info("simplefs: second superblock sector=%u\n",
          le32_to_cpu(sb->sb2_offset));
  pr_info("simplefs: max filename length=%u\n",
          le32_to_cpu(sb->max_filename_len));
  pr_info("simplefs: file size=%u sectors\n",
          le32_to_cpu(sb->file_size_sectors));
  pr_info("simplefs: files=%u\n", le32_to_cpu(sb->num_files));
}
