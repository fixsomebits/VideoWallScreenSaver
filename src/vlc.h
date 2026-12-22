// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Dynamic loader for an installed libVLC 3.x (VLC is not shipped with the screen saver).
#pragma once
#include "common.h"
#include <cstdint>

struct libvlc_instance_t;
struct libvlc_media_t;
struct libvlc_media_player_t;

enum VlcState { VLC_NothingSpecial = 0, VLC_Opening, VLC_Buffering, VLC_Playing, VLC_Paused, VLC_Stopped, VLC_Ended, VLC_Error };

struct VlcApi {
    libvlc_instance_t*     (*libvlc_new)(int, const char* const*);
    void                   (*libvlc_release)(libvlc_instance_t*);
    const char*            (*libvlc_get_version)(void);
    libvlc_media_t*        (*libvlc_media_new_location)(libvlc_instance_t*, const char*);
    libvlc_media_t*        (*libvlc_media_new_path)(libvlc_instance_t*, const char*);
    void                   (*libvlc_media_add_option)(libvlc_media_t*, const char*);
    void                   (*libvlc_media_release)(libvlc_media_t*);
    libvlc_media_player_t* (*libvlc_media_player_new)(libvlc_instance_t*);
    void                   (*libvlc_media_player_set_media)(libvlc_media_player_t*, libvlc_media_t*);
    void                   (*libvlc_media_player_set_hwnd)(libvlc_media_player_t*, void*);
    int                    (*libvlc_media_player_play)(libvlc_media_player_t*);
    void                   (*libvlc_media_player_stop)(libvlc_media_player_t*);
    void                   (*libvlc_media_player_release)(libvlc_media_player_t*);
    int                    (*libvlc_media_player_get_state)(libvlc_media_player_t*);
    int64_t                (*libvlc_media_player_get_time)(libvlc_media_player_t*);
    int64_t                (*libvlc_media_player_get_length)(libvlc_media_player_t*);
    void                   (*libvlc_media_player_set_position)(libvlc_media_player_t*, float);
    void                   (*libvlc_audio_set_mute)(libvlc_media_player_t*, int);
    void                   (*libvlc_video_set_mouse_input)(libvlc_media_player_t*, unsigned);
    void                   (*libvlc_video_set_key_input)(libvlc_media_player_t*, unsigned);
    int                    (*libvlc_video_get_size)(libvlc_media_player_t*, unsigned, unsigned*, unsigned*); // optional
};

struct VlcInfo {
    bool found = false;        // a usable libvlc.dll with matching architecture was found
    bool loaded = false;       // libvlc loaded and instance created
    std::wstring dir;          // installation folder
    std::wstring version;      // e.g. "3.0.24 Vetinari"
    std::wstring wrongArchDir; // set if only a VLC with the wrong architecture was found
    std::wstring wrongArch;    // "32-Bit" / "64-Bit" / "ARM64"
    std::wstring error;
};

extern VlcApi g_vlc;
extern VlcInfo g_vlcInfo;
extern libvlc_instance_t* g_vlcInstance;

const wchar_t* ProcessArchName();
// Searches VLC (manual path first, then registry, then default folders). Does not load it.
VlcInfo VlcFind(const std::wstring& manualPath);
// Finds and loads libVLC and creates the global instance. Returns true on success.
bool VlcLoad(const std::wstring& manualPath);
