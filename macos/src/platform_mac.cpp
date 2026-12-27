/***************************************************************
 * Name:      platform_mac.cpp
 * Purpose:   macOS side of platform.h, and the list of drives
 * License:   GPL-3.0
 **************************************************************/
#include "platform.h"
#include "GetPhysicalDrives.h"
#include "mac_disks.h"

#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/fileconf.h>
#include <wx/intl.h>
#include <wx/msgdlg.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

#include <cstdio>
#include <iostream>
#include <string>
#include <vector>
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace Plat
{
static wxString ToolsDir() { return wxPathOnly(wxStandardPaths::Get().GetExecutablePath()); }

wxString AppDir()
{
    // Overridable so that tests do not touch the real settings
    wxString dir;
    if (!wxGetEnv("HDLBINST_DATA_DIR", &dir) || dir.empty())
        dir = wxGetHomeDir() + "/Library/Application Support/HDLBInst";
    return dir.EndsWith("/") ? dir : dir + "/";
}
wxString HdlDumpPath() { return ToolsDir() + "/hdl_dump"; }

void Init()
{
    // hdl_dump and pfsfuse are inside the application bundle
    wxString path;
    wxGetEnv("PATH", &path);
    wxSetEnv("PATH", ToolsDir() + ":/usr/bin:/bin:/usr/sbin:/sbin" + (path.empty() ? "" : ":" + path));

    // The bundle is read-only: work in a folder of our own instead
    const wxString dir = AppDir(), resources = wxStandardPaths::Get().GetResourcesDir() + "/";
    wxFileName::Mkdir(dir + "Common", 0755, wxPATH_MKDIR_FULL);
    if (!wxFileExists(dir + "Common/config.INI") && wxCopyFile(resources + "config.INI", dir + "Common/config.INI"))
    {
        wxFileConfig config(wxEmptyString, wxEmptyString, dir + "Common/config.INI");
        config.Write("Game_search/Default_iso_path", wxGetHomeDir());
        config.Flush();
    }
    if (!wxFileExists(dir + "boot.kelf"))
        wxCopyFile(resources + "boot.kelf", dir + "boot.kelf");
    if (!wxSetWorkingDirectory(dir))
        std::cerr << "can't use " << dir << "\n";

    // Without a terminal, messages that say "see the log" need a log to point at
    if (!isatty(STDOUT_FILENO))
    {
        wxFileName::Mkdir(dir + "logs", 0755, wxPATH_MKDIR_FULL);
        const std::string log = (dir + "logs/HDLBInst.log").ToStdString(wxConvUTF8);
        if (freopen(log.c_str(), "w", stdout) != nullptr)
        {
            dup2(STDOUT_FILENO, STDERR_FILENO);
            setvbuf(stdout, nullptr, _IOLBF, 0);
        }
    }
}

wxString Quote(const wxString& argument)
{
    wxString escaped = argument;
    escaped.Replace("\\", "\\\\");
    escaped.Replace("\"", "\\\"");
    return "\"" + escaped + "\"";
}

wxString FetchCmd(const wxString& url, const wxString& file, bool progress, bool check_cert)
{
    wxString cmd = "/usr/bin/curl -fL --globoff ";
    cmd += progress ? "--progress-bar " : "-sS ";
    if (!check_cert) cmd += "--insecure ";
    return cmd + "-o " + Quote(file) + " " + Quote(url);
}
wxString FetchProbeCmd(const wxString& url) { return "/usr/bin/curl -fsSIL --max-time 20 -o /dev/null " + Quote(url); }
wxString FetchPrintCmd(const wxString& url) { return "/usr/bin/curl -fsSL --max-time 20 " + Quote(url); }
wxString UnzipIconsCmd() { return "/usr/bin/unzip -q -o Common/ICONDB.ZIP -d Common"; }
wxString PingCmd() { return "/sbin/ping -c 1 -t 5 google.com"; }
wxString ShowFileCmd(const wxString& file) { return "/usr/bin/open -R " + Quote(file); }
wxString OpenFolderCmd(const wxString& mountpoint) { return "/usr/bin/open " + Quote(mountpoint); }

wxString DiskToken(const wxString& number)
{
    long n = -1;
    mac_disk_t disk;
    if (number.ToLong(&n) && mac_find_disk((int)n, &disk) == 0)
        return disk.path;
    return "/dev/rdisk" + number;
}
wxString DiskNumber(const wxString& token)
{
    return wxString::Format("%d", mac_parse_disk_number(token.utf8_str()));
}

static bool HaveAccess(const mac_disk_t& disk) { return access(disk.path, R_OK|W_OK) == 0; }

/// Makes the current user the owner of these device nodes. macOS shows its own
/// password prompt, and undoes the change when the disk is unplugged.
static bool TakeOwnership(const std::vector<mac_disk_t>& disks)
{
    std::string nodes, names;
    for (const mac_disk_t& disk : disks)
    {
        const std::string n = std::to_string(disk.number);
        nodes += " /dev/disk" + n + " /dev/rdisk" + n;
        names += (names.empty() ? "disk" : ", disk") + n;
    }
    // Only numbers go into this script, never text that comes from a device
    std::string script = "do shell script \"/usr/sbin/chown " + std::to_string(getuid()) + nodes +
                         "\" with prompt \"HDL Batch Installer needs direct access to " + names +
                         " to work with PS2 hard drives.\" with administrator privileges";
    char osascript[] = "/usr/bin/osascript", dash_e[] = "-e";
    char *args[] = {osascript, dash_e, &script[0], nullptr};
    pid_t pid;
    int status = -1;
    if (posix_spawn(&pid, osascript, nullptr, nullptr, args, environ) != 0)
        return false;
    while (waitpid(pid, &status, 0) == -1 && errno == EINTR) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void RequestPS2DiskAccess()
{
    mac_disk_t all[MAC_MAX_DISKS];
    std::vector<mac_disk_t> wanted;
    const int count = mac_list_disks(all, MAC_MAX_DISKS);
    for (int i = 0; i < count; i++)
    {
        // macOS does not recognise APA, so a PS2 disk has no known scheme, or an
        // MBR if it is a hybrid. Leave disks with Mac/PC volumes in use alone.
        const wxString content = all[i].content;
        if ((content.empty() || content == "FDisk_partition_scheme") && !all[i].is_mounted && !HaveAccess(all[i]))
            wanted.push_back(all[i]);
    }
    if (!wanted.empty() && !TakeOwnership(wanted))
        std::cerr << "access to the disks was not granted\n";
}

bool RequestDiskAccess(const wxString& token)
{
    if (!token.StartsWith("/dev/")) return true; // image file
    mac_disk_t disk;
    if (mac_find_disk(mac_parse_disk_number(token.utf8_str()), &disk) != 0) return false;
    return HaveAccess(disk) || (TakeOwnership({disk}) && HaveAccess(disk));
}

bool DiskIsBusy(const wxString& token)
{
    mac_disk_t disk;
    if (mac_find_disk(mac_parse_disk_number(token.utf8_str()), &disk) != 0 || !disk.is_mounted)
        return false;
    wxMessageBox(wxString::Format(_("%s has volumes that are in use by macOS.\n\nIf you are sure this is the right disk, unmount them in Disk Utility and try again."), token),
                 wxMessageBoxCaptionStr, wxICON_ERROR);
    return true;
}
}

std::vector<DiskInfo> GetPhysicalDrives()
{
    std::vector<DiskInfo> drives;
    mac_disk_t disks[MAC_MAX_DISKS];
    const int count = mac_list_disks(disks, MAC_MAX_DISKS);
    for (int i = 0; i < count; i++)
    {
        char size[32];
        snprintf(size, sizeof(size), " (%.1f GB)", disks[i].size / 1e9);
        drives.push_back({disks[i].path, std::string(disks[i].model) + size + (disks[i].is_mounted ? " - in use by macOS" : ""), disks[i].bus});
    }
    return drives;
}
