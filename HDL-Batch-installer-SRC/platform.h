/***************************************************************
 * Name:      platform.h
 * Purpose:   Everything that differs between Windows and macOS
 * License:   GPL-3.0
 **************************************************************/
#ifndef HDLBINST_PLATFORM_H
#define HDLBINST_PLATFORM_H

#include <wx/arrstr.h>
#include <wx/icon.h>
#include <wx/string.h>
#include <wx/window.h>

#ifdef __WXMSW__
#define PSEP              "\\"
#define PSEP_CHAR         '\\'
#define HDL_DUMP_CMD      "HDL.EXE"
#define MOUNT_ROOT(mount) ((mount) + ":\\")
#define DEFAULT_ISO_DIR   "C:\\"
#else
#define PSEP              "/"
#define PSEP_CHAR         '/'
#define HDL_DUMP_CMD      "hdl_dump" // found through PATH, see Plat::Init()
#define MOUNT_ROOT(mount) ((mount) + "/")
#define DEFAULT_ISO_DIR   wxGetHomeDir()
// The icon comes from the application bundle
#undef wxICON
#define wxICON(name)      wxIcon()
#endif

namespace Plat
{
/// Must run before anything touches a relative path
void Init();

/// Folder (ending in a separator) with config, boot.kelf, icons and downloads
wxString AppDir();
wxString HdlDumpPath();

/// Quotes one argument of a wxExecute() command line
wxString Quote(const wxString& argument);

/// Command lines for the external tools
wxString FetchCmd(const wxString& url, const wxString& file, bool progress = true, bool check_cert = true);
wxString FetchProbeCmd(const wxString& url);  ///< succeeds if the url exists
wxString FetchPrintCmd(const wxString& url);  ///< writes the contents to stdout
wxString UnzipIconsCmd();                     ///< Common/ICONDB.ZIP into Common/
wxString PingCmd();
wxString ShowFileCmd(const wxString& file);
wxString OpenFolderCmd(const wxString& mountpoint);

/// "4" <-> "\\.\PHYSICALDRIVE4" or "/dev/rdisk4"
wxString DiskToken(const wxString& number);
wxString DiskNumber(const wxString& token);

/// Asks for permission to use disks that look like they could be from a PS2
void RequestPS2DiskAccess();
/// Asks for permission to use one disk (or image file). False if not granted
bool RequestDiskAccess(const wxString& token);
/// True (after telling the user) if macOS is using volumes of that disk
bool DiskIsBusy(const wxString& token);
}

#endif // HDLBINST_PLATFORM_H
