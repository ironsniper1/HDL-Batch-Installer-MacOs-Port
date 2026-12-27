/*
 * mac_disks.h - which disks this port may touch, and how to reach them.
 *
 * Shared by the GUI and hdl_dump, so both apply the same safety rules.
 * Disks are named "hddN:" (as on Windows), where N is the N of /dev/diskN.
 */
#ifndef MAC_DISKS_H
#define MAC_DISKS_H
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAC_MAX_DISKS 64

typedef struct mac_disk
{
    int number;          /* N in /dev/diskN */
    char model[128];     /* "Vendor Product" */
    char bus[32];        /* "USB", "SATA", "Virtual Interface"... */
    char content[64];    /* partition scheme macOS recognised; "" if none */
    char path[32];       /* device node to use for I/O */
    uint64_t size;       /* bytes */
    uint32_t block_size; /* bytes */
    int is_mounted;      /* a volume of this disk is mounted */
} mac_disk_t;

/* Lists usable whole disks. Never includes the startup disk. Internal disks are
 * left out unless HDLBINST_SHOW_INTERNAL_DISKS=1. Returns the count, or -1. */
int mac_list_disks(mac_disk_t *out, int max);

/* 0 and fills *out if disk N is usable, -1 otherwise. */
int mac_find_disk(int number, mac_disk_t *out);

/* Accepts "hdd4:", "/dev/disk4" or "/dev/rdisk4". Returns N, or -1. */
int mac_parse_disk_number(const char *name);

#ifdef __cplusplus
}
#endif
#endif
