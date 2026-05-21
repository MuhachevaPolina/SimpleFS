#include "simplefs.h"

static void simplefs_set_inode_time(struct inode *inode)
{
  struct timespec64 now;

  ktime_get_real_ts64(&now);
  inode_set_ctime(inode, now.tv_sec, now.tv_nsec);
  inode_set_mtime(inode, now.tv_sec, now.tv_nsec);
  inode_set_atime(inode, now.tv_sec, now.tv_nsec);
}

static void simplefs_put_super(struct super_block *sb)
{
  pr_info("simplefs: unmount\n");
}

static const struct super_operations simplefs_super_ops = {
    .put_super = simplefs_put_super,
};

static int simplefs_iterate(struct file *file, struct dir_context *ctx)
{
  struct super_block *sb = file_inode(file)->i_sb;
  struct simplefs_superblock disk_sb;
  char name[SIMPLEFS_MAX_NAME];
  u32 num_files;
  u32 i;
  int ret;

  if (!dir_emit_dots(file, ctx))
    return 0;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  num_files = le32_to_cpu(disk_sb.num_files);

  for (i = ctx->pos - 2; i < num_files; i++)
  {
    snprintf(name, sizeof(name), "file%u", i);

    if (!dir_emit(ctx, name, strlen(name), i + 2, DT_REG))
      break;

    ctx->pos = i + 3;
  }

  return 0;
}

static const struct file_operations simplefs_dir_file_ops = {
    .iterate_shared = simplefs_iterate,
};

static struct inode *simplefs_make_inode(struct super_block *sb, u32 file_index)
{
  struct simplefs_superblock disk_sb;
  struct inode *inode;
  loff_t size;
  int ret;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return NULL;

  inode = new_inode(sb);
  if (!inode)
    return NULL;

  size = (loff_t)le32_to_cpu(disk_sb.file_size_sectors) * SIMPLEFS_SECTOR_SIZE;

  inode->i_ino = file_index + 2;
  inode->i_mode = S_IFREG | 0644;
  inode->i_uid = GLOBAL_ROOT_UID;
  inode->i_gid = GLOBAL_ROOT_GID;
  set_nlink(inode, 1);
  inode->i_size = size;
  inode->i_blocks = le32_to_cpu(disk_sb.file_size_sectors);
  inode->i_op = &simplefs_file_inode_ops;
  inode->i_fop = &simplefs_file_ops;
  inode->i_private = (void *)(unsigned long)file_index;

  simplefs_set_inode_time(inode);
  return inode;
}

static struct dentry *simplefs_lookup(struct inode *dir,
                                      struct dentry *dentry,
                                      unsigned int flags)
{
  struct simplefs_superblock disk_sb;
  struct inode *inode;
  char name[SIMPLEFS_MAX_NAME];
  u32 file_index;
  int ret;

  if (dentry->d_name.len >= sizeof(name))
  {
    d_add(dentry, NULL);
    return NULL;
  }

  memcpy(name, dentry->d_name.name, dentry->d_name.len);
  name[dentry->d_name.len] = '\0';

  ret = simplefs_read_super(dir->i_sb, &disk_sb);
  if (ret)
    return ERR_PTR(ret);

  ret = simplefs_name_to_index(name, le32_to_cpu(disk_sb.num_files),
                               &file_index);
  if (ret)
  {
    d_add(dentry, NULL);
    return NULL;
  }

  inode = simplefs_make_inode(dir->i_sb, file_index);
  if (!inode)
    return ERR_PTR(-ENOMEM);

  return d_splice_alias(inode, dentry);
}

static const struct inode_operations simplefs_dir_inode_ops = {
    .lookup = simplefs_lookup,
};

static int simplefs_fill_super(struct super_block *sb, void *data, int silent)
{
  struct simplefs_superblock disk_sb;
  struct inode *root_inode;
  int ret;

  if (!sb_set_blocksize(sb, SIMPLEFS_SECTOR_SIZE))
    return -EINVAL;

  ret = simplefs_read_super(sb, &disk_sb);
  if (ret)
    return ret;

  ret = simplefs_validate_superblock(&disk_sb, bdev_nr_sectors(sb->s_bdev));
  if (ret)
    return ret;

  sb->s_magic = SIMPLEFS_MAGIC;
  sb->s_op = &simplefs_super_ops;

  root_inode = new_inode(sb);
  if (!root_inode)
    return -ENOMEM;

  root_inode->i_ino = 1;
  root_inode->i_mode = S_IFDIR | 0755;
  root_inode->i_uid = GLOBAL_ROOT_UID;
  root_inode->i_gid = GLOBAL_ROOT_GID;
  set_nlink(root_inode, 2);
  root_inode->i_op = &simplefs_dir_inode_ops;
  root_inode->i_fop = &simplefs_dir_file_ops;
  simplefs_set_inode_time(root_inode);

  sb->s_root = d_make_root(root_inode);
  if (!sb->s_root)
    return -ENOMEM;

  pr_info("simplefs: mounted, files=%u\n", le32_to_cpu(disk_sb.num_files));
  return 0;
}

static struct dentry *simplefs_mount(struct file_system_type *fs_type,
                                     int flags,
                                     const char *dev_name,
                                     void *data)
{
  return mount_bdev(fs_type, flags, dev_name, data, simplefs_fill_super);
}

static struct file_system_type simplefs_fs_type = {
    .owner = THIS_MODULE,
    .name = "simplefs",
    .mount = simplefs_mount,
    .kill_sb = kill_block_super,
    .fs_flags = FS_REQUIRES_DEV,
};

static bool simplefs_registered;

int simplefs_register_vfs(void)
{
  int ret;

  ret = register_filesystem(&simplefs_fs_type);
  if (ret)
    return ret;

  simplefs_registered = true;
  pr_info("simplefs: registered\n");
  return 0;
}

void simplefs_unregister_vfs(void)
{
  if (!simplefs_registered)
    return;

  unregister_filesystem(&simplefs_fs_type);
  simplefs_registered = false;
}
