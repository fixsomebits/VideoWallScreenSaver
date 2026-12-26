// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Settings and source list storage (INI file in %APPDATA%), DPAPI, logging, helpers.
#include "common.h"
#include <shlobj.h>
#include <wincrypt.h>
#include <cstdarg>
#include <cstdio>
#include <mutex>

Settings g_settings;
std::vector<Source> g_sources;

static const BuiltinSource s_catalog[] = {
#include "catalog.inc"
};

const BuiltinSource* BuiltinCatalog(int* count)
{
    if (count) *count = (int)(sizeof(s_catalog) / sizeof(s_catalog[0]));
    return s_catalog;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
std::string ToUtf8(const std::wstring& s)
{
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string r(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &r[0], n, nullptr, nullptr);
    return r;
}

std::wstring FromUtf8(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring r(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &r[0], n);
    return r;
}

std::wstring Fmt(const wchar_t* fmt, ...)
{
    wchar_t buf[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 2047, fmt, ap);
    va_end(ap);
    buf[2047] = 0;
    return buf;
}

std::wstring AppDataDir()
{
    wchar_t path[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, path))) {
        std::wstring dir = std::wstring(path) + L"\\" APP_NAME;
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir;
    }
    return L".";
}

static std::wstring IniPath() { return AppDataDir() + L"\\settings.ini"; }

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------
static std::mutex s_logMutex;
static std::wstring s_logPath;

void LogInit()
{
    if (!g_settings.log) return;
    s_logPath = AppDataDir() + L"\\" APP_NAME L".log";
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(s_logPath.c_str(), GetFileExInfoStandard, &fad) && fad.nFileSizeLow > 2 * 1024 * 1024)
        DeleteFileW(s_logPath.c_str());
}

void Log(const wchar_t* fmt, ...)
{
    if (s_logPath.empty()) return;
    wchar_t msg[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(msg, 2047, fmt, ap);
    va_end(ap);
    msg[2047] = 0;
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::string line = ToUtf8(Fmt(L"%04d-%02d-%02d %02d:%02d:%02d.%03d [%5lu] %s\r\n", st.wYear, st.wMonth, st.wDay,
                                  st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, GetCurrentThreadId(), msg));
    std::lock_guard<std::mutex> lock(s_logMutex);
    HANDLE h = CreateFileW(s_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, line.data(), (DWORD)line.size(), &written, nullptr);
    CloseHandle(h);
}

// ---------------------------------------------------------------------------
// DPAPI
// ---------------------------------------------------------------------------
static const wchar_t kEntropy[] = L"VideoWallScreenSaver/credentials";

std::wstring MaskUrl(const std::wstring& url)
{
    size_t sch = url.find(L"://");
    if (sch == std::wstring::npos) return url;
    size_t hostEnd = url.find_first_of(L"/?#", sch + 3);
    size_t at = url.rfind(L'@', hostEnd == std::wstring::npos ? std::wstring::npos : hostEnd);
    if (at == std::wstring::npos || at < sch + 3) return url;
    return url.substr(0, sch + 3) + L"***@" + url.substr(at + 1);
}

static std::wstring Protect(const std::wstring& plain)
{
    if (plain.empty()) return L"";
    DATA_BLOB in{ (DWORD)(plain.size() * sizeof(wchar_t)), (BYTE*)plain.data() };
    DATA_BLOB ent{ (DWORD)sizeof(kEntropy), (BYTE*)kEntropy };
    DATA_BLOB out{};
    if (!CryptProtectData(&in, APP_NAME, &ent, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return L"";
    DWORD len = 0;
    CryptBinaryToStringW(out.pbData, out.cbData, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &len);
    std::wstring b64(len, L'\0');
    CryptBinaryToStringW(out.pbData, out.cbData, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &b64[0], &len);
    b64.resize(len);
    LocalFree(out.pbData);
    return b64;
}

static std::wstring Unprotect(const std::wstring& b64)
{
    if (b64.empty()) return L"";
    DWORD len = 0;
    if (!CryptStringToBinaryW(b64.c_str(), 0, CRYPT_STRING_BASE64, nullptr, &len, nullptr, nullptr)) return L"";
    std::vector<BYTE> bin(len);
    if (!CryptStringToBinaryW(b64.c_str(), 0, CRYPT_STRING_BASE64, bin.data(), &len, nullptr, nullptr)) return L"";
    DATA_BLOB in{ len, bin.data() };
    DATA_BLOB ent{ (DWORD)sizeof(kEntropy), (BYTE*)kEntropy };
    DATA_BLOB out{};
    if (!CryptUnprotectData(&in, nullptr, &ent, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return L"";
    std::wstring r((wchar_t*)out.pbData, out.cbData / sizeof(wchar_t));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return r;
}

// ---------------------------------------------------------------------------
// INI helpers
// ---------------------------------------------------------------------------
static std::wstring IniGet(const wchar_t* sec, const wchar_t* key, const wchar_t* def = L"")
{
    std::wstring buf(4096, L'\0');
    DWORD n = GetPrivateProfileStringW(sec, key, def, &buf[0], (DWORD)buf.size(), IniPath().c_str());
    buf.resize(n);
    return buf;
}

static int IniGetInt(const wchar_t* sec, const wchar_t* key, int def)
{
    return (int)GetPrivateProfileIntW(sec, key, def, IniPath().c_str());
}

static void IniSet(const wchar_t* sec, const wchar_t* key, const std::wstring& val)
{
    WritePrivateProfileStringW(sec, key, val.c_str(), IniPath().c_str());
}

static void IniSetInt(const wchar_t* sec, const wchar_t* key, int val) { IniSet(sec, key, std::to_wstring(val)); }

static void EnsureUnicodeIni()
{
    // The profile API writes UTF-16 only if the file already starts with a UTF-16 BOM.
    std::wstring p = IniPath();
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const BYTE bom[2] = { 0xFF, 0xFE };
    DWORD w;
    WriteFile(h, bom, 2, &w, nullptr);
    CloseHandle(h);
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---------------------------------------------------------------------------
// Load / save
// ---------------------------------------------------------------------------
void LoadConfig()
{
    const wchar_t* S = L"Settings";
    g_settings.layout      = Clamp(IniGetInt(S, L"Layout", 0), 0, LAY_COUNT - 1);
    g_settings.monitors    = Clamp(IniGetInt(S, L"Monitors", 0), 0, 1);
    g_settings.switchSec   = Clamp(IniGetInt(S, L"SwitchSeconds", 30), 5, 86400);
    g_settings.order       = Clamp(IniGetInt(S, L"Order", 0), 0, 1);
    g_settings.captions    = IniGetInt(S, L"Captions", 1) != 0;
    g_settings.clock       = IniGetInt(S, L"Clock", 0) != 0;
    g_settings.crossfade   = IniGetInt(S, L"Crossfade", 1) != 0;
    g_settings.audio       = Clamp(IniGetInt(S, L"Audio", 0), 0, 1);
    g_settings.maxVideoSec = Clamp(IniGetInt(S, L"MaxVideoSeconds", 300), 0, 86400);
    g_settings.randomStart = IniGetInt(S, L"RandomStart", 1) != 0;
    g_settings.cacheMs     = Clamp(IniGetInt(S, L"NetworkCacheMs", 1000), 100, 10000);
    g_settings.language    = Clamp(IniGetInt(S, L"Language", 0), 0, 2);
    g_settings.log         = IniGetInt(S, L"Log", 0) != 0;
    g_settings.vlcPath     = IniGet(S, L"VlcPath");

    g_sources.clear();
    int count = 0;
    const BuiltinSource* cat = BuiltinCatalog(&count);
    for (int i = 0; i < count; ++i) {
        const BuiltinSource& b = cat[i];
        Source s;
        s.id = b.id; s.name = b.name; s.region = b.region; s.theme = b.theme; s.type = b.type;
        s.url = b.url; s.interval = b.interval; s.builtin = true;
        s.operatorName = b.operatorName; s.infoUrl = b.infoUrl;
        s.enabled = IniGetInt(L"Builtin", b.id, b.defaultOn ? 1 : 0) != 0;
        g_sources.push_back(s);
    }

    int n = Clamp(IniGetInt(L"Custom", L"Count", 0), 0, 1000);
    for (int i = 0; i < n; ++i) {
        std::wstring sec = L"Custom" + std::to_wstring(i);
        Source s;
        s.id = L"custom-" + std::to_wstring(i);
        s.name = IniGet(sec.c_str(), L"Name");
        s.url = IniGet(sec.c_str(), L"Url");
        std::wstring enc = IniGet(sec.c_str(), L"UrlProtected");
        if (!enc.empty()) {
            std::wstring u = Unprotect(enc);
            if (!u.empty()) s.url = u;
            else { s.cryptFailed = true; s.encUrl = enc; s.maskedUrl = s.url; }
        }
        if (s.name.empty() || s.url.empty()) continue;
        s.region = R_CUSTOM;
        s.type = (SourceType)Clamp(IniGetInt(sec.c_str(), L"Type", 0), 0, 3);
        s.theme = (Theme)Clamp(IniGetInt(sec.c_str(), L"Theme", T_OTHER), 0, T_COUNT - 1);
        s.interval = Clamp(IniGetInt(sec.c_str(), L"Interval", 300), 10, 86400);
        s.enabled = IniGetInt(sec.c_str(), L"Enabled", 1) != 0;
        s.rtspTcp = IniGetInt(sec.c_str(), L"RtspTcp", 1) != 0;
        s.recursive = IniGetInt(sec.c_str(), L"Recursive", 1) != 0;
        std::wstring eu = IniGet(sec.c_str(), L"User"), ep = IniGet(sec.c_str(), L"Password");
        s.user = Unprotect(eu);
        s.password = Unprotect(ep);
        if ((!eu.empty() && s.user.empty()) || (!ep.empty() && s.password.empty())) s.cryptFailed = true;
        if (s.cryptFailed) {
            s.encUser = eu;
            s.encPass = ep;
            if (s.maskedUrl.empty()) s.maskedUrl = s.url;
        }
        g_sources.push_back(s);
    }
}

void SaveConfig()
{
    EnsureUnicodeIni();
    const wchar_t* S = L"Settings";
    IniSetInt(S, L"Layout", g_settings.layout);
    IniSetInt(S, L"Monitors", g_settings.monitors);
    IniSetInt(S, L"SwitchSeconds", g_settings.switchSec);
    IniSetInt(S, L"Order", g_settings.order);
    IniSetInt(S, L"Captions", g_settings.captions);
    IniSetInt(S, L"Clock", g_settings.clock);
    IniSetInt(S, L"Crossfade", g_settings.crossfade);
    IniSetInt(S, L"Audio", g_settings.audio);
    IniSetInt(S, L"MaxVideoSeconds", g_settings.maxVideoSec);
    IniSetInt(S, L"RandomStart", g_settings.randomStart);
    IniSetInt(S, L"NetworkCacheMs", g_settings.cacheMs);
    IniSetInt(S, L"Language", g_settings.language);
    IniSetInt(S, L"Log", g_settings.log);
    IniSet(S, L"VlcPath", g_settings.vlcPath);

    // Built-in sources: store the enabled state of every entry.
    WritePrivateProfileStringW(L"Builtin", nullptr, nullptr, IniPath().c_str());
    for (const Source& s : g_sources)
        if (s.builtin) IniSetInt(L"Builtin", s.id.c_str(), s.enabled ? 1 : 0);

    // Custom sources: remove old sections, then write all.
    int old = IniGetInt(L"Custom", L"Count", 0);
    for (int i = 0; i < old; ++i)
        WritePrivateProfileStringW((L"Custom" + std::to_wstring(i)).c_str(), nullptr, nullptr, IniPath().c_str());
    int idx = 0;
    for (const Source& s : g_sources) {
        if (s.builtin) continue;
        std::wstring sec = L"Custom" + std::to_wstring(idx++);
        IniSet(sec.c_str(), L"Name", s.name);
        if (s.cryptFailed) {
            // undecryptable credentials: write the stored values back unchanged
            IniSet(sec.c_str(), L"Url", s.maskedUrl.empty() ? s.url : s.maskedUrl);
            if (!s.encUrl.empty()) IniSet(sec.c_str(), L"UrlProtected", s.encUrl);
        } else {
            // A URL with embedded credentials (scheme://user:pass@host/...) is stored encrypted only.
            std::wstring masked = MaskUrl(s.url);
            bool secret = masked != s.url;
            std::wstring enc = secret ? Protect(s.url) : L"";
            if (secret && !enc.empty()) {
                IniSet(sec.c_str(), L"Url", masked);
                IniSet(sec.c_str(), L"UrlProtected", enc);
            } else {
                IniSet(sec.c_str(), L"Url", s.url);
            }
        }
        IniSetInt(sec.c_str(), L"Type", (int)s.type);
        IniSetInt(sec.c_str(), L"Theme", (int)s.theme);
        IniSetInt(sec.c_str(), L"Interval", s.interval);
        IniSetInt(sec.c_str(), L"Enabled", s.enabled);
        IniSetInt(sec.c_str(), L"RtspTcp", s.rtspTcp);
        IniSetInt(sec.c_str(), L"Recursive", s.recursive);
        IniSet(sec.c_str(), L"User", s.cryptFailed ? s.encUser : Protect(s.user));
        IniSet(sec.c_str(), L"Password", s.cryptFailed ? s.encPass : Protect(s.password));
    }
    IniSetInt(L"Custom", L"Count", idx);
}
