#ifndef GETPHYSICALDRIVES_H
#define GETPHYSICALDRIVES_H
#ifdef _WIN32
#include <windows.h>
#endif
#include <iostream>
#include <vector>
#include <string>

struct DiskInfo {
    std::string deviceID;
    std::string caption;
    std::string bustype;
};
std::vector<DiskInfo> GetPhysicalDrives();

#endif // GETPHYSICALDRIVES_H
