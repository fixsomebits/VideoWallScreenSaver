// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
#include "lang.h"

#define X_DE(id, de, en) de,
#define X_EN(id, de, en) en,
static const wchar_t* const s_de[] = { STRINGS(X_DE) };
static const wchar_t* const s_en[] = { STRINGS(X_EN) };
#undef X_DE
#undef X_EN

static bool s_german = true;

void LangInit(int setting)
{
    if (setting == 1) s_german = true;
    else if (setting == 2) s_german = false;
    else s_german = (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN);
}

bool LangIsGerman() { return s_german; }

const wchar_t* Tr(StrId id)
{
    if (id < 0 || id >= S__COUNT) return L"";
    return s_german ? s_de[id] : s_en[id];
}

const wchar_t* RegionName(Region r)
{
    static const StrId ids[R_COUNT] = { S_REGION_LOCAL, S_REGION_DE, S_REGION_ALPS, S_REGION_NORTH, S_REGION_NAM,
                                        S_REGION_VOLC, S_REGION_SAM, S_REGION_ASIA, S_REGION_ANT, S_REGION_SPACE, S_REGION_CUSTOM };
    return (r >= 0 && r < R_COUNT) ? Tr(ids[r]) : L"";
}

const wchar_t* ThemeName(Theme t)
{
    static const StrId ids[T_COUNT] = { S_THEME_TOWN, S_THEME_MOUNT, S_THEME_SEA, S_THEME_NATURE, S_THEME_VOLC,
                                        S_THEME_ROAD, S_THEME_SPACE, S_THEME_POLAR, S_THEME_OTHER };
    return (t >= 0 && t < T_COUNT) ? Tr(ids[t]) : L"";
}

const wchar_t* TypeName(SourceType t, bool shortName)
{
    switch (t) {
    case SourceType::Image:  return Tr(shortName ? S_TSHORT_IMAGE  : S_TYPE_IMAGE);
    case SourceType::Stream: return Tr(shortName ? S_TSHORT_STREAM : S_TYPE_STREAM);
    case SourceType::Rtsp:   return Tr(shortName ? S_TSHORT_RTSP   : S_TYPE_RTSP);
    case SourceType::Local:  return Tr(shortName ? S_TSHORT_LOCAL  : S_TYPE_LOCAL);
    }
    return L"";
}
