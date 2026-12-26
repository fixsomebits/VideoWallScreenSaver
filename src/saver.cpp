// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Screen saver runtime: monitor windows, tiles, rotation, image refresh and VLC playback.
#include "common.h"
#include "lang.h"
#include "vlc.h"
#include "image.h"
#include <thread>
#include <memory>
#include <mutex>
#include <deque>
#include <condition_variable>
#include <atomic>
#include <random>
#include <algorithm>
#include <cmath>

#define WM_APP_IMAGE       (WM_APP + 1)  // tile: wParam = serial, lParam = ImageResult*
#define WM_APP_DESTROYWND  (WM_APP + 2)  // main: wParam = HWND to destroy
#define WM_APP_SCANDONE    (WM_APP + 3)  // main: lParam = ScanResult*

static const wchar_t kMonitorClass[] = L"FSBVW_Monitor";
static const wchar_t kTileClass[]    = L"FSBVW_Tile";
static const wchar_t kVideoClass[]   = L"FSBVW_Video";
static const wchar_t kPreviewClass[] = L"FSBVW_Preview";
static const wchar_t kNoticeClass[]  = L"FSBVW_Notice";

// ---------------------------------------------------------------------------
// Runtime state
// ---------------------------------------------------------------------------
struct RtSource {
    Source* src = nullptr;
    DWORD retryAfter = 0;       // GetTickCount() until which the source is skipped after an error
    int failures = 0;           // consecutive failures (back-off 30 s, 60 s, 120 s, 240 s, max. 5 min)
    bool ready = true;          // local folders: false until scanned
    std::vector<std::wstring> files;
    size_t fileIdx = 0;
};

struct Tile {
    HWND hwnd = nullptr;
    // copy of 'serial' that download threads can read: an outdated request is skipped before it starts
    std::shared_ptr<std::atomic<UINT>> liveSerial = std::make_shared<std::atomic<UINT>>(0u);
    int index = 0;              // global tile index (0 = first tile of the first monitor)
    int rs = -1;                // index into g_rs
    DWORD shownAt = 0, switchAt = 0, retryPickAt = 0;
    // image
    HBITMAP bmp = nullptr;
    int bw = 0, bh = 0;
    std::wstring etag, lastMod;
    bool hasTime = false;
    SYSTEMTIME imgTime{};
    DWORD nextFetch = 0;
    bool fetching = false;
    UINT serial = 0;
    int failCount = 0;
    // video
    libvlc_media_player_t* mp = nullptr;
    HWND video = nullptr;
    DWORD openAt = 0, playStart = 0, lastProgress = 0;
    int64_t lastTime = -1;
    bool positioned = false;
    bool videoShown = false;    // the video window is shown once the stream really plays
    int retries = 0;
    DWORD restartAt = 0;
    std::wstring fileName;
    // display
    StrId status = S__COUNT;    // S__COUNT = no status text
    bool noMore = false;
    std::wstring failedName;    // shown while no source is available after a failure
    // transition: the previous content stays until the next content is ready - a still image
    // (faded out afterwards) or a playing video (hidden as soon as the new content is visible)
    HBITMAP fromBmp = nullptr;
    libvlc_media_player_t* oldMp = nullptr;
    HWND oldVideo = nullptr;
    DWORD holdUntil = 0;        // safety limit for holding the previous content
    int fbw = 0, fbh = 0;
    DWORD fadeStart = 0;        // 0 = holding (new content not ready yet), else fading
    std::wstring holdName;      // caption of the held image
    bool holdHasTime = false;
    SYSTEMTIME holdTime{};
};

static const DWORD kFadeMs = 800;
static const UINT_PTR kFadeTimer = 2;

struct Monitor {
    HWND hwnd = nullptr;
    RECT rc{};
    std::vector<Tile*> tiles;
};

struct ScanResult { int rs; std::vector<std::wstring> files; };

static std::vector<RtSource> g_rs;
static std::vector<Monitor> g_monitors;
static std::vector<Tile*> g_tiles;
static HWND g_mainHwnd = nullptr;
static HWND g_notice = nullptr;
static DWORD g_noticeUntil = 0;
static bool g_saverMode = false;     // real screen saver (exit on input)
static bool g_quitting = false;
static int g_captionH = 26;
static HFONT g_fontCaption = nullptr, g_fontBig = nullptr;
static std::vector<int> g_deck;
static size_t g_deckPos = 0;
static std::mt19937 g_rng((unsigned)GetTickCount() ^ (unsigned)GetCurrentProcessId());
static HANDLE g_fetchSem = nullptr;
static POINT g_startCursor{};
static DWORD g_startTick = 0;
static HHOOK g_hookMouse = nullptr, g_hookKbd = nullptr;
static bool g_switching = true;      // rotate sources (more sources than tiles)
static bool g_displayOff = false;    // display switched off by the power plan: streams paused
static HPOWERNOTIFY g_powerNotify = nullptr;
// GUID_CONSOLE_DISPLAY_STATE (defined here to avoid depending on the import library)
static const GUID kGuidConsoleDisplayState =
    { 0x6fe69556, 0x704a, 0x47a0, { 0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47 } };

// ---------------------------------------------------------------------------
// VLC player reaper: libvlc_media_player_stop() may block, so it never runs on the UI thread.
// ---------------------------------------------------------------------------
struct ReapItem { libvlc_media_player_t* mp; HWND wnd; HWND notify; };
static std::mutex g_reapMutex;
static std::condition_variable g_reapCv;
static std::deque<ReapItem> g_reapQueue;
static std::atomic<int> g_reapBusy{ 0 };
static bool g_reaperStarted = false;

static void ReaperThread()
{
    for (;;) {
        ReapItem it;
        {
            std::unique_lock<std::mutex> lk(g_reapMutex);
            g_reapCv.wait(lk, [] { return !g_reapQueue.empty(); });
            it = g_reapQueue.front();
            g_reapQueue.pop_front();
            ++g_reapBusy;
        }
        if (it.mp) {
            g_vlc.libvlc_media_player_stop(it.mp);
            g_vlc.libvlc_media_player_release(it.mp);
        }
        if (it.wnd && !PostMessageW(it.notify, WM_APP_DESTROYWND, (WPARAM)it.wnd, 0)) {
            // owner window already gone - nothing more to do
        }
        --g_reapBusy;
    }
}

static void Reap(libvlc_media_player_t* mp, HWND wnd)
{
    if (!g_reaperStarted) {
        // several threads: one slow stop (e.g. RTSP teardown to a dead camera) must not hold up the others
        for (int i = 0; i < 3; ++i) std::thread(ReaperThread).detach();
        g_reaperStarted = true;
    }
    std::lock_guard<std::mutex> lk(g_reapMutex);
    g_reapQueue.push_back({ mp, wnd, g_mainHwnd });
    g_reapCv.notify_one();
}

static bool ReaperIdle()
{
    std::lock_guard<std::mutex> lk(g_reapMutex);
    return g_reapQueue.empty() && g_reapBusy == 0;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static void QuitSaver()
{
    if (g_quitting) return;
    g_quitting = true;
    for (Monitor& m : g_monitors)
        if (m.hwnd) ShowWindow(m.hwnd, SW_HIDE);
    Log(L"Exit");
    // Terminate immediately: stopping network streams can take seconds.
    TerminateProcess(GetCurrentProcess(), 0);
}

static RECT ContentRect(Tile* t)
{
    RECT rc;
    GetClientRect(t->hwnd, &rc);
    if (g_settings.captions) rc.bottom -= g_captionH;
    if (rc.bottom < rc.top) rc.bottom = rc.top;
    return rc;
}

static bool SourceUsable(int idx, DWORD now)
{
    if (idx < 0 || idx >= (int)g_rs.size()) return false;
    const RtSource& r = g_rs[idx];
    if (NeedsVlc(r.src->type) && !g_vlcInfo.loaded) return false;
    if (!r.ready) return false;
    if (r.src->type == SourceType::Local && r.files.empty()) return false;
    if (r.retryAfter && (int)(r.retryAfter - now) > 0) return false;
    return true;
}

static int UsableCount()
{
    DWORD now = GetTickCount();
    int n = 0;
    for (int i = 0; i < (int)g_rs.size(); ++i) {
        const RtSource& r = g_rs[i];
        if (NeedsVlc(r.src->type) && !g_vlcInfo.loaded) continue;
        if (r.src->type == SourceType::Local && r.ready && r.files.empty()) continue;
        (void)now;
        ++n;
    }
    return n;
}

static bool ShownElsewhere(int idx, Tile* self)
{
    for (Tile* t : g_tiles)
        if (t != self && t->rs == idx) return true;
    return false;
}

static int PickNext(Tile* tile)
{
    DWORD now = GetTickCount();
    int n = (int)g_rs.size();
    if (n == 0) return -1;
    for (int attempt = 0; attempt < 2 * n + 2; ++attempt) {
        if (g_deckPos >= g_deck.size()) {
            g_deck.clear();
            for (int i = 0; i < n; ++i) g_deck.push_back(i);
            if (g_settings.order == 0) std::shuffle(g_deck.begin(), g_deck.end(), g_rng);
            g_deckPos = 0;
        }
        int idx = g_deck[g_deckPos++];
        if (idx == tile->rs && n > 1) continue;
        if (!SourceUsable(idx, now) || ShownElsewhere(idx, tile)) continue;
        return idx;
    }
    if (SourceUsable(tile->rs, now)) return tile->rs;
    return -1;
}

static void SetStatus(Tile* t, StrId s)
{
    if (t->status != s) {
        t->status = s;
        InvalidateRect(t->hwnd, nullptr, FALSE);
    }
}

// ---------------------------------------------------------------------------
// Transitions between still images
// ---------------------------------------------------------------------------
static void DropOldVideo(Tile* t)
{
    if (t->oldVideo) ShowWindow(t->oldVideo, SW_HIDE);
    if ((t->oldMp || t->oldVideo) && !g_quitting) Reap(t->oldMp, t->oldVideo);
    t->oldMp = nullptr;
    t->oldVideo = nullptr;
}

static void DropFrom(Tile* t)
{
    if (t->fromBmp) { DeleteObject(t->fromBmp); t->fromBmp = nullptr; }
    t->fbw = t->fbh = 0;
    if (t->fadeStart && t->hwnd) KillTimer(t->hwnd, kFadeTimer);
    t->fadeStart = 0;
}

// Ends any transition at once.
static void EndHold(Tile* t)
{
    DropOldVideo(t);
    DropFrom(t);
    t->holdName.clear();
    t->holdHasTime = false;
    t->holdUntil = 0;
}

// Keeps the current content (with its caption) on screen while the next content loads.
static void HoldCurrent(Tile* t)
{
    if (g_quitting || t->rs < 0) return;
    bool image = t->bmp != nullptr;
    bool video = t->mp && t->video && t->videoShown;
    if (!image && !video) return;   // nothing visible - keep a hold that may already exist
    EndHold(t);
    const Source* s = g_rs[t->rs].src;
    t->holdName = s->name;
    if (image) {
        t->fromBmp = t->bmp;
        t->fbw = t->bw;
        t->fbh = t->bh;
        t->holdHasTime = t->hasTime;
        t->holdTime = t->imgTime;
        t->bmp = nullptr;
        t->bw = t->bh = 0;
    } else {
        if (!t->fileName.empty()) t->holdName += L" – " + t->fileName;
        t->oldMp = t->mp;
        t->oldVideo = t->video;
        t->mp = nullptr;
        t->video = nullptr;
        t->videoShown = false;
    }
    t->holdUntil = GetTickCount() + 20000;
    if (t->holdUntil == 0) t->holdUntil = 1;
}

// The new content is visible: fade from a held image to a new image, otherwise switch at once.
static void ContentReady(Tile* t, bool newIsImage)
{
    DropOldVideo(t);
    t->holdUntil = 0;
    t->holdName.clear();
    t->holdHasTime = false;
    if (!t->fromBmp) return;
    if (!newIsImage || !g_settings.crossfade || g_quitting || !t->hwnd) { DropFrom(t); return; }
    t->fadeStart = GetTickCount();
    if (t->fadeStart == 0) t->fadeStart = 1;
    SetTimer(t->hwnd, kFadeTimer, 30, nullptr);
}

static void FadeTimer(Tile* t)
{
    if (!t->fadeStart || GetTickCount() - t->fadeStart >= kFadeMs) DropFrom(t);
    InvalidateRect(t->hwnd, nullptr, FALSE);
}

// ---------------------------------------------------------------------------
// Tile content
// ---------------------------------------------------------------------------
static void ReleaseContent(Tile* t)
{
    ++t->serial;               // invalidates pending image downloads
    t->liveSerial->store(t->serial);
    t->fetching = false;
    if (t->bmp) { DeleteObject(t->bmp); t->bmp = nullptr; }
    t->bw = t->bh = 0;
    t->etag.clear(); t->lastMod.clear(); t->hasTime = false;
    t->failCount = 0;
    if (t->mp || t->video) {
        if (t->video) ShowWindow(t->video, SW_HIDE);
        if (g_quitting) { t->mp = nullptr; t->video = nullptr; }
        else Reap(t->mp, t->video);
        t->mp = nullptr;
        t->video = nullptr;
    }
    t->fileName.clear();
    t->videoShown = false;
    t->retries = 0;
    t->restartAt = 0;
    t->status = S__COUNT;
}

static void FailSource(Tile* t, const wchar_t* why);
static void AssignNext(Tile* t);

static void StartFetch(Tile* t)
{
    RtSource& r = g_rs[t->rs];
    RECT rc = ContentRect(t);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    std::wstring url = r.src->url, etag = t->bmp ? t->etag : L"", lm = t->bmp ? t->lastMod : L"";
    UINT serial = t->serial;
    HWND hwnd = t->hwnd;
    std::shared_ptr<std::atomic<UINT>> live = t->liveSerial;
    t->fetching = true;
    if (!t->bmp && !t->fromBmp) SetStatus(t, S_LOADING);
    Log(L"Fetch %s", MaskUrl(url).c_str());
    std::thread([url, etag, lm, w, h, serial, hwnd, live] {
        WaitForSingleObject(g_fetchSem, INFINITE);
        if (live->load() != serial) {          // tile moved on while waiting for a free slot
            ReleaseSemaphore(g_fetchSem, 1, nullptr);
            return;
        }
        ImageResult* res = new ImageResult(FetchImage(url, etag, lm, w, h));
        ReleaseSemaphore(g_fetchSem, 1, nullptr);
        if (!PostMessageW(hwnd, WM_APP_IMAGE, serial, (LPARAM)res)) {
            if (res->bmp) DeleteObject(res->bmp);
            delete res;
        }
    }).detach();
}

static void OnImage(Tile* t, UINT serial, ImageResult* res)
{
    if (serial != t->serial || t->rs < 0) {
        if (res->bmp) DeleteObject(res->bmp);
        delete res;
        return;
    }
    t->fetching = false;
    RtSource& r = g_rs[t->rs];
    DWORD now = GetTickCount();
    if (res->ok) {
        t->failCount = 0;
        r.failures = 0;
        if (!res->notModified && res->bmp) {
            if (t->bmp) {
                if (g_settings.crossfade) HoldCurrent(t);   // refresh of the same source: fade
                else DeleteObject(t->bmp);
                t->bmp = nullptr;
            }
            t->bmp = res->bmp;
            res->bmp = nullptr;
            t->bw = res->width;
            t->bh = res->height;
        }
        if (!res->etag.empty()) t->etag = res->etag;
        if (!res->lastModified.empty()) t->lastMod = res->lastModified;
        if (res->hasTime) { t->hasTime = true; t->imgTime = res->timeLocal; }
        int iv = std::max(10, r.src->interval);
        t->nextFetch = now + (DWORD)iv * 1000;
        t->status = S__COUNT;
        if (t->bmp && (t->fromBmp || t->oldMp)) ContentReady(t, true);
        InvalidateRect(t->hwnd, nullptr, FALSE);
    } else {
        Log(L"Image error %s: %s", MaskUrl(r.src->url).c_str(), res->error.c_str());
        ++t->failCount;
        if (!t->bmp) {
            if (t->failCount >= 2) { delete res; FailSource(t, L"image"); return; }
            t->nextFetch = now + 5000;
            SetStatus(t, S_UNREACHABLE);
        } else {
            // keep showing the last image, retry later
            t->nextFetch = now + (DWORD)std::min(60, std::max(10, r.src->interval)) * 1000;
        }
    }
    if (res->bmp) DeleteObject(res->bmp);
    delete res;
}

static std::wstring FileNameOnly(const std::wstring& p)
{
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}

static bool StartVideo(Tile* t)
{
    RtSource& r = g_rs[t->rs];
    Source* s = r.src;
    libvlc_media_t* media = nullptr;
    if (s->type == SourceType::Local) {
        if (r.files.empty()) return false;
        if (r.fileIdx >= r.files.size()) {
            r.fileIdx = 0;
            if (g_settings.order == 0) std::shuffle(r.files.begin(), r.files.end(), g_rng);
        }
        const std::wstring& f = r.files[r.fileIdx++];
        t->fileName = FileNameOnly(f);
        media = g_vlc.libvlc_media_new_path(g_vlcInstance, ToUtf8(f).c_str());
        Log(L"Play file %s", f.c_str());
    } else {
        media = g_vlc.libvlc_media_new_location(g_vlcInstance, ToUtf8(s->url).c_str());
        Log(L"Play stream %s", s->type == SourceType::Rtsp ? L"(rtsp)" : MaskUrl(s->url).c_str());
    }
    if (!media) return false;
    if (s->type != SourceType::Local) {
        std::string cache = ":network-caching=" + std::to_string(g_settings.cacheMs);
        g_vlc.libvlc_media_add_option(media, cache.c_str());
        g_vlc.libvlc_media_add_option(media, ":http-reconnect");
    }
    if (s->type == SourceType::Rtsp) {
        if (s->rtspTcp) g_vlc.libvlc_media_add_option(media, ":rtsp-tcp");
        if (!s->user.empty()) g_vlc.libvlc_media_add_option(media, (":rtsp-user=" + ToUtf8(s->user)).c_str());
        if (!s->password.empty()) g_vlc.libvlc_media_add_option(media, (":rtsp-pwd=" + ToUtf8(s->password)).c_str());
    }
    bool withAudio = (g_settings.audio == 1 && t->index == 0);
    if (!withAudio) g_vlc.libvlc_media_add_option(media, ":no-audio");

    RECT rc = ContentRect(t);
    // created hidden: shown by TickVideo() when the stream really plays, until then the tile keeps
    // the previous image or shows the source name with "Connecting..."
    t->video = CreateWindowExW(0, kVideoClass, L"", WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS,
                               rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, t->hwnd, nullptr, g_hInst, nullptr);
    if (!t->video) {   // without a window VLC would open its own top-level window
        Log(L"CreateWindow for video failed (%lu)", GetLastError());
        g_vlc.libvlc_media_release(media);
        return false;
    }
    t->mp = g_vlc.libvlc_media_player_new(g_vlcInstance);
    if (!t->mp) {
        g_vlc.libvlc_media_release(media);
        DestroyWindow(t->video);
        t->video = nullptr;
        return false;
    }
    g_vlc.libvlc_media_player_set_media(t->mp, media);
    g_vlc.libvlc_media_release(media);
    g_vlc.libvlc_media_player_set_hwnd(t->mp, t->video);
    g_vlc.libvlc_video_set_mouse_input(t->mp, 0);
    g_vlc.libvlc_video_set_key_input(t->mp, 0);
    g_vlc.libvlc_audio_set_mute(t->mp, withAudio ? 0 : 1);
    g_vlc.libvlc_media_player_play(t->mp);
    DWORD now = GetTickCount();
    t->openAt = now;
    t->playStart = 0;
    t->lastProgress = now;
    t->lastTime = -1;
    t->positioned = false;
    t->videoShown = false;
    t->status = S_CONNECTING;
    InvalidateRect(t->hwnd, nullptr, FALSE);
    return true;
}

static void RestartVideo(Tile* t, bool keepPicture = false)
{
    if (keepPicture) HoldCurrent(t);   // next local file: the current video stays until the next one plays
    if (t->video) ShowWindow(t->video, SW_HIDE);
    if (t->mp || t->video) Reap(t->mp, t->video);
    t->mp = nullptr;
    t->video = nullptr;
    if (!StartVideo(t)) FailSource(t, L"restart");
}

static void ShowSource(Tile* t, int idx)
{
    HoldCurrent(t);           // the previous content stays until the next content is ready
    if (idx < 0) EndHold(t);
    ReleaseContent(t);
    t->rs = idx;
    t->noMore = false;
    DWORD now = GetTickCount();
    // first assignment: stagger the switching times so that the tiles do not change all at once
    DWORD stagger = 0;
    if (t->shownAt == 0 && !g_tiles.empty())
        stagger = (DWORD)g_settings.switchSec * 1000u * (DWORD)t->index / (DWORD)g_tiles.size();
    t->shownAt = now;
    t->switchAt = now + (DWORD)g_settings.switchSec * 1000 + stagger;
    if (idx >= 0) t->failedName.clear();
    if (idx < 0) {
        t->noMore = true;
        t->retryPickAt = now + 10000;
        InvalidateRect(t->hwnd, nullptr, FALSE);
        return;
    }
    Source* s = g_rs[idx].src;
    Log(L"Tile %d -> %s", t->index, s->name.c_str());
    if (s->type == SourceType::Image) {
        t->nextFetch = now;
        StartFetch(t);
        InvalidateRect(t->hwnd, nullptr, FALSE);
    } else if (!StartVideo(t)) {
        FailSource(t, L"start");
    }
}

static void AssignNext(Tile* t)
{
    int idx = PickNext(t);
    if (idx == t->rs && idx >= 0 && g_rs[idx].src->type != SourceType::Local &&
        (t->bmp || (t->mp && t->videoShown))) {
        // nothing else to show - keep the image / running stream and just extend the time
        t->switchAt = GetTickCount() + (DWORD)g_settings.switchSec * 1000;
        return;
    }
    ShowSource(t, idx);
}

static void FailSource(Tile* t, const wchar_t* why)
{
    if (t->rs >= 0) {
        RtSource& r = g_rs[t->rs];
        r.failures = std::min(r.failures + 1, 6);
        DWORD backoff = std::min(300u, 30u << (r.failures - 1));
        Log(L"Source failed (%s): %s - retry in %lu s", why, r.src->name.c_str(), backoff);
        r.retryAfter = GetTickCount() + backoff * 1000;
        if (r.retryAfter == 0) r.retryAfter = 1;
    }
    int old = t->rs;
    if (old >= 0) t->failedName = g_rs[old].src->name;
    ReleaseContent(t);
    t->rs = -1;
    int idx = PickNext(t);
    if (idx == old) idx = -1;
    ShowSource(t, idx);
}

static void NextVideoOrSource(Tile* t)
{
    // Local videos: when other sources are waiting, rotate; otherwise play the next file of the folder.
    if (g_switching) AssignNext(t);
    else RestartVideo(t, true);
}

static void TickVideo(Tile* t, DWORD now)
{
    RtSource& r = g_rs[t->rs];
    Source* s = r.src;
    if (!t->mp) {
        if (t->restartAt && (int)(now - t->restartAt) >= 0) {
            t->restartAt = 0;
            if (!StartVideo(t)) FailSource(t, L"start");
        }
        return;
    }
    int st = g_vlc.libvlc_media_player_get_state(t->mp);
    switch (st) {
    case VLC_Playing: {
        int64_t tm = g_vlc.libvlc_media_player_get_time(t->mp);
        if (!t->playStart) t->playStart = now;
        if (tm != t->lastTime) {
            if (t->lastTime >= 0 && tm > t->lastTime) { t->retries = 0; r.failures = 0; }
            t->lastTime = tm;
            t->lastProgress = now;
        }
        else if (now - t->lastProgress > 20000) {
            Log(L"Stream stalled: %s", s->name.c_str());
            if (++t->retries > 3) { FailSource(t, L"stalled"); return; }
            RestartVideo(t);
            return;
        }
        // show the video window once the first picture is there (or after 3 s at the latest)
        unsigned vw = 0, vh = 0;
        bool picture = tm > 0 && (!g_vlc.libvlc_video_get_size ||
                                  (g_vlc.libvlc_video_get_size(t->mp, 0, &vw, &vh) == 0 && vw > 0));
        if (!t->videoShown && (picture || now - t->playStart >= 3000)) {
            if (t->video) ShowWindow(t->video, SW_SHOWNA);
            t->videoShown = true;
            ContentReady(t, false);
            InvalidateRect(t->hwnd, nullptr, FALSE);
        }
        SetStatus(t, s->type == SourceType::Local ? S__COUNT : S_LIVE);
        if (s->type == SourceType::Local) {
            if (!t->positioned) {
                int64_t len = g_vlc.libvlc_media_player_get_length(t->mp);
                if (len > 0) {
                    t->positioned = true;
                    if (g_settings.randomStart && len > 60000) {
                        std::uniform_real_distribution<float> d(0.0f, 0.75f);
                        g_vlc.libvlc_media_player_set_position(t->mp, d(g_rng));
                    }
                }
            }
            if (g_settings.maxVideoSec > 0 && now - t->playStart > (DWORD)g_settings.maxVideoSec * 1000) {
                NextVideoOrSource(t);
                return;
            }
        }
        break;
    }
    case VLC_NothingSpecial:
    case VLC_Opening:
    case VLC_Buffering:
        if (!t->playStart && now - t->openAt > 30000) { FailSource(t, L"timeout"); return; }
        if (t->playStart && now - t->lastProgress > 30000) { FailSource(t, L"buffering"); return; }
        break;
    case VLC_Ended:
        if (s->type == SourceType::Local) { NextVideoOrSource(t); return; }
        // a live stream ended (connection lost): reconnect after a short delay, see below
        // fall through
    case VLC_Error:
    case VLC_Stopped:
        Log(L"Playback ended/error (state %d): %s", st, s->name.c_str());
        if (s->type == SourceType::Local) {
            // broken file: skip it
            if (r.files.size() > 1 && ++t->retries <= 5) { RestartVideo(t); return; }
            FailSource(t, L"file");
            return;
        }
        if (++t->retries > 3) { FailSource(t, L"error"); return; }
        Reap(t->mp, t->video);
        if (t->video) ShowWindow(t->video, SW_HIDE);
        t->mp = nullptr;
        t->video = nullptr;
        t->restartAt = now + 3000;
        SetStatus(t, S_CONNECTING);
        return;
    default:
        break;
    }
}

// Display switched off (power plan) or on again: stop all streams and downloads while nobody can
// see them, and resume when the display comes back. Still images stay in memory.
static void SetDisplayOff(bool off)
{
    if (off == g_displayOff || g_quitting) return;
    g_displayOff = off;
    DWORD now = GetTickCount();
    Log(off ? L"Display off - pausing streams" : L"Display on - resuming streams");
    for (Tile* t : g_tiles) {
        if (off) {
            EndHold(t);
            if (t->mp || t->video) {
                ReleaseContent(t);              // stops and releases the player, keeps t->rs
                t->status = S_CONNECTING;
            } else {
                ++t->serial;                    // ignore a download that is still running
                t->liveSerial->store(t->serial);
                t->fetching = false;
            }
            continue;
        }
        if (t->rs < 0) { t->retryPickAt = now; continue; }
        if (g_rs[t->rs].src->type == SourceType::Image) {
            t->nextFetch = now;                 // refresh the image at once, the old one stays until then
            t->switchAt = now + (DWORD)g_settings.switchSec * 1000;
        } else {
            ShowSource(t, t->rs);               // restart the stream / local video
        }
        InvalidateRect(t->hwnd, nullptr, FALSE);
    }
}

static void Tick()
{
    DWORD now = GetTickCount();
    if (g_saverMode && !g_quitting) {
        // fallback to the mouse hook (it can fail or be removed by Windows when the UI thread stalls)
        POINT pt;
        if (GetCursorPos(&pt)) {
            if (now - g_startTick < 1000) g_startCursor = pt;
            else {
                int dx = pt.x - g_startCursor.x, dy = pt.y - g_startCursor.y;
                if (dx * dx + dy * dy > 12 * 12) { QuitSaver(); return; }
            }
        }
    }
    if (g_displayOff) {
        if (g_notice && (int)(now - g_noticeUntil) >= 0) { DestroyWindow(g_notice); g_notice = nullptr; }
        return;
    }
    static DWORD lastSecond = 0;
    bool second = now - lastSecond >= 1000;
    if (second) lastSecond = now;
    g_switching = UsableCount() > (int)g_tiles.size();

    for (Tile* t : g_tiles) {
        if (t->holdUntil && !t->fadeStart && (int)(now - t->holdUntil) >= 0) {
            EndHold(t);
            InvalidateRect(t->hwnd, nullptr, FALSE);
        }
        if (t->rs < 0) {
            if ((int)(now - t->retryPickAt) >= 0) {
                int idx = PickNext(t);
                if (idx >= 0) ShowSource(t, idx);
                else t->retryPickAt = now + 10000;
            }
            continue;
        }
        Source* s = g_rs[t->rs].src;
        if (s->type == SourceType::Image) {
            if (!t->fetching && (int)(now - t->nextFetch) >= 0) StartFetch(t);
        } else {
            TickVideo(t, now);
            if (t->rs < 0) continue;
            s = g_rs[t->rs].src;
        }
        // rotation (local videos run until their end or the maximum length)
        if (g_switching && s->type != SourceType::Local && (int)(now - t->switchAt) >= 0) {
            AssignNext(t);
            continue;
        }
        if (second && g_settings.captions && (g_settings.clock || s->type == SourceType::Image))
            InvalidateRect(t->hwnd, nullptr, FALSE);
    }

    if (g_notice && (int)(now - g_noticeUntil) >= 0) {
        DestroyWindow(g_notice);
        g_notice = nullptr;
    }
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------
static void DrawCaption(HDC dc, const RECT& rcTile, Tile* t)
{
    RECT bar = rcTile;
    bar.top = bar.bottom - g_captionH;
    HBRUSH b = CreateSolidBrush(RGB(24, 24, 26));
    FillRect(dc, &bar, b);
    DeleteObject(b);
    // while the previous image is held, its caption stays as well
    bool hold = !t->holdName.empty() && !t->bmp && !(t->mp && t->videoShown);
    if (t->rs < 0 && !t->noMore && !hold) return;
    SelectObject(dc, g_fontCaption);
    SetBkMode(dc, TRANSPARENT);
    int pad = g_captionH / 3;

    // right side, drawn from right to left: [clock] [status]
    struct Seg { std::wstring text; COLORREF color; bool dot; };
    std::vector<Seg> segs;
    if (g_settings.clock) {
        SYSTEMTIME lt;
        GetLocalTime(&lt);
        segs.push_back({ Fmt(L"%02d:%02d", lt.wHour, lt.wMinute), RGB(200, 200, 200), false });
    }
    bool hasTime = hold ? t->holdHasTime : t->hasTime;
    const SYSTEMTIME& imgTime = hold ? t->holdTime : t->imgTime;
    if (hold) {
        if (hasTime) {
            SYSTEMTIME lt;
            GetLocalTime(&lt);
            std::wstring ts = (lt.wDay != imgTime.wDay || lt.wMonth != imgTime.wMonth)
                ? Fmt(L"%02d.%02d. %02d:%02d", imgTime.wDay, imgTime.wMonth, imgTime.wHour, imgTime.wMinute)
                : Fmt(L"%02d:%02d", imgTime.wHour, imgTime.wMinute);
            segs.push_back({ Fmt(Tr(S_ASOF), ts.c_str()), RGB(170, 170, 170), false });
        }
    }
    else if (t->noMore && !t->failedName.empty()) segs.push_back({ Tr(S_UNREACHABLE), RGB(170, 170, 170), false });
    else if (t->status == S_LIVE) segs.push_back({ Tr(S_LIVE), RGB(235, 70, 60), true });
    else if (t->status != S__COUNT) segs.push_back({ Tr(t->status), RGB(170, 170, 170), false });
    else if (t->hasTime) {
        SYSTEMTIME lt;
        GetLocalTime(&lt);
        std::wstring ts = (lt.wDay != t->imgTime.wDay || lt.wMonth != t->imgTime.wMonth)
            ? Fmt(L"%02d.%02d. %02d:%02d", t->imgTime.wDay, t->imgTime.wMonth, t->imgTime.wHour, t->imgTime.wMinute)
            : Fmt(L"%02d:%02d", t->imgTime.wHour, t->imgTime.wMinute);
        segs.push_back({ Fmt(Tr(S_ASOF), ts.c_str()), RGB(170, 170, 170), false });
    }
    int x = bar.right - pad;
    for (const Seg& sg : segs) {
        SIZE sz{};
        GetTextExtentPoint32W(dc, sg.text.c_str(), (int)sg.text.size(), &sz);
        RECT r{ x - sz.cx, bar.top, x, bar.bottom };
        SetTextColor(dc, sg.color);
        DrawTextW(dc, sg.text.c_str(), -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        x -= sz.cx;
        if (sg.dot) {
            int d = g_captionH / 3;
            int cy = (bar.top + bar.bottom) / 2;
            x -= d / 2;
            HBRUSH rb = CreateSolidBrush(sg.color);
            HGDIOBJ ob = SelectObject(dc, rb);
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc, x - d, cy - d / 2, x, cy + d / 2 + 1);
            SelectObject(dc, op);
            SelectObject(dc, ob);
            DeleteObject(rb);
            x -= d;
        }
        x -= g_captionH / 2;
    }
    std::wstring left;
    if (hold) left = t->holdName;
    else if (t->noMore) left = t->failedName.empty() ? std::wstring(Tr(S_NO_MORE)) : t->failedName;
    else {
        left = g_rs[t->rs].src->name;
        if (!t->fileName.empty()) left += L" – " + t->fileName;
    }
    RECT lr = bar;
    lr.left += pad;
    lr.right = x - g_captionH / 2;
    SetTextColor(dc, RGB(235, 235, 235));
    DrawTextW(dc, left.c_str(), -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

// Draws a decoded image centred in rc (black bars are left as they are).
static void DrawImageFit(HDC dst, HDC tmp, const RECT& rc, HBITMAP bmp, int bw, int bh)
{
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    int dw = bw, dh = bh;
    if (dw > cw || dh > ch) {   // window smaller than the decoded image (e.g. preview resized)
        double sc = std::min((double)cw / dw, (double)ch / dh);
        dw = (int)(dw * sc); dh = (int)(dh * sc);
    }
    int x = rc.left + (cw - dw) / 2, y = rc.top + (ch - dh) / 2;
    HGDIOBJ ob = SelectObject(tmp, bmp);
    if (dw == bw && dh == bh) {
        BitBlt(dst, x, y, dw, dh, tmp, 0, 0, SRCCOPY);
    } else {
        SetStretchBltMode(dst, HALFTONE);
        SetBrushOrgEx(dst, 0, 0, nullptr);
        StretchBlt(dst, x, y, dw, dh, tmp, 0, 0, bw, bh, SRCCOPY);
    }
    SelectObject(tmp, ob);
}

static void PaintTile(HWND hwnd, Tile* t)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP mb = CreateCompatibleBitmap(dc, std::max(1, w), std::max(1, h));
    HGDIOBJ old = SelectObject(mem, mb);
    FillRect(mem, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    RECT content = ContentRect(t);
    HDC bdc = CreateCompatibleDC(dc);
    if (t->bmp && t->fromBmp && t->fadeStart) {
        // cross-fade: old frame first, then the new frame on top with rising opacity
        DWORD el = GetTickCount() - t->fadeStart;
        double a = std::min(1.0, (double)el / kFadeMs);
        a = a * a * (3.0 - 2.0 * a);   // smoothstep
        int cw = std::max(1, (int)(content.right - content.left)), ch = std::max(1, (int)(content.bottom - content.top));
        DrawImageFit(mem, bdc, content, t->fromBmp, t->fbw, t->fbh);
        HDC fdc = CreateCompatibleDC(dc);
        HBITMAP fb = CreateCompatibleBitmap(dc, cw, ch);
        HGDIOBJ ofb = SelectObject(fdc, fb);
        RECT fr{ 0, 0, cw, ch };
        FillRect(fdc, &fr, (HBRUSH)GetStockObject(BLACK_BRUSH));
        DrawImageFit(fdc, bdc, fr, t->bmp, t->bw, t->bh);
        BLENDFUNCTION bf{ AC_SRC_OVER, 0, (BYTE)std::lround(a * 255.0), 0 };
        AlphaBlend(mem, content.left, content.top, cw, ch, fdc, 0, 0, cw, ch, bf);
        SelectObject(fdc, ofb);
        DeleteObject(fb);
        DeleteDC(fdc);
    } else if (t->bmp) {
        DrawImageFit(mem, bdc, content, t->bmp, t->bw, t->bh);
    } else if (t->fromBmp && !(t->mp && t->videoShown)) {
        // previous image held while the next source is loading / connecting
        DrawImageFit(mem, bdc, content, t->fromBmp, t->fbw, t->fbh);
    } else if (!t->mp || !t->videoShown) {
        // placeholder text
        std::wstring txt;
        if (t->noMore) txt = t->failedName.empty() ? std::wstring(Tr(S_NO_MORE)) : t->failedName + L"\n" + Tr(S_UNREACHABLE);
        else if (t->rs >= 0) {
            txt = g_rs[t->rs].src->name;
            if (t->status != S__COUNT) txt += std::wstring(L"\n") + Tr(t->status);
        }
        SelectObject(mem, g_fontCaption);
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, RGB(130, 130, 130));
        RECT tr = content;
        RECT calc = tr;
        DrawTextW(mem, txt.c_str(), -1, &calc, DT_CENTER | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
        int th = calc.bottom - calc.top;
        tr.top += (tr.bottom - tr.top - th) / 2;
        DrawTextW(mem, txt.c_str(), -1, &tr, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
    DeleteDC(bdc);
    if (g_settings.captions) DrawCaption(mem, rc, t);
    BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(mb);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
// Window procedures
// ---------------------------------------------------------------------------
static bool IsInputMessage(UINT msg)
{
    if (GetTickCount() - g_startTick < 1000) return false;
    switch (msg) {
    case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN: case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        return true;
    }
    return false;
}

static LRESULT CALLBACK TileProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Tile* t = (Tile*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (g_saverMode && IsInputMessage(msg)) { QuitSaver(); return 0; }
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:
        if (t) { PaintTile(hwnd, t); return 0; }
        break;
    case WM_SETCURSOR:
        if (g_saverMode) { SetCursor(nullptr); return TRUE; }
        break;
    case WM_TIMER:
        if (t && wp == kFadeTimer) { FadeTimer(t); return 0; }
        break;
    case WM_APP_IMAGE:
        if (t) OnImage(t, (UINT)wp, (ImageResult*)lp);
        else { ImageResult* r = (ImageResult*)lp; if (r->bmp) DeleteObject(r->bmp); delete r; }
        return 0;
    case WM_SIZE:
        if (t && (t->video || t->oldVideo)) {
            RECT rc = ContentRect(t);
            if (t->video) MoveWindow(t->video, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, TRUE);
            if (t->oldVideo) MoveWindow(t->oldVideo, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, TRUE);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK VideoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (g_saverMode && IsInputMessage(msg)) { QuitSaver(); return 0; }
    if (msg == WM_ERASEBKGND) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wp, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        return 1;
    }
    if (msg == WM_SETCURSOR && g_saverMode) { SetCursor(nullptr); return TRUE; }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK NoticeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH b = CreateSolidBrush(RGB(150, 30, 30));
        FillRect(dc, &rc, b);
        DeleteObject(b);
        SelectObject(dc, g_fontCaption);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        DrawTextW(dc, Tr(S_NO_VLC_NOTICE), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_SETCURSOR && g_saverMode) { SetCursor(nullptr); return TRUE; }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK MonitorProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (g_saverMode && IsInputMessage(msg)) { QuitSaver(); return 0; }
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        if (g_tiles.empty() && hwnd == g_mainHwnd) {
            SelectObject(dc, g_fontBig);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(160, 160, 160));
            RECT calc = rc;
            DrawTextW(dc, Tr(S_NO_SOURCES), -1, &calc, DT_CENTER | DT_WORDBREAK | DT_CALCRECT);
            RECT tr = rc;
            tr.top = (rc.bottom - (calc.bottom - calc.top)) / 2;
            DrawTextW(dc, Tr(S_NO_SOURCES), -1, &tr, DT_CENTER | DT_WORDBREAK);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SETCURSOR:
        if (g_saverMode) { SetCursor(nullptr); return TRUE; }
        break;
    case WM_TIMER:
        if (wp == 1) Tick();
        return 0;
    case WM_APP_DESTROYWND:
        if (IsWindow((HWND)wp)) DestroyWindow((HWND)wp);
        return 0;
    case WM_APP_SCANDONE: {
        ScanResult* sr = (ScanResult*)lp;
        if (sr->rs >= 0 && sr->rs < (int)g_rs.size()) {
            g_rs[sr->rs].files = std::move(sr->files);
            g_rs[sr->rs].ready = true;
            Log(L"Scanned %s: %u files", g_rs[sr->rs].src->name.c_str(), (unsigned)g_rs[sr->rs].files.size());
            for (Tile* t : g_tiles)
                if (t->rs < 0) t->retryPickAt = GetTickCount();
        }
        delete sr;
        return 0;
    }
    case WM_POWERBROADCAST:
        if (wp == PBT_POWERSETTINGCHANGE && lp) {
            const POWERBROADCAST_SETTING* ps = (const POWERBROADCAST_SETTING*)lp;
            if (IsEqualGUID(ps->PowerSetting, kGuidConsoleDisplayState) && ps->DataLength >= sizeof(DWORD)) {
                DWORD state = *(const DWORD*)ps->Data;   // 0 = off, 1 = on, 2 = dimmed
                SetDisplayOff(state == 0);
            }
            return TRUE;
        }
        break;
    case WM_SYSCOMMAND:
        // Only suppress a second screen saver start. SC_MONITORPOWER must reach DefWindowProc,
        // otherwise Windows cannot switch the display off after the power plan's timeout.
        if ((wp & 0xFFF0) == SC_SCREENSAVE) return 0;
        break;
    case WM_KEYDOWN:
        if (!g_saverMode && wp == VK_ESCAPE) { g_quitting = true; TerminateProcess(GetCurrentProcess(), 0); }
        break;
    case WM_CLOSE:
        if (!g_saverMode && hwnd == g_mainHwnd) { g_quitting = true; TerminateProcess(GetCurrentProcess(), 0); }
        break;
    case WM_DESTROY:
        if (hwnd == g_mainHwnd) PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// Low-level hooks: the most reliable way to detect input while VLC owns parts of the screen.
static LRESULT CALLBACK MouseHook(int code, WPARAM wp, LPARAM lp)
{
    // Input during the first second is ignored: when the screen saver is started by a double click or
    // from the settings, the button release and small mouse movements arrive after the start.
    if (code == HC_ACTION) {
        bool grace = GetTickCount() - g_startTick < 1000;
        const MSLLHOOKSTRUCT* m = (const MSLLHOOKSTRUCT*)lp;
        switch (wp) {
        case WM_MOUSEMOVE:
            if (grace) g_startCursor = m->pt;
            else {
                int dx = m->pt.x - g_startCursor.x, dy = m->pt.y - g_startCursor.y;
                if (dx * dx + dy * dy > 12 * 12) QuitSaver();
            }
            break;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
            if (!grace) QuitSaver();
            break;
        default:   // button releases end nothing
            break;
        }
    }
    return CallNextHookEx(g_hookMouse, code, wp, lp);
}

static LRESULT CALLBACK KeyboardHook(int code, WPARAM wp, LPARAM lp)
{
    // the Enter key that started the screen saver from Explorer may still repeat for a moment
    if (code == HC_ACTION && (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN) && GetTickCount() - g_startTick >= 500) QuitSaver();
    return CallNextHookEx(g_hookKbd, code, wp, lp);
}

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------
static void RegisterClasses()
{
    static bool done = false;
    if (done) return;
    done = true;
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpfnWndProc = MonitorProc; wc.lpszClassName = kMonitorClass; RegisterClassExW(&wc);
    wc.lpfnWndProc = TileProc;    wc.lpszClassName = kTileClass;    RegisterClassExW(&wc);
    wc.lpfnWndProc = VideoProc;   wc.lpszClassName = kVideoClass;   RegisterClassExW(&wc);
    wc.lpfnWndProc = NoticeProc;  wc.lpszClassName = kNoticeClass;  RegisterClassExW(&wc);
}

static void CreateFonts(int monitorHeight)
{
    g_captionH = std::max(22, monitorHeight / 38);
    if (g_fontCaption) DeleteObject(g_fontCaption);
    if (g_fontBig) DeleteObject(g_fontBig);
    g_fontCaption = CreateFontW(-(g_captionH * 58 / 100), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontBig = CreateFontW(-(std::max(18, monitorHeight / 30)), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void BuildRuntimeSources(const std::vector<Source*>& list)
{
    g_rs.clear();
    for (Source* s : list) {
        RtSource r;
        r.src = s;
        if (s->type == SourceType::Local) r.ready = false;
        g_rs.push_back(r);
    }
    g_deck.clear();
    g_deckPos = 0;
}

static bool IsVideoFile(const std::wstring& name)
{
    static const wchar_t* ext[] = { L".mp4", L".m4v", L".mkv", L".avi", L".mov", L".wmv", L".mpg", L".mpeg", L".ts",
                                    L".m2ts", L".mts", L".webm", L".flv", L".3gp", L".ogv", L".vob", L".divx", L".asf" };
    size_t p = name.find_last_of(L'.');
    if (p == std::wstring::npos) return false;
    std::wstring e = name.substr(p);
    for (auto& c : e) c = (wchar_t)towlower(c);
    for (const wchar_t* x : ext) if (e == x) return true;
    return false;
}

static void ScanFolder(const std::wstring& dir, bool recursive, int depth, std::vector<std::wstring>& out)
{
    if (out.size() >= 50000 || depth > 12) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 2 /*LARGE_FETCH*/);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == L'.' && (fd.cFileName[1] == 0 || (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0))) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        std::wstring p = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (recursive) ScanFolder(p, recursive, depth + 1, out);
        } else if (IsVideoFile(fd.cFileName)) {
            out.push_back(p);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void StartScans()
{
    for (int i = 0; i < (int)g_rs.size(); ++i) {
        Source* s = g_rs[i].src;
        if (s->type != SourceType::Local) continue;
        std::wstring path = s->url;
        bool rec = s->recursive;
        bool random = g_settings.order == 0;
        HWND notify = g_mainHwnd;
        unsigned seed = (unsigned)g_rng();
        std::thread([i, path, rec, random, notify, seed] {
            ScanResult* sr = new ScanResult;
            sr->rs = i;
            DWORD attr = GetFileAttributesW(path.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES) {
                if (attr & FILE_ATTRIBUTE_DIRECTORY) ScanFolder(path, rec, 0, sr->files);
                else sr->files.push_back(path);
            }
            if (random) { std::mt19937 rng(seed); std::shuffle(sr->files.begin(), sr->files.end(), rng); }
            else std::sort(sr->files.begin(), sr->files.end());
            if (!PostMessageW(notify, WM_APP_SCANDONE, 0, (LPARAM)sr)) delete sr;
        }).detach();
    }
}

static Tile* CreateTile(HWND parent, const RECT& r)
{
    Tile* t = new Tile;
    t->index = (int)g_tiles.size();
    t->hwnd = CreateWindowExW(0, kTileClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                              r.left, r.top, r.right - r.left, r.bottom - r.top, parent, nullptr, g_hInst, nullptr);
    SetWindowLongPtrW(t->hwnd, GWLP_USERDATA, (LONG_PTR)t);
    t->retryPickAt = GetTickCount() + 150 * (DWORD)t->index;   // stagger the start
    g_tiles.push_back(t);
    return t;
}

LayoutDef GetLayout(int id)
{
    LayoutDef L;
    auto grid = [&](int c, int r) {
        L.cols = c; L.rows = r;
        for (int y = 0; y < r; ++y)
            for (int x = 0; x < c; ++x) L.cells.push_back({ x, y, 1, 1 });
    };
    switch (id) {
    case LAY_1:   grid(1, 1); break;
    case LAY_2H:  grid(2, 1); break;
    case LAY_3X3: grid(3, 3); break;
    case LAY_4X4: grid(4, 4); break;
    case LAY_1P3:   // one large tile, three small ones on the right
        L.cols = 4; L.rows = 3;
        L.cells = { { 0, 0, 3, 3 }, { 3, 0, 1, 1 }, { 3, 1, 1, 1 }, { 3, 2, 1, 1 } };
        break;
    case LAY_1P4:   // one large tile, four small ones below
        L.cols = 4; L.rows = 4;
        L.cells = { { 0, 0, 4, 3 }, { 0, 3, 1, 1 }, { 1, 3, 1, 1 }, { 2, 3, 1, 1 }, { 3, 3, 1, 1 } };
        break;
    case LAY_1P5:   // one large tile top left, five small ones right and below
        L.cols = 3; L.rows = 3;
        L.cells = { { 0, 0, 2, 2 }, { 2, 0, 1, 1 }, { 2, 1, 1, 1 }, { 0, 2, 1, 1 }, { 1, 2, 1, 1 }, { 2, 2, 1, 1 } };
        break;
    case LAY_1P7:   // one large tile top left, seven small ones right and below
        L.cols = 4; L.rows = 4;
        L.cells = { { 0, 0, 3, 3 }, { 3, 0, 1, 1 }, { 3, 1, 1, 1 }, { 3, 2, 1, 1 },
                    { 0, 3, 1, 1 }, { 1, 3, 1, 1 }, { 2, 3, 1, 1 }, { 3, 3, 1, 1 } };
        break;
    case LAY_2P3:   // two large tiles on top, three small ones below
        L.cols = 6; L.rows = 3;
        L.cells = { { 0, 0, 3, 2 }, { 3, 0, 3, 2 }, { 0, 2, 2, 1 }, { 2, 2, 2, 1 }, { 4, 2, 2, 1 } };
        break;
    case LAY_2X2:
    default:      grid(2, 2); break;
    }
    return L;
}

static int LayoutForCount(int usable, int monitors)
{
    if (g_settings.layout != LAY_AUTO) return g_settings.layout;
    // automatic: 2 x 2 as soon as there are enough sources, otherwise one full screen tile
    int perMonitor = (usable + monitors - 1) / std::max(1, monitors);
    return perMonitor >= 4 ? LAY_2X2 : LAY_1;
}

static void LayoutTiles(Monitor& m, int layout)
{
    RECT rc;
    GetClientRect(m.hwnd, &rc);
    LayoutDef L = GetLayout(layout);
    const int gap = L.cells.size() > 1 ? 2 : 0;
    const int W = rc.right, H = rc.bottom;
    for (const LayoutCell& c : L.cells) {
        RECT r;
        r.left = c.x * W / L.cols + (c.x > 0 ? gap / 2 : 0);
        r.right = (c.x + c.w) * W / L.cols - (c.x + c.w < L.cols ? gap / 2 : 0);
        r.top = c.y * H / L.rows + (c.y > 0 ? gap / 2 : 0);
        r.bottom = (c.y + c.h) * H / L.rows - (c.y + c.h < L.rows ? gap / 2 : 0);
        m.tiles.push_back(CreateTile(m.hwnd, r));
    }
}

struct MonEnum { std::vector<RECT> rects; RECT primary{}; };
static BOOL CALLBACK EnumMon(HMONITOR hm, HDC, LPRECT, LPARAM lp)
{
    MonEnum* e = (MonEnum*)lp;
    MONITORINFO mi{ sizeof(mi) };
    GetMonitorInfoW(hm, &mi);
    if (mi.dwFlags & MONITORINFOF_PRIMARY) e->rects.insert(e->rects.begin(), mi.rcMonitor);
    else e->rects.push_back(mi.rcMonitor);
    return TRUE;
}

int RunSaver(bool windowed)
{
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\FSBVW_VideoWallScreenSaver_Running");
    if (GetLastError() == ERROR_ALREADY_EXISTS && !windowed) return 0;
    g_saverMode = !windowed;
    Log(L"Start (%s), %s", windowed ? L"window" : L"screen saver", ProcessArchName());

    std::vector<Source*> enabled;
    bool anyVlc = false;
    for (Source& s : g_sources)
        if (s.enabled) { enabled.push_back(&s); anyVlc |= NeedsVlc(s.type); }
    if (anyVlc) VlcLoad(g_settings.vlcPath);
    BuildRuntimeSources(enabled);
    g_fetchSem = CreateSemaphoreW(nullptr, 6, 6, nullptr);
    RegisterClasses();

    MonEnum me;
    if (windowed) {
        me.rects.push_back(RECT{ 60, 40, 60 + 1280, 40 + 720 });
    } else {
        EnumDisplayMonitors(nullptr, nullptr, EnumMon, (LPARAM)&me);
        if (me.rects.empty()) me.rects.push_back(RECT{ 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) });
    }
    CreateFonts(me.rects[0].bottom - me.rects[0].top);

    int monCount = (g_settings.monitors == 1) ? 1 : (int)me.rects.size();
    int usable = UsableCount();
    int layout = LayoutForCount(usable, monCount);

    for (size_t i = 0; i < me.rects.size(); ++i) {
        Monitor m;
        m.rc = me.rects[i];
        DWORD style = windowed ? (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN) : (WS_POPUP | WS_CLIPCHILDREN);
        DWORD ex = windowed ? 0 : (WS_EX_TOPMOST | WS_EX_TOOLWINDOW);
        RECT wr = m.rc;
        if (windowed) AdjustWindowRect(&wr, style, FALSE);
        m.hwnd = CreateWindowExW(ex, kMonitorClass, APP_DISPLAY, style, wr.left, wr.top, wr.right - wr.left,
                                 wr.bottom - wr.top, nullptr, nullptr, g_hInst, nullptr);
        if (i == 0) g_mainHwnd = m.hwnd;
        g_monitors.push_back(m);
    }
    for (size_t i = 0; i < g_monitors.size(); ++i) {
        if ((int)i < monCount && usable > 0) LayoutTiles(g_monitors[i], layout);
        ShowWindow(g_monitors[i].hwnd, SW_SHOW);
        UpdateWindow(g_monitors[i].hwnd);
    }
    if (g_mainHwnd) {
        SetForegroundWindow(g_mainHwnd);
        SetFocus(g_mainHwnd);
    }
    bool vlcMissing = false;
    for (Source* s : enabled) if (NeedsVlc(s->type) && !g_vlcInfo.loaded) vlcMissing = true;
    if (vlcMissing && g_mainHwnd) {
        RECT rc;
        GetClientRect(g_mainHwnd, &rc);
        int h = g_captionH + 8;
        g_notice = CreateWindowExW(0, kNoticeClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, rc.right, h,
                                   g_mainHwnd, nullptr, g_hInst, nullptr);
        SetWindowPos(g_notice, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        g_noticeUntil = GetTickCount() + 15000;
    }
    StartScans();

    if (g_saverMode) {
        ShowCursor(FALSE);
        GetCursorPos(&g_startCursor);
        g_startTick = GetTickCount();
        g_hookMouse = SetWindowsHookExW(WH_MOUSE_LL, MouseHook, g_hInst, 0);
        if (!g_hookMouse) Log(L"Mouse hook failed (%lu)", GetLastError());
        g_hookKbd = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardHook, g_hInst, 0);
        if (!g_hookKbd) Log(L"Keyboard hook failed (%lu)", GetLastError());
    }
    SetTimer(g_mainHwnd, 1, 200, nullptr);
    // display on/off notifications (Windows 8 and later), used to pause the streams
    g_powerNotify = RegisterPowerSettingNotification(g_mainHwnd, &kGuidConsoleDisplayState, DEVICE_NOTIFY_WINDOW_HANDLE);
    Log(L"%u monitor(s), layout %d, %d usable source(s), VLC %s", (unsigned)g_monitors.size(), layout, usable,
        g_vlcInfo.loaded ? g_vlcInfo.version.c_str() : L"not loaded");

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_quitting = true;
    TerminateProcess(GetCurrentProcess(), 0);
    (void)mtx;
    return 0;
}

// ---------------------------------------------------------------------------
// Source preview from the settings dialog (single tile in a normal window)
// ---------------------------------------------------------------------------
static bool g_previewOpen = false;

static LRESULT CALLBACK PreviewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        if (!g_tiles.empty()) MoveWindow(g_tiles[0]->hwnd, 0, 0, LOWORD(lp), HIWORD(lp), TRUE);
        return 0;
    case WM_TIMER:
        if (wp == 1) Tick();
        return 0;
    case WM_APP_DESTROYWND:
        if (IsWindow((HWND)wp)) DestroyWindow((HWND)wp);
        return 0;
    case WM_APP_SCANDONE: {
        ScanResult* sr = (ScanResult*)lp;
        if (sr->rs >= 0 && sr->rs < (int)g_rs.size()) { g_rs[sr->rs].files = std::move(sr->files); g_rs[sr->rs].ready = true; }
        for (Tile* t : g_tiles)
            if (t->rs < 0) t->retryPickAt = GetTickCount();
        delete sr;
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    case WM_CLOSE:
        g_previewOpen = false;
        PostMessageW(hwnd, WM_NULL, 0, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ShowSourcePreview(HWND owner, const Source& srcIn)
{
    static Source src;
    src = srcIn;
    g_saverMode = false;
    g_quitting = false;
    if (NeedsVlc(src.type) && !g_vlcInfo.loaded) VlcLoad(g_settings.vlcPath);
    if (!g_fetchSem) g_fetchSem = CreateSemaphoreW(nullptr, 6, 6, nullptr);
    RegisterClasses();
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.hInstance = g_hInst;
    wc.lpfnWndProc = PreviewProc;
    wc.lpszClassName = kPreviewClass;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);

    BuildRuntimeSources({ &src });
    g_tiles.clear();
    g_monitors.clear();
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int w = std::min(1280, sw * 2 / 3), h = w * 9 / 16 + 30;
    CreateFonts(sh * 2 / 3);
    g_captionH = std::max(22, h / 20);
    std::wstring title = Fmt(Tr(S_PREVIEW_TITLE), src.name.c_str());
    HWND wnd = CreateWindowExW(0, kPreviewClass, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                               (sw - w) / 2, (sh - h) / 2, w, h, owner, nullptr, g_hInst, nullptr);
    g_mainHwnd = wnd;
    RECT rc;
    GetClientRect(wnd, &rc);
    Tile* t = CreateTile(wnd, rc);
    t->retryPickAt = GetTickCount();
    StartScans();
    EnableWindow(owner, FALSE);
    ShowWindow(wnd, SW_SHOW);
    SetTimer(wnd, 1, 200, nullptr);
    g_previewOpen = true;

    MSG msg;
    while (g_previewOpen && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    KillTimer(wnd, 1);
    ShowWindow(wnd, SW_HIDE);
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    EndHold(t);
    ReleaseContent(t);
    // let the reaper stop the player before the window goes away (max. 5 s)
    DWORD until = GetTickCount() + 5000;
    while (!ReaperIdle() && (int)(until - GetTickCount()) > 0) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        Sleep(20);
    }
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    DestroyWindow(wnd);
    for (Tile* x : g_tiles) delete x;
    g_tiles.clear();
    g_rs.clear();
    g_mainHwnd = nullptr;
}

// ---------------------------------------------------------------------------
// Preview in the Windows screen saver settings (/p) - static picture, no network access
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MiniProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        int W = rc.right, H = rc.bottom, g = std::max(1, W / 100);
        int capH = std::max(6, H / 9);
        const COLORREF cols[4] = { RGB(40, 90, 150), RGB(60, 120, 70), RGB(150, 110, 40), RGB(110, 50, 120) };
        for (int i = 0; i < 4; ++i) {
            int x = i % 2, y = i / 2;
            RECT r{ x * W / 2 + (x ? g : 0), y * (H - capH) / 2 + (y ? g : 0), (x + 1) * W / 2 - (x ? 0 : g), (y + 1) * (H - capH) / 2 - (y ? 0 : g) };
            HBRUSH b = CreateSolidBrush(cols[i]);
            FillRect(dc, &r, b);
            DeleteObject(b);
            // play triangle / camera symbol
            int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, s = std::max(3, (int)(r.bottom - r.top) / 5);
            POINT tri[3] = { { cx - s / 2, cy - s }, { cx - s / 2, cy + s }, { cx + s, cy } };
            HBRUSH wb = CreateSolidBrush(RGB(235, 235, 235));
            HGDIOBJ ob = SelectObject(dc, wb);
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            Polygon(dc, tri, 3);
            SelectObject(dc, op);
            SelectObject(dc, ob);
            DeleteObject(wb);
        }
        RECT cap{ 0, H - capH, W, H };
        HFONT f = CreateFontW(-(capH * 70 / 100), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        HGDIOBJ of = SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(220, 220, 220));
        DrawTextW(dc, Tr(S_PREVIEW_TEXT), -1, &cap, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        DeleteObject(f);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int RunPreview(HWND parent)
{
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.hInstance = g_hInst;
    wc.lpfnWndProc = MiniProc;
    wc.lpszClassName = L"FSBVW_Mini";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    RECT rc;
    GetClientRect(parent, &rc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, rc.right, rc.bottom, parent, nullptr, g_hInst, nullptr);
    if (!w) return 1;
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
