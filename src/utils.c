#include "simplefs.h"

u32 simplefs_checksum(const void *data, size_t len)
{
  const u8 *p = data;
  u32 sum = 0;
  size_t i;

  for (i = 0; i < len; i++)
    sum = sum * 31 + p[i];

  return sum;
}

u32 simplefs_superblock_checksum(const struct simplefs_superblock *sb)
{
  struct simplefs_superblock tmp;

  memcpy(&tmp, sb, sizeof(tmp));
  tmp.checksum = cpu_to_le32(0);

  return simplefs_checksum(&tmp, sizeof(tmp));
}

int simplefs_validate_superblock(const struct simplefs_superblock *sb,
                                 sector_t total_sectors)
{
  u32 expected;
  u32 saved;

  if (le32_to_cpu(sb->magic) != SIMPLEFS_MAGIC)
    return -EINVAL;

  if (le32_to_cpu(sb->sb2_offset) == 0 ||
      le32_to_cpu(sb->sb2_offset) >= total_sectors)
    return -EINVAL;

  if (le32_to_cpu(sb->file_size_sectors) == 0)
    return -EINVAL;

  if (le32_to_cpu(sb->max_filename_len) == 0 ||
      le32_to_cpu(sb->max_filename_len) > SIMPLEFS_MAX_NAME)
    return -EINVAL;

  saved = le32_to_cpu(sb->checksum);
  expected = simplefs_superblock_checksum(sb);
  if (saved != expected)
    return -EUCLEAN;

  return 0;
}

int simplefs_read_super(struct super_block *sb, struct simplefs_superblock *out)
{
  struct simplefs_superblock tmp;
  struct buffer_head *bh;
  sector_t total_sectors = bdev_nr_sectors(sb->s_bdev);
  int ret;

  bh = sb_bread(sb, 0);
  if (bh)
  {
    memcpy(&tmp, bh->b_data, sizeof(tmp));
    brelse(bh);

    ret = simplefs_validate_superblock(&tmp, total_sectors);
    if (!ret)
    {
      memcpy(out, &tmp, sizeof(*out));
      return 0;
    }
  }

  if (sb2_offset <= 0 || sb2_offset >= total_sectors)
    return -EUCLEAN;

  bh = sb_bread(sb, sb2_offset);
  if (!bh)
    return -EIO;

  memcpy(&tmp, bh->b_data, sizeof(tmp));
  brelse(bh);

  ret = simplefs_validate_superblock(&tmp, total_sectors);
  if (ret)
    return ret;

  memcpy(out, &tmp, sizeof(*out));
  return 0;
}

sector_t simplefs_file_start_sector(const struct simplefs_superblock *sb,
                                    u32 file_index)
{
  u32 sb2 = le32_to_cpu(sb->sb2_offset);
  u32 file_size = le32_to_cpu(sb->file_size_sectors);
  u32 files_before_sb2 = (sb2 - 1) / file_size;

  if (file_index < files_before_sb2)
    return 1 + (sector_t)file_index * file_size;

  return sb2 + 1 + (sector_t)(file_index - files_before_sb2) * file_size;
}

int simplefs_name_to_index(const char *name, u32 num_files, u32 *index)
{
  u32 value;
  int ret;

  if (strncmp(name, "file", 4) != 0)
    return -ENOENT;

  ret = kstrtou32(name + 4, 10, &value);
  if (ret)
    return ret;

  if (value >= num_files)
    return -ENOENT;

  *index = value;
  return 0;
}

int simplefs_zero_file(struct super_block *sb, u32 file_index)
{
  struct simplefs_superblock disk_sb;
  sector_t start;
  u32 file_size;
  u32 i;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  start = simplefs_file_start_sector(&disk_sb, file_index);
  file_size = le32_to_cpu(disk_sb.file_size_sectors);

  for (i = 0; i < file_size; i++)
  {
    struct buffer_head *bh = sb_bread(sb, start + i);

    if (!bh)
      return -EIO;

    memset(bh->b_data, 0, SIMPLEFS_SECTOR_SIZE);
    mark_buffer_dirty(bh);
    sync_dirty_buffer(bh);
    brelse(bh);
  }

  return 0;
}

int simplefs_zero_all_files(struct super_block *sb)
{
  struct simplefs_superblock disk_sb;
  u32 num_files;
  u32 i;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  num_files = le32_to_cpu(disk_sb.num_files);

  for (i = 0; i < num_files; i++)
  {
    ret = simplefs_zero_file(sb, i);
    if (ret)
      return ret;
  }

  return 0;
}

int simplefs_erase_filesystem(struct super_block *sb)
{
  struct simplefs_superblock disk_sb;
  struct buffer_head *bh;
  u32 sb2;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  ret = simplefs_zero_all_files(sb);
  if (ret)
    return ret;

  sb2 = le32_to_cpu(disk_sb.sb2_offset);

  bh = sb_bread(sb, 0);
  if (!bh)
    return -EIO;
  memset(bh->b_data, 0, SIMPLEFS_SECTOR_SIZE);
  mark_buffer_dirty(bh);
  sync_dirty_buffer(bh);
  brelse(bh);

  bh = sb_bread(sb, sb2);
  if (!bh)
    return -EIO;
  memset(bh->b_data, 0, SIMPLEFS_SECTOR_SIZE);
  mark_buffer_dirty(bh);
  sync_dirty_buffer(bh);
  brelse(bh);

  return 0;
}

int simplefs_calc_file_checksum(struct super_block *sb, u32 file_index,
                                u32 *checksum)
{
  struct simplefs_superblock disk_sb;
  sector_t start;
  u32 file_size;
  u32 sum = 0;
  u32 i;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  start = simplefs_file_start_sector(&disk_sb, file_index);
  file_size = le32_to_cpu(disk_sb.file_size_sectors);

  for (i = 0; i < file_size; i++)
  {
    struct buffer_head *bh = sb_bread(sb, start + i);

    if (!bh)
      return -EIO;

    sum = sum * 31 + simplefs_checksum(bh->b_data, SIMPLEFS_SECTOR_SIZE);
    brelse(bh);
  }

  *checksum = sum;
  return 0;
}
