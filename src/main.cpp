// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Entry point and screen saver command line handling.
//   /s          run the screen saver
//   /c[:hwnd]   settings dialog (no arguments = settings as well)
//   /p <hwnd>   preview in the Windows screen saver settings
//   /w          run in a window (test mode, ESC closes)
#include "common.h"
#include "lang.h"
#include <cwchar>

HINSTANCE g_hInst = nullptr;

static HWND ParseHwnd(const wchar_t* s)
{
    while (*s == L':' || *s == L' ' || *s == L'\t') ++s;
    return (HWND)(UINT_PTR)wcstoull(s, nullptr, 10);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR cmdLine, int)
{
    g_hInst = hInst;
    LoadConfig();
    LangInit(g_settings.language);
    LogInit();
    for (const Source& s : g_sources)
        if (s.cryptFailed)
            Log(L"Credentials of \"%s\" could not be decrypted (other user or PC?) - please enter them again",
                s.name.c_str());

    const wchar_t* p = cmdLine ? cmdLine : L"";
    while (*p == L' ' || *p == L'\t') ++p;
    wchar_t mode = L'c';
    const wchar_t* arg = L"";
    if (*p == L'/' || *p == L'-') {
        mode = (wchar_t)towlower(p[1]);
        arg = p + 2;
    }

    switch (mode) {
    case L's':
        return RunSaver(false);
    case L'w':
        return RunSaver(true);
    case L'p': {
        HWND parent = ParseHwnd(arg);
        if (!parent || !IsWindow(parent)) return 0;
        return RunPreview(parent);
    }
    case L'c':
    default: {
        HWND owner = ParseHwnd(arg);
        if (owner && !IsWindow(owner)) owner = nullptr;
        return RunConfig(owner);
    }
    }
}
