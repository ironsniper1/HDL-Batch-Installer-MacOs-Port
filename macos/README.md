# HDL Batch Installer for macOS

## Opening it on another Mac

Runs on Intel Macs with macOS 10.13 or later and on Apple Silicon Macs with macOS 11
or later. Nothing else has to be installed, except
[macFUSE](https://macfuse.github.io/) to mount PS2 partitions; everything else,
including the PFS FileBrowser, works without it.

Unless it was signed with an Apple Developer ID and notarized, macOS blocks the
downloaded application the first time:

- macOS 14 and earlier: right click the application, choose **Open**, then **Open**.
- macOS 15 and later: open it once, then go to System Settings, Privacy & Security, and
  choose **Open Anyway**.

## Build

```sh
brew install cmake
./build.sh
```

The first time, this downloads wxWidgets and builds it for both processor types, which
takes a while. Install macFUSE before building, or the result will not be able to mount
partitions on any Mac.

The results are `build/HDL Batch Installer.app` and `build/HDL-Batch-Installer-macOS.zip`,
the file to share. `build.sh` also runs the tests, which use disk images and never a real
disk, and checks that the application does not depend on anything from your Mac.

## Using it

- **Connecting a PS2 drive:** macOS says that the disk is not readable. Choose
  **Ignore**, never *Initialize*.
- **Password prompt:** macOS only lets administrators access disks directly. When you
  search for PS2 drives the program asks for permission to use the external disks that
  have no Mac partition map. It lasts until the disk is unplugged.
- **Which disks are shown:** `hdd4:` is `/dev/disk4`. The startup disk is never shown.
  Other internal disks are hidden; to use a PS2 drive installed inside a Mac, start the
  program with `HDLBINST_SHOW_INTERNAL_DISKS=1`.
- **Formatting** is refused while macOS is using a volume of that disk.
- **Disk images** can be used as if they were drives:
  `hdiutil attach -nomount -imagekey diskimage-class=CRawDiskImage image.img`

Settings, downloads, extracted MBRs, `boot.kelf` and the log (`logs/HDLBInst.log`) are in
`~/Library/Application Support/HDLBInst`.

## Differences from Windows

- Partitions are mounted on the `PS2 partition` folder there, not on a drive letter.
- "Update HDL-Dump" is disabled: `hdl_dump` is part of the application.
- The icon package is downloaded when needed, not the first time the program starts.
- There is no NBD support.

## How it is put together

| | |
|---|---|
| `src/mac_disks.c` | Decides which disks can be used. Shared by the GUI and `hdl_dump` |
| `src/platform_mac.cpp` | macOS side of `platform.h` |
| `src/ps2hdd_mac.c` | Opens disks for libps2hdd |
| `vendor/hdl-dump` | [ps2homebrew/hdl-dump](https://github.com/ps2homebrew/hdl-dump) `32c296c` |
| `vendor/pfsshell` | [ps2homebrew/pfsshell](https://github.com/ps2homebrew/pfsshell) `5d4ef4d`, with [ps2sdk](https://github.com/ps2dev/ps2sdk) `a95cef6` |
| `patches/` | Applied to copies in `build/`; the files in `vendor/` are unmodified |
