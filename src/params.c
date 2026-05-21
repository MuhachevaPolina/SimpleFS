#include <linux/module.h>
#include "params.h"

char *disk_name = "/dev/vdb";
module_param(disk_name, charp, 0444);
MODULE_PARM_DESC(disk_name, "Block device for SimpleFS");

int sb2_offset = 100;
module_param(sb2_offset, int, 0444);
MODULE_PARM_DESC(sb2_offset, "Sector number of the second superblock copy");

int max_filename_len = SIMPLEFS_MAX_NAME;
module_param(max_filename_len, int, 0444);
MODULE_PARM_DESC(max_filename_len, "Maximum file name length");

int file_size_sectors = 4;
module_param(file_size_sectors, int, 0444);
MODULE_PARM_DESC(file_size_sectors, "File size in sectors");
