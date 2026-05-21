#include "simplefs.h"

static int simplefs_rw_sector(struct block_device *bdev, sector_t sector,
                              void *buf, bool write)
{
  struct bio *bio;
  struct page *page;
  void *kaddr;
  int ret;

  page = alloc_page(GFP_KERNEL);
  if (!page)
    return -ENOMEM;

  kaddr = kmap_local_page(page);
  if (write)
    memcpy(kaddr, buf, SIMPLEFS_SECTOR_SIZE);
  else
    memset(kaddr, 0, SIMPLEFS_SECTOR_SIZE);
  kunmap_local(kaddr);

  bio = bio_alloc(bdev, 1, write ? REQ_OP_WRITE : REQ_OP_READ, GFP_KERNEL);
  if (!bio)
  {
    __free_page(page);
    return -ENOMEM;
  }

  bio->bi_iter.bi_sector = sector;

  if (bio_add_page(bio, page, SIMPLEFS_SECTOR_SIZE, 0) != SIMPLEFS_SECTOR_SIZE)
  {
    bio_put(bio);
    __free_page(page);
    return -EIO;
  }

  ret = submit_bio_wait(bio);
  bio_put(bio);

  if (!ret && !write)
  {
    kaddr = kmap_local_page(page);
    memcpy(buf, kaddr, SIMPLEFS_SECTOR_SIZE);
    kunmap_local(kaddr);
  }

  __free_page(page);
  return ret;
}

int simplefs_read_sector(struct block_device *bdev, sector_t sector, void *buf)
{
  return simplefs_rw_sector(bdev, sector, buf, false);
}

int simplefs_write_sector(struct block_device *bdev, sector_t sector, const void *buf)
{
  return simplefs_rw_sector(bdev, sector, (void *)buf, true);
}
