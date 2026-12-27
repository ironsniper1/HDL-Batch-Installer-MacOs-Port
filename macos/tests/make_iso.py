"""Writes a tiny disc image that hdl_dump takes for a PS2 DVD.
usage: make_iso.py out.iso SLUS_123.45 size_in_mb"""
import random
import struct
import sys

SECTOR = 2048
path, elf, megabytes = sys.argv[1], sys.argv[2], int(sys.argv[3])


def both(fmt, value):
    return struct.pack("<" + fmt, value) + struct.pack(">" + fmt, value)


def record(name, sector, size, flags):
    length = 33 + len(name) + (1 - len(name) % 2)
    r = bytes([length, 0]) + both("I", sector) + both("I", size) + bytes(7)
    r += bytes([flags, 0, 0]) + both("H", 1) + bytes([len(name)]) + name
    return r.ljust(length, b"\0")


sectors = megabytes * 1024 * 1024 // SECTOR
cnf = ("BOOT2 = cdrom0:\\%s;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n" % elf).encode()
root = record(b"\0", 20, SECTOR, 2)

pvd = bytearray(SECTOR)
pvd[0:8] = b"\x01CD001\x01\0"
pvd[8:40] = b"PLAYSTATION".ljust(32)
pvd[40:72] = b"TESTDISC".ljust(32)
pvd[80:88] = both("I", sectors)
pvd[120:132] = both("H", 1) + both("H", 1) + both("H", SECTOR)
pvd[132:140] = both("I", 10)
pvd[140:144] = struct.pack("<I", 18)
pvd[156:156 + len(root)] = root

rng = random.Random(elf)
with open(path, "wb") as f:
    f.write(bytes(16 * SECTOR))
    f.write(pvd)
    f.write(b"\xffCD001\x01".ljust(SECTOR, b"\0"))
    f.write((b"\x01\0" + struct.pack("<IH", 20, 1) + b"\0\0").ljust(SECTOR, b"\0"))
    f.write(bytes(SECTOR))
    f.write((root + record(b"\x01", 20, SECTOR, 2) + record(b"SYSTEM.CNF;1", 21, len(cnf), 0)).ljust(SECTOR, b"\0"))
    f.write(cnf.ljust(SECTOR, b"\0"))
    left = (sectors - 22) * SECTOR
    while left:
        n = min(left, 1 << 20)
        f.write(rng.getrandbits(n * 8).to_bytes(n, "little"))
        left -= n
