#include "simplefs.h"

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

  if (!ret1)
  {
    pr_info("simplefs: first superblock is valid\n");
    simplefs_print_superblock(sb1);

    if (ret2)
      pr_warn("simplefs: second superblock copy is invalid\n");
    else
      pr_info("simplefs: second superblock copy is valid\n");

    goto out;
  }

  if (!ret2)
  {
    pr_err("simplefs: first superblock is invalid, second copy is valid\n");
    pr_err("simplefs: automatic superblock repair is not implemented\n");
    ret = -EUCLEAN;
    goto out;
  }

  pr_info("simplefs: valid superblock was not found, formatting device\n");
  ret = simplefs_format_disk(bdev);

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
