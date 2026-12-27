/*
 * ps2hdd_mac.c - see ps2hdd_mac.h
 *
 * Upstream's set_atad_device_path() exits the process on failure, and the
 * init() of the Windows build only swaps the file handle: the APA driver then
 * keeps the partition headers and the size it cached from the previous disk,
 * which could end up written to the new one. Here the APA driver is restarted
 * each time a disk is opened.
 */
#include "ps2hdd_mac.h"
#include "mac_disks.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/disk.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

extern int set_atad_device_handle(int fd);
extern void atad_close(void);
extern int _init_apa(int argc, char *argv[]);
extern int _init_pfs(int argc, char *argv[]);
extern int _init_hdlfs(int argc, char *argv[]);
extern int apaCacheDeinit(void);
extern void apaFreeMem(void *ptr);
extern void *hddFileSlots;

static int device = -1;
static int apa_started = 0, filesystems_started = 0;

void ps2hdd_close(void)
{
    if (device == -1)
        return;
    fsync(device);
    ioctl(device, DKIOCSYNCHRONIZECACHE); /* fails harmlessly on image files */
    atad_close();                         /* closes the descriptor */
    device = -1;
}

int ps2hdd_open(const char *path)
{
    static char *apa_args[] = {"ps2hdd.irx", NULL};
    static char *pfs_args[] = {"pfs.irx", "-m", "1", "-o", "1", "-n", "10", NULL};
    struct stat st;
    int fd;

    ps2hdd_close();

    if (strncmp(path, "/dev/", 5) == 0) {
        if (mac_find_disk(mac_parse_disk_number(path), NULL) != 0)
            return -EPERM; /* startup, internal or unknown disk */
    } else if (stat(path, &st) != 0)
        return -errno;
    else if (!S_ISREG(st.st_mode))
        return -EINVAL;

    fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd == -1)
        return -errno;
    if (set_atad_device_handle(fd) != 0) {
        close(fd);
        return -EIO;
    }
    device = fd;

    if (apa_started) {
        apaCacheDeinit();
        apaFreeMem(hddFileSlots);
        hddFileSlots = NULL;
        apa_started = 0;
    }
    if (_init_apa(1, apa_args) != 0) {
        ps2hdd_close();
        return -EIO;
    }
    apa_started = 1;

    if (!filesystems_started) {
        if (_init_pfs(7, pfs_args) != 0 || _init_hdlfs(0, NULL) != 0) {
            ps2hdd_close();
            return -EIO;
        }
        filesystems_started = 1;
    }
    return 0;
}
