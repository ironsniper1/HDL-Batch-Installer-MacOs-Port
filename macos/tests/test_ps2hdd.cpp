// Exercises PFSShell (the class behind the format, partition and file browser
// windows). usage: test_ps2hdd disk_a disk_b file scratch_dir. Erases both disks!
#include "PFSShell.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { fflush(stdout); std::cerr << "\nFAILED line " << __LINE__ << ": " #x "\n"; exit(1); } } while (0)

static bool has(const std::vector<iox_dirent_t>& list, const std::string& name)
{
    for (const auto& e : list) if (name == e.name) return true;
    return false;
}
static std::string contents(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

int main(int argc, char** argv)
{
    CHECK(argc == 5);
    const std::string a = argv[1], b = argv[2], file = argv[3], tmp = argv[4];
    PFSShell shell;
    std::vector<iox_dirent_t> list;

    // refused disks must be an error, not the end of the program
    CHECK(shell.SelectDevice("/dev/disk0") != 0);
    CHECK(shell.SelectDevice("/dev/rdisk0") != 0);
    CHECK(shell.SelectDevice(tmp + "/missing") != 0);

    for (const std::string& disk : {a, b})
    {
        CHECK(shell.SelectDevice(disk) == 0);
        CHECK(shell.FormatDevice() >= 0);
        CHECK(shell.lspart(1, &list) == 0);
        CHECK(has(list, "__mbr") && has(list, "__net") && has(list, "__system") && has(list, "__common"));
    }

    // files, on disk a
    CHECK(shell.SelectDevice(a) == 0);
    CHECK(shell.mkpart("+OPL", 640, "PFS") == 0);
    CHECK(shell.pfs_mkdir("hdd0:+OPL", "/", "ART") >= 0);
    CHECK(shell.copyto("hdd0:+OPL", "/ART/file.bin", file.c_str()) == 0);
    CHECK(shell.ls("hdd0:+OPL", "/ART/", &list) == 0 && has(list, "file.bin"));
    CHECK(shell.pfs_rename("hdd0:+OPL", "/ART/", "file.bin", "pfs0:/ART/new.bin") >= 0);
    CHECK(shell.recoverfile("hdd0:+OPL", "/ART/new.bin", (tmp + "/out.bin").c_str()) == 0);
    CHECK(!contents(file).empty() && contents(file) == contents(tmp + "/out.bin"));

    // switching disks must not mix them up
    CHECK(shell.SelectDevice(b) == 0);
    CHECK(shell.lspart(1, &list) == 0 && !has(list, "+OPL"));
    CHECK(shell.mkpart("+ONLYB", 128, "PFS") == 0);
    CHECK(shell.SelectDevice(a) == 0);
    CHECK(shell.lspart(1, &list) == 0 && has(list, "+OPL") && !has(list, "+ONLYB"));
    CHECK(shell.RemovePartition("__common") >= 0);
    CHECK(shell.SelectDevice(b) == 0);
    CHECK(shell.lspart(1, &list) == 0 && has(list, "__common") && has(list, "+ONLYB") && !has(list, "+OPL"));

    // no resources may run out over a long session
    for (int i = 0; i < 150; i++) CHECK(shell.SelectDevice(i % 2 ? a : b) == 0);

    // and the file is still intact after all that
    CHECK(shell.SelectDevice(a) == 0);
    remove((tmp + "/out.bin").c_str());
    CHECK(shell.recoverfile("hdd0:+OPL", "/ART/new.bin", (tmp + "/out.bin").c_str()) == 0);
    CHECK(contents(file) == contents(tmp + "/out.bin"));
    CHECK(shell.pfs_rm("hdd0:+OPL", "/ART/", "new.bin") >= 0);
    CHECK(shell.ls("hdd0:+OPL", "/ART/", &list) == 0 && !has(list, "new.bin"));
    CHECK(shell.pfs_rmdir("hdd0:+OPL", "/", "ART") >= 0);
    shell.CloseDevice();
    printf("\nPFSShell: %d checks passed\n", checks);
}
