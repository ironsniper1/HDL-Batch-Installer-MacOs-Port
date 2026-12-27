/* mac_disks.c - see mac_disks.h */
#include "mac_disks.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOBSD.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/storage/IOBDMedia.h>
#include <IOKit/storage/IOCDMedia.h>
#include <IOKit/storage/IODVDMedia.h>
#include <IOKit/storage/IOMedia.h>
#include <IOKit/storage/IOStorageDeviceCharacteristics.h>
#include <IOKit/storage/IOStorageProtocolCharacteristics.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/param.h>

static void copy_string(CFTypeRef value, char *out, size_t size)
{
    out[0] = '\0';
    if (value != NULL && CFGetTypeID(value) == CFStringGetTypeID() &&
        !CFStringGetCString((CFStringRef)value, out, (CFIndex)size, kCFStringEncodingUTF8))
        out[0] = '\0';
}

static void trim(char *s)
{
    size_t len = strlen(s), start = 0;
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    while (isspace((unsigned char)s[start]))
        ++start;
    memmove(s, s + start, len - start + 1);
}

static void property_string(io_registry_entry_t entry, CFStringRef key, char *out, size_t size)
{
    CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, kCFAllocatorDefault, 0);
    copy_string(value, out, size);
    if (value != NULL)
        CFRelease(value);
}

static int64_t property_number(io_registry_entry_t entry, CFStringRef key, int64_t fallback)
{
    int64_t result = fallback;
    CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, kCFAllocatorDefault, 0);
    if (value != NULL) {
        if (CFGetTypeID(value) == CFNumberGetTypeID())
            CFNumberGetValue((CFNumberRef)value, kCFNumberSInt64Type, &result);
        else if (CFGetTypeID(value) == CFBooleanGetTypeID())
            result = CFBooleanGetValue((CFBooleanRef)value);
        CFRelease(value);
    }
    return result;
}

/* Reads dict[key], where dict is a property of the entry or one of its parents. */
static void parent_dict_string(io_registry_entry_t entry, CFStringRef dict_name, CFStringRef key,
                               char *out, size_t size)
{
    CFTypeRef dict = IORegistryEntrySearchCFProperty(
        entry, kIOServicePlane, dict_name, kCFAllocatorDefault,
        kIORegistryIterateRecursively | kIORegistryIterateParents);
    out[0] = '\0';
    if (dict != NULL) {
        if (CFGetTypeID(dict) == CFDictionaryGetTypeID())
            copy_string(CFDictionaryGetValue((CFDictionaryRef)dict, key), out, size);
        CFRelease(dict);
    }
}

/* Follows the I/O Registry up from a media object (partition, APFS volume,
 * snapshot...) to the outermost disk that holds it. Returns its N, or -1. */
static int outermost_disk(io_registry_entry_t media)
{
    int number = -1;
    io_iterator_t it = IO_OBJECT_NULL;
    io_registry_entry_t entry;

    if (property_number(media, CFSTR(kIOMediaWholeKey), 0))
        number = (int)property_number(media, CFSTR(kIOBSDUnitKey), -1);

    if (IORegistryEntryCreateIterator(media, kIOServicePlane,
                                      kIORegistryIterateRecursively | kIORegistryIterateParents,
                                      &it) != KERN_SUCCESS)
        return -1;
    while ((entry = IOIteratorNext(it)) != IO_OBJECT_NULL) {
        if (IOObjectConformsTo(entry, kIOMediaClass) &&
            property_number(entry, CFSTR(kIOMediaWholeKey), 0))
            number = (int)property_number(entry, CFSTR(kIOBSDUnitKey), -1);
        IOObjectRelease(entry);
    }
    IOObjectRelease(it);
    return number;
}

static int outermost_disk_of_node(const char *node)
{
    int number;
    io_service_t media;
    if (strncmp(node, "/dev/", 5) != 0)
        return -1;
    media = IOServiceGetMatchingService(MACH_PORT_NULL,
                                        IOBSDNameMatching(MACH_PORT_NULL, 0, node + 5));
    if (media == IO_OBJECT_NULL)
        return -1;
    number = outermost_disk(media);
    IOObjectRelease(media);
    return number;
}

int mac_list_disks(mac_disk_t *out, int max)
{
    const char *env = getenv("HDLBINST_SHOW_INTERNAL_DISKS");
    const int show_internal = (env != NULL && strcmp(env, "1") == 0);
    struct statfs root, *mounts = NULL;
    int mounted[256], mounted_count = 0, mount_count, boot, i, count = 0;
    CFMutableDictionaryRef match;
    io_iterator_t it;
    io_registry_entry_t media;

    /* If the startup disk cannot be identified, offer nothing at all. */
    if (statfs("/", &root) != 0 || (boot = outermost_disk_of_node(root.f_mntfromname)) < 0)
        return -1;

    mount_count = getmntinfo(&mounts, MNT_NOWAIT);
    for (i = 0; i < mount_count && mounted_count < 256; ++i) {
        int n = outermost_disk_of_node(mounts[i].f_mntfromname);
        if (n >= 0)
            mounted[mounted_count++] = n;
    }

    match = IOServiceMatching(kIOMediaClass);
    if (match == NULL)
        return -1;
    CFDictionarySetValue(match, CFSTR(kIOMediaWholeKey), kCFBooleanTrue);
    if (IOServiceGetMatchingServices(MACH_PORT_NULL, match, &it) != KERN_SUCCESS)
        return -1;

    while ((media = IOIteratorNext(it)) != IO_OBJECT_NULL) {
        mac_disk_t d;
        char location[32], vendor[64], product[64];
        int usable;

        memset(&d, 0, sizeof(d));
        d.number = (int)property_number(media, CFSTR(kIOBSDUnitKey), -1);
        d.size = (uint64_t)property_number(media, CFSTR(kIOMediaSizeKey), 0);
        d.block_size = (uint32_t)property_number(media, CFSTR(kIOMediaPreferredBlockSizeKey), 512);
        property_string(media, CFSTR(kIOMediaContentKey), d.content, sizeof(d.content));
        parent_dict_string(media, CFSTR(kIOPropertyProtocolCharacteristicsKey),
                           CFSTR(kIOPropertyPhysicalInterconnectTypeKey), d.bus, sizeof(d.bus));
        parent_dict_string(media, CFSTR(kIOPropertyProtocolCharacteristicsKey),
                           CFSTR(kIOPropertyPhysicalInterconnectLocationKey), location, sizeof(location));
        parent_dict_string(media, CFSTR(kIOPropertyDeviceCharacteristicsKey),
                           CFSTR(kIOPropertyVendorNameKey), vendor, sizeof(vendor));
        parent_dict_string(media, CFSTR(kIOPropertyDeviceCharacteristicsKey),
                           CFSTR(kIOPropertyProductNameKey), product, sizeof(product));
        trim(vendor);
        trim(product);
        snprintf(d.model, sizeof(d.model), "%s%s%s", vendor, vendor[0] ? " " : "", product);
        if (d.model[0] == '\0')
            strcpy(d.model, "Unknown disk");

        usable = d.number >= 0 && d.size > 0 && d.number != boot &&
                 outermost_disk(media) == d.number && /* not an APFS container etc. */
                 property_number(media, CFSTR(kIOMediaWritableKey), 0) &&
                 !IOObjectConformsTo(media, kIOCDMediaClass) &&
                 !IOObjectConformsTo(media, kIODVDMediaClass) &&
                 !IOObjectConformsTo(media, kIOBDMediaClass);

        if (strcmp(location, kIOPropertyInterconnectFileKey) == 0) /* attached disk image */
            usable = usable && d.content[0] == '\0'; /* raw images only, not .dmg volumes */
        else if (strcmp(location, kIOPropertyExternalKey) != 0) /* internal or unknown */
            usable = usable && show_internal;
        IOObjectRelease(media);

        if (!usable || count >= max)
            continue;

        /* rdisk is unbuffered and much faster, but needs whole-block transfers;
         * the PS2 tools work in 512 byte units. */
        snprintf(d.path, sizeof(d.path), "/dev/%sdisk%d", d.block_size == 512 ? "r" : "", d.number);
        for (i = 0; i < mounted_count; ++i)
            if (mounted[i] == d.number)
                d.is_mounted = 1;

        /* keep the list ordered by disk number */
        for (i = count++; i > 0 && out[i - 1].number > d.number; --i)
            out[i] = out[i - 1];
        out[i] = d;
    }
    IOObjectRelease(it);
    return count;
}

int mac_find_disk(int number, mac_disk_t *out)
{
    mac_disk_t disks[MAC_MAX_DISKS];
    int i, count = mac_list_disks(disks, MAC_MAX_DISKS);
    for (i = 0; i < count; ++i)
        if (disks[i].number == number) {
            if (out != NULL)
                *out = disks[i];
            return 0;
        }
    return -1;
}

int mac_parse_disk_number(const char *name)
{
    static const char *const prefixes[] = {"/dev/rdisk", "/dev/disk", "hdd"};
    size_t i;
    for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
        const size_t len = strlen(prefixes[i]);
        const char *p = name + len;
        int number = 0, digits = 0;
        if (strncasecmp(name, prefixes[i], len) != 0)
            continue;
        while (isdigit((unsigned char)*p) && ++digits < 6)
            number = number * 10 + (*p++ - '0');
        if (digits > 0 && *p == (i == 2 ? ':' : '\0') && (i != 2 || p[1] == '\0'))
            return number;
        return -1;
    }
    return -1;
}
