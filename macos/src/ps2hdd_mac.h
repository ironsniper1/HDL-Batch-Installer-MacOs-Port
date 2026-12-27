/* ps2hdd_mac.h - opens and closes the disk used by libps2hdd (pfsshell). */
#ifndef PS2HDD_MAC_H
#define PS2HDD_MAC_H
#ifdef __cplusplus
extern "C" {
#endif
/* path: "/dev/[r]diskN" (must be a usable disk) or a disk image file.
 * Returns 0, or -errno. Closes any disk that was open before. */
int ps2hdd_open(const char *path);
void ps2hdd_close(void);
#ifdef __cplusplus
}
#endif
#endif
