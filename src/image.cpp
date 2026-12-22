// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
#include "image.h"
#include <winhttp.h>
#include <wincodec.h>
#include <mutex>

static HINTERNET s_session = nullptr;
static std::once_flag s_sessionOnce;

static HINTERNET Session()
{
    std::call_once(s_sessionOnce, [] {
        const wchar_t* ua = APP_NAME L"/" APP_VERSION L" (Windows screen saver)";
        // WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY (4) needs Windows 8.1, fall back to the default proxy.
        s_session = WinHttpOpen(ua, 4, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!s_session)
            s_session = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (s_session) {
            WinHttpSetTimeouts(s_session, 10000, 10000, 15000, 20000);
            DWORD protocols = 0x00000800 /*TLS1.2*/ | 0x00002000 /*TLS1.3*/;
            if (!WinHttpSetOption(s_session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
                protocols = 0x00000800;
                WinHttpSetOption(s_session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
            }
        }
    });
    return s_session;
}

static std::wstring QueryHeader(HINTERNET req, DWORD info)
{
    DWORD size = 0;
    WinHttpQueryHeaders(req, info, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &size, WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size == 0) return L"";
    std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
    if (!WinHttpQueryHeaders(req, info, WINHTTP_HEADER_NAME_BY_INDEX, &buf[0], &size, WINHTTP_NO_HEADER_INDEX)) return L"";
    buf.resize(size / sizeof(wchar_t));
    return buf;
}

static bool Download(const std::wstring& url, const std::wstring& etag, const std::wstring& lastMod,
                     std::vector<BYTE>& data, ImageResult& r)
{
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[4096] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;  uc.dwUrlPathLength = 4095;
    wchar_t extra[4096] = {};
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 4095;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { r.error = L"invalid URL"; return false; }
    std::wstring object = std::wstring(path) + extra;
    if (object.empty()) object = L"/";

    HINTERNET ses = Session();
    if (!ses) { r.error = L"WinHttpOpen failed"; return false; }
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    if (!con) { r.error = Fmt(L"connect error %lu", GetLastError()); return false; }
    DWORD flags = WINHTTP_FLAG_REFRESH | (uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    HINTERNET req = WinHttpOpenRequest(con, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    bool ok = false;
    if (req) {
        std::wstring headers = L"Accept: image/*\r\n";
        if (!etag.empty()) headers += L"If-None-Match: " + etag + L"\r\n";
        if (!lastMod.empty()) headers += L"If-Modified-Since: " + lastMod + L"\r\n";
        if (WinHttpSendRequest(req, headers.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(req, nullptr)) {
            DWORD status = 0, sz = sizeof(status);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &sz, WINHTTP_NO_HEADER_INDEX);
            r.etag = QueryHeader(req, WINHTTP_QUERY_ETAG);
            r.lastModified = QueryHeader(req, WINHTTP_QUERY_LAST_MODIFIED);
            SYSTEMTIME st{};
            sz = sizeof(st);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LAST_MODIFIED | WINHTTP_QUERY_FLAG_SYSTEMTIME, WINHTTP_HEADER_NAME_BY_INDEX,
                                    &st, &sz, WINHTTP_NO_HEADER_INDEX)) {
                r.hasTime = SystemTimeToTzSpecificLocalTime(nullptr, &st, &r.timeLocal) != FALSE;
            }
            if (status == 304) {
                r.notModified = true;
                ok = true;
            } else if (status == 200) {
                const size_t kMax = 40u * 1024u * 1024u;
                for (;;) {
                    DWORD avail = 0;
                    if (!WinHttpQueryDataAvailable(req, &avail)) { r.error = L"read error"; break; }
                    if (avail == 0) { ok = !data.empty(); if (!ok) r.error = L"empty response"; break; }
                    size_t old = data.size();
                    if (old + avail > kMax) { r.error = L"image too large"; break; }
                    data.resize(old + avail);
                    DWORD got = 0;
                    if (!WinHttpReadData(req, data.data() + old, avail, &got)) { r.error = L"read error"; break; }
                    data.resize(old + got);
                }
            } else {
                r.error = Fmt(L"HTTP %lu", status);
            }
        } else {
            r.error = Fmt(L"request error %lu", GetLastError());
        }
        WinHttpCloseHandle(req);
    } else {
        r.error = Fmt(L"open request error %lu", GetLastError());
    }
    WinHttpCloseHandle(con);
    return ok;
}

static bool Decode(const std::vector<BYTE>& data, int maxW, int maxH, ImageResult& r)
{
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    IWICImagingFactory* fac = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    IWICFormatConverter* conv = nullptr;
    do {
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) { r.error = L"WIC unavailable"; break; }
        if (FAILED(fac->CreateStream(&stream))) break;
        if (FAILED(stream->InitializeFromMemory((BYTE*)data.data(), (DWORD)data.size()))) break;
        if (FAILED(fac->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &dec))) { r.error = L"not an image"; break; }
        if (FAILED(dec->GetFrame(0, &frame))) break;
        UINT w = 0, h = 0;
        frame->GetSize(&w, &h);
        if (w == 0 || h == 0) break;
        if (maxW < 16) maxW = 16;
        if (maxH < 16) maxH = 16;
        double sc = (double)maxW / w;
        if (h * sc > maxH) sc = (double)maxH / h;
        UINT tw = (UINT)(w * sc + 0.5), th = (UINT)(h * sc + 0.5);
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
        IWICBitmapSource* src = frame;
        if (tw != w || th != h) {
            if (FAILED(fac->CreateBitmapScaler(&scaler))) break;
            if (FAILED(scaler->Initialize(frame, tw, th, WICBitmapInterpolationModeFant))) break;
            src = scaler;
        }
        if (FAILED(fac->CreateFormatConverter(&conv))) break;
        if (FAILED(conv->Initialize(src, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) break;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = (LONG)tw;
        bi.bmiHeader.biHeight = -(LONG)th;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bmp) { r.error = L"out of memory"; break; }
        if (FAILED(conv->CopyPixels(nullptr, tw * 4, tw * 4 * th, (BYTE*)bits))) { DeleteObject(bmp); break; }
        r.bmp = bmp;
        r.width = (int)tw;
        r.height = (int)th;
        ok = true;
    } while (false);
    if (conv) conv->Release();
    if (scaler) scaler->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (stream) stream->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(hrInit)) CoUninitialize();
    if (!ok && r.error.empty()) r.error = L"decode error";
    return ok;
}

ImageResult FetchImage(const std::wstring& url, const std::wstring& etag, const std::wstring& lastModified, int maxW, int maxH)
{
    ImageResult r;
    std::vector<BYTE> data;
    if (!Download(url, etag, lastModified, data, r)) return r;
    if (r.notModified) { r.ok = true; return r; }
    r.ok = Decode(data, maxW, maxH, r);
    return r;
}
