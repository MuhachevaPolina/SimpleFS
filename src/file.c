#include "simplefs.h"

static loff_t simplefs_capacity(const struct simplefs_superblock *sb)
{
  return (loff_t)le32_to_cpu(sb->file_size_sectors) * SIMPLEFS_SECTOR_SIZE;
}

static void simplefs_touch(struct inode *inode)
{
  struct timespec64 now;

  ktime_get_real_ts64(&now);
  inode_set_ctime(inode, now.tv_sec, now.tv_nsec);
  inode_set_mtime(inode, now.tv_sec, now.tv_nsec);
}

static ssize_t simplefs_read(struct file *filp, char __user *buf,
                             size_t len, loff_t *ppos)
{
  struct inode *inode = file_inode(filp);
  struct super_block *sb = inode->i_sb;
  struct simplefs_superblock disk_sb;
  u32 file_index = (unsigned long)inode->i_private;
  sector_t start;
  loff_t capacity;
  size_t copied = 0;
  size_t to_read;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  capacity = simplefs_capacity(&disk_sb);
  start = simplefs_file_start_sector(&disk_sb, file_index);

  if (*ppos < 0)
    return -EINVAL;

  if (*ppos >= capacity)
    return 0;

  to_read = min_t(size_t, len, capacity - *ppos);

  while (copied < to_read)
  {
    loff_t off = *ppos + copied;
    sector_t sector = start + off / SIMPLEFS_SECTOR_SIZE;
    size_t sector_off = off % SIMPLEFS_SECTOR_SIZE;
    size_t n = min_t(size_t, SIMPLEFS_SECTOR_SIZE - sector_off,
                     to_read - copied);
    struct buffer_head *bh;

    bh = sb_bread(sb, sector);
    if (!bh)
      return copied ? copied : -EIO;

    if (copy_to_user(buf + copied, bh->b_data + sector_off, n))
    {
      brelse(bh);
      return copied ? copied : -EFAULT;
    }

    brelse(bh);
    copied += n;
  }

  *ppos += copied;
  return copied;
}

static ssize_t simplefs_write(struct file *filp, const char __user *buf,
                              size_t len, loff_t *ppos)
{
  struct inode *inode = file_inode(filp);
  struct super_block *sb = inode->i_sb;
  struct simplefs_superblock disk_sb;
  u32 file_index = (unsigned long)inode->i_private;
  sector_t start;
  loff_t capacity;
  size_t copied = 0;
  size_t to_write;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  capacity = simplefs_capacity(&disk_sb);
  start = simplefs_file_start_sector(&disk_sb, file_index);

  if (*ppos < 0)
    return -EINVAL;

  if (*ppos >= capacity)
    return -ENOSPC;

  to_write = min_t(size_t, len, capacity - *ppos);

  while (copied < to_write)
  {
    loff_t off = *ppos + copied;
    sector_t sector = start + off / SIMPLEFS_SECTOR_SIZE;
    size_t sector_off = off % SIMPLEFS_SECTOR_SIZE;
    size_t n = min_t(size_t, SIMPLEFS_SECTOR_SIZE - sector_off,
                     to_write - copied);
    struct buffer_head *bh;

    bh = sb_bread(sb, sector);
    if (!bh)
      return copied ? copied : -EIO;

    if (copy_from_user(bh->b_data + sector_off, buf + copied, n))
    {
      brelse(bh);
      return copied ? copied : -EFAULT;
    }

    mark_buffer_dirty(bh);
    sync_dirty_buffer(bh);
    brelse(bh);

    copied += n;
  }

  *ppos += copied;
  i_size_write(inode, capacity);
  simplefs_touch(inode);

  return copied;
}

static int simplefs_setattr(struct mnt_idmap *idmap, struct dentry *dentry,
                            struct iattr *attr)
{
  struct inode *inode = d_inode(dentry);
  struct simplefs_superblock disk_sb;
  loff_t capacity;
  int ret;

  ret = simplefs_read_super(inode->i_sb, &disk_sb);
  if (ret)
    return ret;

  capacity = simplefs_capacity(&disk_sb);

  ret = setattr_prepare(idmap, dentry, attr);
  if (ret)
    return ret;

  attr->ia_valid &= ~ATTR_SIZE;
  setattr_copy(idmap, inode, attr);
  i_size_write(inode, capacity);

  return 0;
}

static long simplefs_ioctl_get_hashes(struct super_block *sb,
                                      unsigned long arg)
{
  struct simplefs_hashes_arg user_arg;
  struct simplefs_file_hash *items = NULL;
  struct simplefs_superblock disk_sb;
  u32 num_files;
  u32 to_copy;
  u32 i;
  int ret;

  if (copy_from_user(&user_arg, (void __user *)arg, sizeof(user_arg)))
    return -EFAULT;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  num_files = le32_to_cpu(disk_sb.num_files);
  user_arg.count = num_files;

  to_copy = min(user_arg.max_entries, num_files);
  if (to_copy == 0)
    goto copy_header_back;

  items = kcalloc(to_copy, sizeof(*items), GFP_KERNEL);
  if (!items)
    return -ENOMEM;

  for (i = 0; i < to_copy; i++)
  {
    u32 checksum;

    ret = simplefs_calc_file_checksum(sb, i, &checksum);
    if (ret)
      goto out_free;

    items[i].file_index = i;
    items[i].start_sector = simplefs_file_start_sector(&disk_sb, i);
    items[i].sector_count = le32_to_cpu(disk_sb.file_size_sectors);
    items[i].checksum = checksum;
  }

  if (copy_to_user((void __user *)(unsigned long)user_arg.entries,
                   items, sizeof(*items) * to_copy))
  {
    ret = -EFAULT;
    goto out_free;
  }

copy_header_back:
  if (copy_to_user((void __user *)arg, &user_arg, sizeof(user_arg)))
    ret = -EFAULT;

out_free:
  kfree(items);
  return ret;
}

static long simplefs_ioctl_get_map(struct super_block *sb, unsigned long arg)
{
  struct simplefs_map_arg map;
  struct simplefs_superblock disk_sb;
  u32 file_index;
  int ret;

  if (copy_from_user(&map, (void __user *)arg, sizeof(map)))
    return -EFAULT;

  map.name[SIMPLEFS_MAX_NAME - 1] = '\0';

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  ret = simplefs_name_to_index(map.name, le32_to_cpu(disk_sb.num_files),
                               &file_index);
  if (ret)
    return ret;

  map.start_sector = simplefs_file_start_sector(&disk_sb, file_index);
  map.sector_count = le32_to_cpu(disk_sb.file_size_sectors);

  if (copy_to_user((void __user *)arg, &map, sizeof(map)))
    return -EFAULT;

  return 0;
}

static long simplefs_ioctl(struct file *filp, unsigned int cmd,
                           unsigned long arg)
{
  struct super_block *sb = file_inode(filp)->i_sb;

  switch (cmd)
  {
  case SIMPLEFS_IOCTL_ZERO_FILES:
    return simplefs_zero_all_files(sb);
  case SIMPLEFS_IOCTL_ERASE_FS:
    return simplefs_erase_filesystem(sb);
  case SIMPLEFS_IOCTL_GET_HASHES:
    return simplefs_ioctl_get_hashes(sb, arg);
  case SIMPLEFS_IOCTL_GET_MAP:
    return simplefs_ioctl_get_map(sb, arg);
  default:
    return -ENOTTY;
  }
}

const struct inode_operations simplefs_file_inode_ops = {
    .setattr = simplefs_setattr,
};

const struct file_operations simplefs_file_ops = {
    .read = simplefs_read,
    .write = simplefs_write,
    .llseek = generic_file_llseek,
    .unlocked_ioctl = simplefs_ioctl,
};
