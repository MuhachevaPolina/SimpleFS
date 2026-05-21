obj-m += simplefs.o

simplefs-objs := params.o block.o utils.o format.o vfs.o file.o main.o

KBUILD := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KBUILD) M=$(PWD) modules

clean:
	$(MAKE) -C $(KBUILD) M=$(PWD) clean
	rm -f simplefs_tool

user:
	g++ -std=c++17 -Wall -Wextra -O2 simplefs_tool.cpp -o simplefs_tool

load:
	sudo insmod simplefs.ko disk_name=/dev/vdb sb2_offset=100 max_filename_len=32 file_size_sectors=4

unload:
	sudo rmmod simplefs
