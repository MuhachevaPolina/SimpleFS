#include "simplefs_ioctl.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

static bool is_file_name(const char *name)
{
  if (std::strncmp(name, "file", 4) != 0 || name[4] == '\0')
    return false;

  for (int i = 4; name[i] != '\0'; i++)
  {
    if (name[i] < '0' || name[i] > '9')
      return false;
  }

  return true;
}

static std::string make_path(const std::string &dir, const char *name)
{
  if (!dir.empty() && dir.back() == '/')
    return dir + name;
  return dir + "/" + name;
}

static unsigned int parse_uint(const char *s)
{
  char *end = NULL;
  unsigned long value = std::strtoul(s, &end, 10);

  if (s[0] == '\0' || *end != '\0')
    return 0;

  return (unsigned int)value;
}

static int open_rw(const std::string &path)
{
  int fd = open(path.c_str(), O_RDWR);
  if (fd < 0)
    std::perror(path.c_str());
  return fd;
}

static int cmd_test(const std::string &mount_dir, unsigned int limit)
{
  DIR *dir = opendir(mount_dir.c_str());
  if (!dir)
  {
    std::perror("opendir");
    return 1;
  }

  std::srand((unsigned int)std::time(NULL));

  unsigned int checked = 0;
  unsigned int errors = 0;

  while (dirent *de = readdir(dir))
  {
    if (!is_file_name(de->d_name))
      continue;

    if (limit != 0 && checked >= limit)
      break;

    std::string path = make_path(mount_dir, de->d_name);
    int fd = open_rw(path);
    if (fd < 0)
    {
      errors++;
      continue;
    }

    int value = std::rand();
    int read_value = 0;

    if (write(fd, &value, sizeof(value)) != (ssize_t)sizeof(value))
    {
      std::perror("write");
      errors++;
      close(fd);
      continue;
    }

    if (lseek(fd, 0, SEEK_SET) < 0)
    {
      std::perror("lseek");
      errors++;
      close(fd);
      continue;
    }

    if (read(fd, &read_value, sizeof(read_value)) != (ssize_t)sizeof(read_value) ||
        read_value != value)
    {
      std::cerr << de->d_name << ": read/write mismatch\n";
      errors++;
    }

    close(fd);
    checked++;

    if (limit == 0 && checked % 1000 == 0)
      std::cout << "checked " << checked << " files...\n";
  }

  closedir(dir);

  std::cout << "checked=" << checked << " errors=" << errors << "\n";
  return errors ? 1 : 0;
}

static int cmd_no_arg_ioctl(const std::string &path, unsigned int cmd)
{
  int fd = open_rw(path);
  if (fd < 0)
    return 1;

  int ret = ioctl(fd, cmd);
  if (ret < 0)
  {
    std::perror("ioctl");
    close(fd);
    return 1;
  }

  close(fd);
  return 0;
}

static int cmd_hashes(const std::string &path, unsigned int limit, bool all)
{
  int fd = open_rw(path);
  if (fd < 0)
    return 1;

  simplefs_hashes_arg arg{};

  if (ioctl(fd, SIMPLEFS_IOCTL_GET_HASHES, &arg) < 0)
  {
    std::perror("ioctl");
    close(fd);
    return 1;
  }

  std::cout << "files total: " << arg.count << "\n";

  unsigned int count = arg.count;
  if (!all && count > limit)
    count = limit;

  std::vector<simplefs_file_hash> entries(count);

  arg.max_entries = count;
  arg.entries = (simplefs_u64)(uintptr_t)entries.data();

  if (count != 0 && ioctl(fd, SIMPLEFS_IOCTL_GET_HASHES, &arg) < 0)
  {
    std::perror("ioctl");
    close(fd);
    return 1;
  }

  for (unsigned int i = 0; i < count; i++)
  {
    std::cout << "file" << entries[i].file_index
              << ": start=" << entries[i].start_sector
              << " sectors=" << entries[i].sector_count
              << " checksum=" << entries[i].checksum << "\n";
  }

  if (!all && arg.count > limit)
    std::cout << "shown only " << limit << ", use 'all' to print all\n";

  close(fd);
  return 0;
}

static int cmd_map(const std::string &path, const char *file_name)
{
  int fd = open_rw(path);
  if (fd < 0)
    return 1;

  simplefs_map_arg map{};
  std::snprintf(map.name, sizeof(map.name), "%s", file_name);

  if (ioctl(fd, SIMPLEFS_IOCTL_GET_MAP, &map) < 0)
  {
    std::perror("ioctl");
    close(fd);
    return 1;
  }

  std::cout << map.name << ": start=" << map.start_sector
            << " sectors=" << map.sector_count << "\n";

  close(fd);
  return 0;
}

static void usage(const char *prog)
{
  std::cerr
      << "usage:\n"
      << "  " << prog << " test <mount_dir> [max_files]\n"
      << "  " << prog << " zero <any_simplefs_file>\n"
      << "  " << prog << " erase <any_simplefs_file>\n"
      << "  " << prog << " hashes <any_simplefs_file> [limit|all]\n"
      << "  " << prog << " map <any_simplefs_file> <file_name>\n";
}

int main(int argc, char **argv)
{
  if (argc < 3)
  {
    usage(argv[0]);
    return 1;
  }

  std::string cmd = argv[1];

  if (cmd == "test")
  {
    unsigned int limit = 0;
    if (argc >= 4)
    {
      limit = parse_uint(argv[3]);
      if (limit == 0)
      {
        std::cerr << "bad max_files\n";
        return 1;
      }
    }
    return cmd_test(argv[2], limit);
  }

  if (cmd == "zero")
  {
    std::cout << "zero all files..." << std::flush;
    int ret = cmd_no_arg_ioctl(argv[2], SIMPLEFS_IOCTL_ZERO_FILES);
    if (ret == 0)
      std::cout << "done\n";
    return ret;
  }

  if (cmd == "erase")
  {
    std::cout << "erase filesystem..." << std::flush;
    int ret = cmd_no_arg_ioctl(argv[2], SIMPLEFS_IOCTL_ERASE_FS);
    if (ret == 0)
      std::cout << "done\n";
    return ret;
  }

  if (cmd == "hashes")
  {
    unsigned int limit = 20;
    bool all = false;

    if (argc >= 4)
    {
      if (std::strcmp(argv[3], "all") == 0)
      {
        all = true;
      }
      else
      {
        limit = parse_uint(argv[3]);
        if (limit == 0)
        {
          std::cerr << "bad limit\n";
          return 1;
        }
      }
    }

    return cmd_hashes(argv[2], limit, all);
  }

  if (cmd == "map")
  {
    if (argc != 4)
    {
      usage(argv[0]);
      return 1;
    }
    return cmd_map(argv[2], argv[3]);
  }

  usage(argv[0]);
  return 1;
}
