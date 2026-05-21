# SimpleFS_MukhachevaPolina1304

Реализация SimpleFS для Linux 6.12.36

## Сборка

```
make
make user
```

## Загрузка

```
sudo insmod simplefs.ko disk_name=/dev/vdb sb2_offset=100 max_filename_len=32 file_size_sectors=4
sudo mount -t simplefs /dev/vdb /mnt/simplefs
```

## Проверка чтения и записи

```
echo -n "hello simplefs" | sudo tee /mnt/simplefs/file0
sudo dd if=/mnt/simplefs/file0 bs=1 count=14 status=none
```

## Тесты через пользовательскую программу

```
sudo ./simplefs_tool test /mnt/simplefs
sudo ./simplefs_tool zero /mnt/simplefs/file0
sudo ./simplefs_tool hashes /mnt/simplefs/file0
sudo ./simplefs_tool map /mnt/simplefs/file0 file3
sudo ./simplefs_tool erase /mnt/simplefs/file0
```
Некоторые из этих операций могут долго отрабатывать (несколько минут) если обходят много файлов (десятки тысяч)

После `erase` файловая система стирает суперблоки, поэтому дальше лучше сделать следующее

```
sudo umount /mnt/simplefs
sudo rmmod simplefs
```
