/***************************************************************
 * Name:      platform_win.cpp
 * Purpose:   Windows side of platform.h
 * License:   GPL-3.0
 **************************************************************/
#ifdef _WIN32
#include "platform.h"
#include <wx/app.h>
#include <wx/filename.h>

namespace Plat
{
void Init() {}

wxString AppDir()
{
    return wxFileName(wxTheApp->argv[0]).GetPath(wxPATH_GET_VOLUME|wxPATH_GET_SEPARATOR);
}
wxString HdlDumpPath() { return AppDir() + "HDL.EXE"; }
wxString Quote(const wxString& argument) { return "\"" + argument + "\""; }

wxString FetchCmd(const wxString& url, const wxString& file, bool progress, bool check_cert)
{
    wxString cmd = "Common\\wget.exe -q ";
    if (!check_cert) cmd += "--no-check-certificate ";
    if (progress) cmd += "--show-progress ";
    return cmd + url + " -O " + Quote(file);
}
wxString FetchProbeCmd(const wxString& url) { return "Common\\wget.exe -q --spider --no-cache " + Quote(url); }
wxString FetchPrintCmd(const wxString& url) { return "Common\\wget.exe -q " + url + " -O -"; }
wxString UnzipIconsCmd() { return "Common\\7z.exe x -oCommon -bso0 -y Common\\ICONDB.ZIP"; }
wxString PingCmd() { return "ping google.com"; }
wxString ShowFileCmd(const wxString& file) { return "explorer.exe \"/select," + file + "\""; }
wxString OpenFolderCmd(const wxString& mountpoint) { return "explorer.exe " + mountpoint + ":\\"; }

static const wxString DRIVE_PREFIX = "\\\\.\\PHYSICALDRIVE";
wxString DiskToken(const wxString& number) { return DRIVE_PREFIX + number; }
wxString DiskNumber(const wxString& token) { return token.Mid(DRIVE_PREFIX.length()); }

// The Windows build always runs as administrator
void RequestPS2DiskAccess() {}
bool RequestDiskAccess(const wxString&) { return true; }
bool DiskIsBusy(const wxString&) { return false; }
}
#endif
