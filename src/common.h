// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Shared declarations.
#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>

#define APP_NAME     L"VideoWallScreenSaver"              // file, folder and data names
#define APP_DISPLAY  L"FixSomeBits VideoWallScreenSaver"  // shown by Windows and in dialogs
#define APP_VERSION  L"1.5.5"
#define APP_URL      L"https://github.com/fixsomebits/VideoWallScreenSaver"
#define APP_URL_SHORT L"github.com/fixsomebits/VideoWallScreenSaver"
#define VLC_URL      L"https://www.videolan.org/vlc/"

// ---------------------------------------------------------------------------
// Sources
// ---------------------------------------------------------------------------
enum Region { R_LOCAL, R_DE, R_ALPS, R_NORTH, R_NAM, R_VOLC, R_SAM, R_ASIA, R_ANT, R_SPACE, R_CUSTOM, R_COUNT };
enum Theme  { T_TOWN, T_MOUNT, T_SEA, T_NATURE, T_VOLC, T_ROAD, T_SPACE, T_POLAR, T_OTHER, T_COUNT };
enum class SourceType { Image = 0, Stream = 1, Rtsp = 2, Local = 3 };

struct BuiltinSource {
    const wchar_t* id;
    const wchar_t* name;
    Region region;
    Theme theme;
    SourceType type;
    const wchar_t* url;
    int interval;          // refresh interval for images (seconds)
    bool defaultOn;
    const wchar_t* operatorName;
    const wchar_t* infoUrl;
};

struct Source {
    std::wstring id;
    std::wstring name;
    Region region = R_CUSTOM;
    Theme theme = T_OTHER;
    SourceType type = SourceType::Image;
    std::wstring url;      // URL or local path
    int interval = 300;    // seconds (images)
    bool enabled = true;
    bool builtin = false;
    std::wstring user;     // RTSP
    std::wstring password; // RTSP, plain text in memory only (DPAPI on disk)
    // stored credentials that could not be decrypted (other PC / reset password): kept as they are
    // on save, so that they are not overwritten with the masked or empty values
    bool cryptFailed = false;
    std::wstring encUrl, encUser, encPass, maskedUrl;
    bool rtspTcp = true;
    bool recursive = true; // local folder
    std::wstring operatorName;
    std::wstring infoUrl;
};

inline bool NeedsVlc(SourceType t) { return t != SourceType::Image; }

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
// Tile layouts. The IDs are stored in settings.ini and must not change.
enum LayoutId {
    LAY_AUTO = 0, LAY_1 = 1, LAY_2X2 = 2, LAY_3X3 = 3, LAY_2H = 4, LAY_4X4 = 5,
    LAY_1P5 = 6, LAY_1P7 = 7, LAY_1P3 = 8, LAY_1P4 = 9, LAY_2P3 = 10, LAY_COUNT = 11
};
struct LayoutCell { int x, y, w, h; };          // in grid units
struct LayoutDef { int cols = 1, rows = 1; std::vector<LayoutCell> cells; };
LayoutDef GetLayout(int id);                    // cell 0 is the large (first) tile

struct Settings {
    int layout = 0;        // LayoutId
    int monitors = 0;      // 0 = all monitors, 1 = primary only
    int switchSec = 30;    // seconds per source
    int order = 0;         // 0 = random, 1 = sequential
    bool captions = true;
    bool clock = false;
    bool crossfade = true; // fade still images into each other
    int audio = 0;         // 0 = mute, 1 = audio of first video tile
    int maxVideoSec = 300; // 0 = play local videos completely
    bool randomStart = true;
    int cacheMs = 1000;
    int language = 0;      // 0 = auto, 1 = German, 2 = English
    bool log = false;
    std::wstring vlcPath;  // empty = search automatically
};

// config.cpp
extern Settings g_settings;
extern std::vector<Source> g_sources;
std::wstring AppDataDir();
void LoadConfig();
void SaveConfig();
std::wstring MaskUrl(const std::wstring& url);   // hides user:password@ in any URL
const BuiltinSource* BuiltinCatalog(int* count);

// log.cpp
void LogInit();
void Log(const wchar_t* fmt, ...);

// util
std::string  ToUtf8(const std::wstring& s);
std::wstring FromUtf8(const std::string& s);
std::wstring Fmt(const wchar_t* fmt, ...);

// saver.cpp
int RunSaver(bool windowed);
int RunPreview(HWND parent);
void ShowSourcePreview(HWND owner, const Source& src);

// dialogs.cpp
int RunConfig(HWND owner);

extern HINSTANCE g_hInst;
