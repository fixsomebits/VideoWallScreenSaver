// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
#include "vlc.h"
#include <shlobj.h>

VlcApi g_vlc = {};
VlcInfo g_vlcInfo;
libvlc_instance_t* g_vlcInstance = nullptr;

#if defined(_M_ARM64) || defined(__aarch64__)
static const WORD kMachine = IMAGE_FILE_MACHINE_ARM64;
#elif defined(_WIN64)
static const WORD kMachine = IMAGE_FILE_MACHINE_AMD64;
#else
static const WORD kMachine = IMAGE_FILE_MACHINE_I386;
#endif

static const wchar_t* MachineName(WORD m)
{
    switch (m) {
    case IMAGE_FILE_MACHINE_I386:  return L"32-Bit";
    case IMAGE_FILE_MACHINE_AMD64: return L"64-Bit";
    case 0xAA64:                   return L"ARM64";
    default:                       return L"?";
    }
}

const wchar_t* ProcessArchName() { return MachineName(kMachine); }

// Reads the machine type from the PE header of a DLL. Returns 0 on error.
static WORD PeMachine(const std::wstring& file)
{
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 0;
    WORD machine = 0;
    IMAGE_DOS_HEADER dos{};
    DWORD rd = 0;
    if (ReadFile(h, &dos, sizeof(dos), &rd, nullptr) && rd == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE) {
        SetFilePointer(h, dos.e_lfanew, nullptr, FILE_BEGIN);
        DWORD sig = 0;
        IMAGE_FILE_HEADER fh{};
        if (ReadFile(h, &sig, 4, &rd, nullptr) && sig == IMAGE_NT_SIGNATURE && ReadFile(h, &fh, sizeof(fh), &rd, nullptr))
            machine = fh.Machine;
    }
    CloseHandle(h);
    return machine;
}

static std::wstring TrimSlash(std::wstring p)
{
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/' || p.back() == L' ')) p.pop_back();
    if (p.size() >= 2 && p.front() == L'"' && p.back() == L'"') p = p.substr(1, p.size() - 2);
    return p;
}

static std::wstring RegString(HKEY root, const wchar_t* sub, const wchar_t* value, REGSAM view)
{
    HKEY k;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ | view, &k) != ERROR_SUCCESS) return L"";
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD size = sizeof(buf) - sizeof(wchar_t), type = 0;
    std::wstring r;
    if (RegQueryValueExW(k, value, nullptr, &type, (BYTE*)buf, &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
        r = buf;
    RegCloseKey(k);
    if (!r.empty() && type == REG_EXPAND_SZ) {
        wchar_t ex[MAX_PATH * 2];
        if (ExpandEnvironmentStringsW(r.c_str(), ex, MAX_PATH * 2)) r = ex;
    }
    return r;
}

static std::wstring EnvPath(const wchar_t* var, const wchar_t* tail)
{
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(var, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    return std::wstring(buf) + tail;
}

VlcInfo VlcFind(const std::wstring& manualPath)
{
    VlcInfo info;
    std::vector<std::wstring> cands;
    if (!TrimSlash(manualPath).empty()) cands.push_back(TrimSlash(manualPath));

    // Registry of the VLC installer (both registry views, so that a mismatch can be reported).
    const REGSAM views[2] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
    for (REGSAM v : views) {
        for (HKEY root : { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER }) {
            std::wstring d = RegString(root, L"SOFTWARE\\VideoLAN\\VLC", L"InstallDir", v);
            if (d.empty()) {
                std::wstring exe = RegString(root, L"SOFTWARE\\VideoLAN\\VLC", nullptr, v);
                size_t p = exe.find_last_of(L"\\/");
                if (p != std::wstring::npos) d = exe.substr(0, p);
            }
            if (!d.empty()) cands.push_back(TrimSlash(d));
        }
    }
    // Default folders.
    cands.push_back(EnvPath(L"ProgramFiles", L"\\VideoLAN\\VLC"));
    cands.push_back(EnvPath(L"ProgramW6432", L"\\VideoLAN\\VLC"));
    cands.push_back(EnvPath(L"ProgramFiles(x86)", L"\\VideoLAN\\VLC"));
    cands.push_back(EnvPath(L"LOCALAPPDATA", L"\\Programs\\VideoLAN\\VLC"));
    // Portable copy next to the screen saver.
    wchar_t self[MAX_PATH];
    if (GetModuleFileNameW(nullptr, self, MAX_PATH)) {
        std::wstring d = self;
        size_t p = d.find_last_of(L'\\');
        if (p != std::wstring::npos) {
            d.resize(p);
            cands.push_back(d + L"\\VLC");
        }
    }

    for (const std::wstring& d : cands) {
        if (d.empty()) continue;
        std::wstring dll = d + L"\\libvlc.dll";
        if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        WORD m = PeMachine(dll);
        if (m == kMachine) {
            info.found = true;
            info.dir = d;
            return info;
        }
        if (info.wrongArchDir.empty()) {
            info.wrongArchDir = d;
            info.wrongArch = MachineName(m);
        }
    }
    return info;
}

template <typename T> static bool Bind(HMODULE m, T& fn, const char* name)
{
    fn = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(m, name)));
    return fn != nullptr;
}

bool VlcLoad(const std::wstring& manualPath)
{
    g_vlcInfo = VlcFind(manualPath);
    if (!g_vlcInfo.found) {
        Log(L"VLC not found (wrong arch dir: '%s')", g_vlcInfo.wrongArchDir.c_str());
        return false;
    }
    const std::wstring& dir = g_vlcInfo.dir;
    SetDllDirectoryW(dir.c_str());
    SetEnvironmentVariableW(L"VLC_PLUGIN_PATH", (dir + L"\\plugins").c_str());
    HMODULE core = LoadLibraryExW((dir + L"\\libvlccore.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    HMODULE m = LoadLibraryExW((dir + L"\\libvlc.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m || !core) {
        g_vlcInfo.error = Fmt(L"LoadLibrary error %lu", GetLastError());
        Log(L"VLC load failed: %s", g_vlcInfo.error.c_str());
        return false;
    }
    bool ok = true;
    ok &= Bind(m, g_vlc.libvlc_new, "libvlc_new");
    ok &= Bind(m, g_vlc.libvlc_release, "libvlc_release");
    ok &= Bind(m, g_vlc.libvlc_get_version, "libvlc_get_version");
    ok &= Bind(m, g_vlc.libvlc_media_new_location, "libvlc_media_new_location");
    ok &= Bind(m, g_vlc.libvlc_media_new_path, "libvlc_media_new_path");
    ok &= Bind(m, g_vlc.libvlc_media_add_option, "libvlc_media_add_option");
    ok &= Bind(m, g_vlc.libvlc_media_release, "libvlc_media_release");
    ok &= Bind(m, g_vlc.libvlc_media_player_new, "libvlc_media_player_new");
    ok &= Bind(m, g_vlc.libvlc_media_player_set_media, "libvlc_media_player_set_media");
    ok &= Bind(m, g_vlc.libvlc_media_player_set_hwnd, "libvlc_media_player_set_hwnd");
    ok &= Bind(m, g_vlc.libvlc_media_player_play, "libvlc_media_player_play");
    ok &= Bind(m, g_vlc.libvlc_media_player_stop, "libvlc_media_player_stop");
    ok &= Bind(m, g_vlc.libvlc_media_player_release, "libvlc_media_player_release");
    ok &= Bind(m, g_vlc.libvlc_media_player_get_state, "libvlc_media_player_get_state");
    ok &= Bind(m, g_vlc.libvlc_media_player_get_time, "libvlc_media_player_get_time");
    ok &= Bind(m, g_vlc.libvlc_media_player_get_length, "libvlc_media_player_get_length");
    ok &= Bind(m, g_vlc.libvlc_media_player_set_position, "libvlc_media_player_set_position");
    ok &= Bind(m, g_vlc.libvlc_audio_set_mute, "libvlc_audio_set_mute");
    Bind(m, g_vlc.libvlc_video_get_size, "libvlc_video_get_size");   // optional
    ok &= Bind(m, g_vlc.libvlc_video_set_mouse_input, "libvlc_video_set_mouse_input");
    ok &= Bind(m, g_vlc.libvlc_video_set_key_input, "libvlc_video_set_key_input");
    if (!ok) {
        g_vlcInfo.error = L"libvlc.dll: missing functions (VLC 3.x required)";
        Log(L"%s", g_vlcInfo.error.c_str());
        return false;
    }
    g_vlcInfo.version = FromUtf8(g_vlc.libvlc_get_version ? g_vlc.libvlc_get_version() : "");

    // Options supported by VLC 3.x. VLC must not prevent the monitor from switching off.
    const char* args[] = { "--quiet", "--no-video-title-show", "--no-disable-screensaver", "--no-stats",
                           "--no-snapshot-preview", "--no-osd" };
    g_vlcInstance = g_vlc.libvlc_new((int)(sizeof(args) / sizeof(args[0])), args);
    if (!g_vlcInstance) {
        // never retry without --no-disable-screensaver: VLC would then keep the display on
        Log(L"libvlc_new with options failed, retrying with the essential option only");
        const char* minimal[] = { "--no-disable-screensaver" };
        g_vlcInstance = g_vlc.libvlc_new(1, minimal);
    }
    if (!g_vlcInstance) {
        g_vlcInfo.error = L"libvlc_new failed";
        Log(L"%s", g_vlcInfo.error.c_str());
        return false;
    }
    g_vlcInfo.loaded = true;
    Log(L"VLC %s loaded from %s", g_vlcInfo.version.c_str(), dir.c_str());
    return true;
}
