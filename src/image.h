// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Downloads a still image over HTTP(S) (WinHTTP) and decodes/scales it (WIC).
#pragma once
#include "common.h"

struct ImageResult {
    bool ok = false;
    bool notModified = false;  // HTTP 304, keep the current image
    HBITMAP bmp = nullptr;     // 32 bpp top-down DIB, already scaled to fit
    int width = 0, height = 0;
    std::wstring etag;
    std::wstring lastModified; // raw header value (for If-Modified-Since)
    bool hasTime = false;
    SYSTEMTIME timeLocal{};    // Last-Modified converted to local time
    std::wstring error;
};

// maxW/maxH: target box, the image is scaled to fit while keeping its aspect ratio.
ImageResult FetchImage(const std::wstring& url, const std::wstring& etag, const std::wstring& lastModified, int maxW, int maxH);
