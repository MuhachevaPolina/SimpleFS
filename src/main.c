#include "simplefs.h"

static int simplefs_repair_superblock(struct block_device *bdev,
                                      sector_t sector,
                                      const void *src)
{
  int ret;

  ret = simplefs_write_sector(bdev, sector, src);
  if (ret)
    pr_warn("simplefs: failed to repair superblock at sector %llu\n",
            (unsigned long long)sector);

  return ret;
}

static int simplefs_check_or_format(struct block_device *bdev)
{
  struct simplefs_superblock *sb1;
  struct simplefs_superblock *sb2;
  u8 *buf1;
  u8 *buf2;
  sector_t total_sectors = bdev_nr_sectors(bdev);
  int ret1;
  int ret2;
  int ret = 0;

  buf1 = kzalloc(SIMPLEFS_SECTOR_SIZE, GFP_KERNEL);
  if (!buf1)
    return -ENOMEM;

  buf2 = kzalloc(SIMPLEFS_SECTOR_SIZE, GFP_KERNEL);
  if (!buf2)
  {
    kfree(buf1);
    return -ENOMEM;
  }

  sb1 = (struct simplefs_superblock *)buf1;
  sb2 = (struct simplefs_superblock *)buf2;

  ret1 = simplefs_read_sector(bdev, 0, buf1);
  if (!ret1)
    ret1 = simplefs_validate_superblock(sb1, total_sectors);

  ret2 = -EINVAL;
  if (sb2_offset > 0 && sb2_offset < total_sectors)
  {
    ret2 = simplefs_read_sector(bdev, sb2_offset, buf2);
    if (!ret2)
      ret2 = simplefs_validate_superblock(sb2, total_sectors);
  }

  if (!ret1 && !ret2)
  {
    pr_info("simplefs: both superblock copies are valid\n");
    simplefs_print_superblock(sb1);
    goto out;
  }

  if (!ret1)
  {
    pr_warn("simplefs: second superblock copy is invalid, repairing it\n");
    simplefs_print_superblock(sb1);
    ret = simplefs_repair_superblock(bdev, sb2_offset, buf1);
    goto out;
  }

  if (!ret2)
  {
    pr_warn("simplefs: first superblock is invalid, using second copy and repairing first\n");
    simplefs_print_superblock(sb2);
    ret = simplefs_repair_superblock(bdev, 0, buf2);
    goto out;
  }

  pr_err("simplefs: both superblock copies are invalid\n");
  ret = -EUCLEAN;

out:
  kfree(buf1);
  kfree(buf2);
  return ret;
}

static int __init simplefs_init(void)
{
  struct file *bdev_file;
  struct block_device *bdev;
  dev_t dev;
  int ret;

  pr_info("simplefs: init, device=%s\n", disk_name);

  ret = lookup_bdev(disk_name, &dev);
  if (ret)
    return ret;

  bdev_file = bdev_file_open_by_dev(dev, BLK_OPEN_READ | BLK_OPEN_WRITE,
                                    NULL, 0);
  if (IS_ERR(bdev_file))
    return PTR_ERR(bdev_file);

  bdev = file_bdev(bdev_file);

  ret = simplefs_check_or_format(bdev);
  fput(bdev_file);
  if (ret)
    return ret;

  return simplefs_register_vfs();
}

static void __exit simplefs_exit(void)
{
  simplefs_unregister_vfs();
  pr_info("simplefs: exit\n");
}

module_init(simplefs_init);
module_exit(simplefs_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("polina");
MODULE_DESCRIPTION("SimpleFS homework module");
