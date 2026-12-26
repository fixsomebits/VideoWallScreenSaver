// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// User interface strings (German / English).
#pragma once
#include "common.h"

#define STRINGS(X) \
    X(S_REGION_LOCAL,   L"Siegerland & Sauerland",                L"Siegerland & Sauerland (Germany)") \
    X(S_REGION_DE,      L"Deutschland",                           L"Germany") \
    X(S_REGION_ALPS,    L"Alpen (AT/IT/CH)",                      L"Alps (AT/IT/CH)") \
    X(S_REGION_NORTH,   L"Nord- und Mitteleuropa",                L"Northern and Central Europe") \
    X(S_REGION_NAM,     L"Nordamerika",                           L"North America") \
    X(S_REGION_VOLC,    L"Vulkane",                               L"Volcanoes") \
    X(S_REGION_SAM,     L"Südamerika",                            L"South America") \
    X(S_REGION_ASIA,    L"Asien",                                 L"Asia") \
    X(S_REGION_ANT,     L"Antarktis",                             L"Antarctica") \
    X(S_REGION_SPACE,   L"Weltraum & Erde",                       L"Space & Earth") \
    X(S_REGION_CUSTOM,  L"Eigene Quellen",                        L"Custom sources") \
    X(S_THEME_TOWN,     L"Stadt & Ort",                           L"Town & city") \
    X(S_THEME_MOUNT,    L"Berge",                                 L"Mountains") \
    X(S_THEME_SEA,      L"Meer & Seen",                           L"Sea & lakes") \
    X(S_THEME_NATURE,   L"Natur & Parks",                         L"Nature & parks") \
    X(S_THEME_VOLC,     L"Vulkane",                               L"Volcanoes") \
    X(S_THEME_ROAD,     L"Straßen",                               L"Roads") \
    X(S_THEME_SPACE,    L"Weltraum & Wetter",                     L"Space & weather") \
    X(S_THEME_POLAR,    L"Polarregionen",                         L"Polar regions") \
    X(S_THEME_OTHER,    L"Sonstiges",                             L"Other") \
    X(S_TYPE_IMAGE,     L"Webcam-Bild (JPEG/PNG, wird neu geladen)", L"Webcam image (JPEG/PNG, refreshed)") \
    X(S_TYPE_STREAM,    L"Videostream (HLS/HTTP/MJPEG)",          L"Video stream (HLS/HTTP/MJPEG)") \
    X(S_TYPE_RTSP,      L"RTSP-Kamera",                           L"RTSP camera") \
    X(S_TYPE_LOCAL,     L"Lokale Videos (Ordner oder Datei)",     L"Local videos (folder or file)") \
    X(S_TSHORT_IMAGE,   L"Bild",                                  L"Image") \
    X(S_TSHORT_STREAM,  L"Stream",                                L"Stream") \
    X(S_TSHORT_RTSP,    L"RTSP",                                  L"RTSP") \
    X(S_TSHORT_LOCAL,   L"Lokal",                                 L"Local") \
    X(S_MAIN_TITLE,     L"%s – Einstellungen",                    L"%s – Settings") \
    X(S_VLC_FOUND,      L"VLC %s gefunden: %s",                   L"VLC %s found: %s") \
    X(S_VLC_NOTFOUND,   L"VLC nicht gefunden. Videos, Streams und RTSP-Kameras benötigen den VLC media player (%s). Webcam-Bilder funktionieren auch ohne VLC.", \
                        L"VLC not found. Videos, streams and RTSP cameras need VLC media player (%s). Webcam images also work without VLC.") \
    X(S_VLC_WRONGARCH,  L"VLC wurde nur als %s-Version gefunden (%s). Der Bildschirmschoner benötigt die %s-Version von VLC – bitte diese installieren (%s). Webcam-Bilder funktionieren auch ohne VLC.", \
                        L"VLC was only found as %s version (%s). The screen saver needs the %s version of VLC – please install it (%s). Webcam images also work without VLC.") \
    X(S_VLC_LOADFAIL,   L"VLC gefunden, konnte aber nicht geladen werden (%s): %s", L"VLC found but could not be loaded (%s): %s") \
    X(S_BTN_DOWNLOAD,   L"VLC herunterladen",                     L"Download VLC") \
    X(S_BTN_SETTINGS,   L"Einstellungen…",                        L"Settings…") \
    X(S_FILTER,         L"Thema:",                                L"Theme:") \
    X(S_ALL_THEMES,     L"Alle Themen",                           L"All themes") \
    X(S_COL_NAME,       L"Name",                                  L"Name") \
    X(S_COL_TYPE,       L"Typ",                                   L"Type") \
    X(S_COL_THEME,      L"Thema",                                 L"Theme") \
    X(S_COL_INTERVAL,   L"Intervall",                             L"Interval") \
    X(S_COL_URL,        L"Adresse / Pfad",                        L"Address / path") \
    X(S_COL_OPERATOR,   L"Betreiber",                             L"Operator") \
    X(S_BTN_ADD,        L"Hinzufügen…",                           L"Add…") \
    X(S_BTN_EDIT,       L"Bearbeiten…",                           L"Edit…") \
    X(S_BTN_DELETE,     L"Entfernen",                             L"Remove") \
    X(S_BTN_PREVIEW,    L"Vorschau",                              L"Preview") \
    X(S_BTN_ALLON,      L"Alle an",                               L"All on") \
    X(S_BTN_ALLOFF,     L"Alle aus",                              L"All off") \
    X(S_BTN_GROUP,      L"Gruppe an/aus",                         L"Group on/off") \
    X(S_BTN_WEB,        L"Webseite",                              L"Website") \
    X(S_COUNT,          L"%d von %d Quellen aktiviert",           L"%d of %d sources enabled") \
    X(S_BTN_OK,             L"OK",                                    L"OK") \
    X(S_BTN_CANCEL,         L"Abbrechen",                             L"Cancel") \
    X(S_INFO_LINE,      L"%s %s – © 2026 Markus Debus\n<a>%s</a>", L"%s %s – © 2026 Markus Debus\n<a>%s</a>") \
    X(S_WARRANTY,       L"Dieses Programm wird OHNE JEDE GEWÄHR bereitgestellt. Freie Software unter GPL-3.0-or-later – siehe LICENSE und NOTICE.", \
                        L"This program comes with ABSOLUTELY NO WARRANTY. Free software under GPL-3.0-or-later – see LICENSE and NOTICE.") \
    X(S_MSG_BUILTIN_EDIT, L"Integrierte Quellen können nicht geändert werden.\nSoll eine bearbeitbare Kopie als eigene Quelle angelegt werden?", \
                        L"Built-in sources cannot be changed.\nCreate an editable copy as a custom source?") \
    X(S_MSG_BUILTIN_DEL, L"Integrierte Quellen können nicht entfernt werden – bitte stattdessen deaktivieren.", \
                        L"Built-in sources cannot be removed – please disable them instead.") \
    X(S_MSG_DELETE,     L"Quelle „%s“ entfernen?",                L"Remove source \"%s\"?") \
    X(S_MSG_NEED_VLC,   L"Für diese Quelle wird VLC benötigt, VLC wurde aber nicht gefunden.", L"This source needs VLC, but VLC was not found.") \
    X(S_MSG_CRYPT,      L"Die gespeicherten Zugangsdaten dieser Quelle konnten nicht entschlüsselt werden (anderer Benutzer oder PC?). Bitte Adresse, Benutzer und Passwort neu eingeben.", L"The stored credentials of this source could not be decrypted (other user or PC?). Please enter the address, user and password again.") \
    X(S_MSG_NAME_URL,   L"Bitte Name und Adresse bzw. Pfad angeben.", L"Please enter a name and an address or path.") \
    X(S_COPY_SUFFIX,    L" (Kopie)",                              L" (copy)") \
    X(S_SRC_TITLE_ADD,  L"Quelle hinzufügen",                     L"Add source") \
    X(S_SRC_TITLE_EDIT, L"Quelle bearbeiten",                     L"Edit source") \
    X(S_SRC_NAME,       L"Name:",                                 L"Name:") \
    X(S_SRC_TYPE,       L"Typ:",                                  L"Type:") \
    X(S_SRC_URL,        L"Adresse / Pfad:",                       L"Address / path:") \
    X(S_SRC_FOLDER,     L"Ordner…",                               L"Folder…") \
    X(S_SRC_FILE,       L"Datei…",                                L"File…") \
    X(S_SRC_THEME,      L"Thema:",                                L"Theme:") \
    X(S_SRC_INTERVAL,   L"Aktualisierung (Sek.):",                L"Refresh (sec.):") \
    X(S_SRC_USER,       L"Benutzer:",                             L"User:") \
    X(S_SRC_PASS,       L"Passwort:",                             L"Password:") \
    X(S_SRC_TCP,        L"RTSP über TCP (empfohlen)",             L"RTSP over TCP (recommended)") \
    X(S_SRC_RECURSIVE,  L"Unterordner einbeziehen",               L"Include subfolders") \
    X(S_HINT_IMAGE,     L"Direkte Adresse eines Bildes, z. B. https://…/bild.jpg. Das Bild wird im angegebenen Intervall neu geladen. Funktioniert ohne VLC.", \
                        L"Direct address of an image, e.g. https://…/image.jpg. The image is reloaded at the given interval. Works without VLC.") \
    X(S_HINT_STREAM,    L"Direkte Stream-Adresse, z. B. https://…/playlist.m3u8 oder http://…/video.mjpg. Webseiten mit eingebettetem Player funktionieren nicht.", \
                        L"Direct stream address, e.g. https://…/playlist.m3u8 or http://…/video.mjpg. Web pages with an embedded player do not work.") \
    X(S_HINT_RTSP,      L"Z. B. rtsp://192.168.1.64:554/Streaming/Channels/102 (Hikvision-Substream). Benutzer und Passwort werden verschlüsselt gespeichert (Windows DPAPI).", \
                        L"E.g. rtsp://192.168.1.64:554/Streaming/Channels/102 (Hikvision sub stream). User and password are stored encrypted (Windows DPAPI).") \
    X(S_HINT_LOCAL,     L"Ordner mit Videodateien (mp4, mkv, avi, mov, wmv, …) oder eine einzelne Videodatei.", \
                        L"Folder with video files (mp4, mkv, avi, mov, wmv, …) or a single video file.") \
    X(S_SET_TITLE,      L"Einstellungen",                         L"Settings") \
    X(S_SET_LAYOUT,     L"Aufteilung:",                           L"Layout:") \
    X(S_LAY_AUTO,       L"Automatisch",                           L"Automatic") \
    X(S_LAY_1,          L"1 Bild (Vollbild)",                     L"1 tile (full screen)") \
    X(S_LAY_4,          L"4 Bilder (2 × 2)",                      L"4 tiles (2 × 2)") \
    X(S_LAY_9,          L"9 Bilder (3 × 3)",                      L"9 tiles (3 × 3)") \
    X(S_LAY_2H,         L"2 Bilder nebeneinander",                L"2 tiles side by side") \
    X(S_LAY_16,         L"16 Bilder (4 × 4)",                     L"16 tiles (4 × 4)") \
    X(S_LAY_1P3,        L"1 groß + 3 klein (rechts)",             L"1 large + 3 small (right)") \
    X(S_LAY_1P4,        L"1 groß + 4 klein (unten)",              L"1 large + 4 small (below)") \
    X(S_LAY_1P5,        L"1 groß + 5 klein (rechts und unten)",   L"1 large + 5 small (right and below)") \
    X(S_LAY_1P7,        L"1 groß + 7 klein (rechts und unten)",   L"1 large + 7 small (right and below)") \
    X(S_LAY_2P3,        L"2 groß + 3 klein (unten)",              L"2 large + 3 small (below)") \
    X(S_SET_MONITORS,   L"Monitore:",                             L"Monitors:") \
    X(S_MON_ALL,        L"Alle Monitore",                         L"All monitors") \
    X(S_MON_PRIMARY,    L"Nur Hauptmonitor",                      L"Primary monitor only") \
    X(S_SET_SWITCH,     L"Wechsel nach (Sek.):",                  L"Switch after (sec.):") \
    X(S_SET_ORDER,      L"Reihenfolge:",                          L"Order:") \
    X(S_ORD_RANDOM,     L"Zufällig",                              L"Random") \
    X(S_ORD_SEQ,        L"Der Reihe nach",                        L"Sequential") \
    X(S_SET_CAPTIONS,   L"Beschriftung anzeigen (Name, Stand)",   L"Show captions (name, time stamp)") \
    X(S_SET_CROSSFADE,  L"Bilder weich überblenden",             L"Cross-fade still images") \
    X(S_SET_CLOCK,      L"Uhrzeit in der Beschriftung",           L"Show clock in caption") \
    X(S_SET_AUDIO,      L"Ton:",                                  L"Audio:") \
    X(S_AUD_MUTE,       L"Stumm",                                 L"Muted") \
    X(S_AUD_FIRST,      L"Ton der ersten Videokachel",            L"Audio of the first video tile") \
    X(S_SET_MAXVIDEO,   L"Max. Länge lokaler Videos (Sek., 0 = ganz):", L"Max. length of local videos (sec., 0 = full):") \
    X(S_SET_RNDSTART,   L"Lokale Videos an zufälliger Stelle starten", L"Start local videos at a random position") \
    X(S_SET_CACHE,      L"Netzwerk-Puffer (ms):",                 L"Network buffer (ms):") \
    X(S_SET_LANG,       L"Sprache:",                              L"Language:") \
    X(S_LANG_AUTO,      L"Automatisch",                           L"Automatic") \
    X(S_LANG_DE,        L"Deutsch",                               L"Deutsch") \
    X(S_LANG_EN,        L"English",                               L"English") \
    X(S_SET_LOG,        L"Logdatei schreiben",                    L"Write log file") \
    X(S_SET_OPENLOG,    L"Ordner öffnen",                         L"Open folder") \
    X(S_SET_VLCPATH,    L"VLC-Ordner (leer = automatisch suchen):", L"VLC folder (empty = search automatically):") \
    X(S_SET_BROWSE,     L"Durchsuchen…",                          L"Browse…") \
    X(S_SET_LANGNOTE,   L"Eine geänderte Sprache gilt ab dem nächsten Öffnen der Einstellungen.", L"A changed language applies the next time the settings are opened.") \
    X(S_NO_SOURCES,     L"Keine Quellen verfügbar.\nIn den Bildschirmschoner-Einstellungen Quellen aktivieren.", L"No sources available.\nEnable sources in the screen saver settings.") \
    X(S_NO_VLC_NOTICE,  L"VLC nicht gefunden – Video-, Stream- und RTSP-Quellen werden übersprungen.", L"VLC not found – video, stream and RTSP sources are skipped.") \
    X(S_LOADING,        L"Lade …",                                L"Loading …") \
    X(S_CONNECTING,     L"Verbinde …",                            L"Connecting …") \
    X(S_LIVE,           L"LIVE",                                  L"LIVE") \
    X(S_ASOF,           L"Stand %s",                              L"As of %s") \
    X(S_UNREACHABLE,    L"Nicht erreichbar",                      L"Unreachable") \
    X(S_NO_MORE,        L"Keine weitere Quelle verfügbar",        L"No further source available") \
    X(S_PREVIEW_TITLE,  L"Vorschau – %s",                         L"Preview – %s") \
    X(S_PREVIEW_TEXT,   L"Videos · Kameras · Webcams",            L"Videos · cameras · webcams")

#define X_ENUM(id, de, en) id,
enum StrId { STRINGS(X_ENUM) S__COUNT };
#undef X_ENUM

void LangInit(int setting); // 0 = auto, 1 = de, 2 = en
bool LangIsGerman();
const wchar_t* Tr(StrId id);
const wchar_t* RegionName(Region r);
const wchar_t* ThemeName(Theme t);
const wchar_t* TypeName(SourceType t, bool shortName);
