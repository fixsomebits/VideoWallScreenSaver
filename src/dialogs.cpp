// SPDX-License-Identifier: GPL-3.0-or-later
// VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
// Settings dialogs.
#include "common.h"
#include "lang.h"
#include "vlc.h"
#include "resource.h"
#include <shobjidl.h>
#include <shellapi.h>
#include <algorithm>

static std::vector<Source> s_work;
static Settings s_workSet;
static bool s_filling = false;
static int s_filter = -1;   // -1 = all themes

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::wstring GetText(HWND dlg, int id)
{
    HWND h = GetDlgItem(dlg, id);
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    // trim
    while (!s.empty() && iswspace(s.back())) s.pop_back();
    size_t p = 0;
    while (p < s.size() && iswspace(s[p])) ++p;
    return s.substr(p);
}

// without trimming (passwords may start or end with spaces)
static std::wstring GetTextRaw(HWND dlg, int id)
{
    HWND h = GetDlgItem(dlg, id);
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    return s;
}

static void SetText(HWND dlg, int id, const std::wstring& s) { SetDlgItemTextW(dlg, id, s.c_str()); }

static int GetInt(HWND dlg, int id, int def, int lo, int hi)
{
    BOOL ok = FALSE;
    int v = (int)GetDlgItemInt(dlg, id, &ok, FALSE);
    if (!ok) v = def;
    return std::min(hi, std::max(lo, v));
}

static void ComboAdd(HWND dlg, int id, const wchar_t* text) { SendDlgItemMessageW(dlg, id, CB_ADDSTRING, 0, (LPARAM)text); }
static void ComboSel(HWND dlg, int id, int i) { SendDlgItemMessageW(dlg, id, CB_SETCURSEL, i, 0); }
static int ComboGet(HWND dlg, int id) { return (int)SendDlgItemMessageW(dlg, id, CB_GETCURSEL, 0, 0); }
static void Check(HWND dlg, int id, bool v) { CheckDlgButton(dlg, id, v ? BST_CHECKED : BST_UNCHECKED); }
static bool Checked(HWND dlg, int id) { return IsDlgButtonChecked(dlg, id) == BST_CHECKED; }

static void OpenUrl(HWND owner, const std::wstring& url)
{
    if (!url.empty()) ShellExecuteW(owner, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static std::wstring PickPath(HWND owner, bool folder, const std::wstring& initial)
{
    std::wstring result;
    IFileOpenDialog* fd = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fd)))) return result;
    DWORD opts = 0;
    fd->GetOptions(&opts);
    fd->SetOptions(opts | FOS_FORCEFILESYSTEM | (folder ? FOS_PICKFOLDERS : 0));
    if (!folder) {
        COMDLG_FILTERSPEC spec[2] = {
            { L"Video", L"*.mp4;*.m4v;*.mkv;*.avi;*.mov;*.wmv;*.mpg;*.mpeg;*.ts;*.m2ts;*.mts;*.webm;*.flv;*.3gp;*.ogv;*.vob" },
            { L"*.*", L"*.*" } };
        fd->SetFileTypes(2, spec);
    }
    if (!initial.empty()) {
        IShellItem* si = nullptr;
        std::wstring dir = initial;
        if (!folder) {
            size_t p = dir.find_last_of(L'\\');
            if (p != std::wstring::npos) dir.resize(p);
        }
        if (SUCCEEDED(SHCreateItemFromParsingName(dir.c_str(), nullptr, IID_PPV_ARGS(&si)))) {
            fd->SetFolder(si);
            si->Release();
        }
    }
    if (SUCCEEDED(fd->Show(owner))) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(fd->GetResult(&si))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
                result = p;
                CoTaskMemFree(p);
            }
            si->Release();
        }
    }
    fd->Release();
    return result;
}

static std::wstring FileVersion(const std::wstring& file)
{
    DWORD h = 0;
    DWORD n = GetFileVersionInfoSizeW(file.c_str(), &h);
    if (!n) return L"";
    std::vector<BYTE> buf(n);
    if (!GetFileVersionInfoW(file.c_str(), 0, n, buf.data())) return L"";
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\", (void**)&fi, &len) || !fi) return L"";
    return Fmt(L"%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS));
}

static std::wstring VlcStatusText(const std::wstring& manual)
{
    VlcInfo vi = VlcFind(manual);
    if (vi.found) return Fmt(Tr(S_VLC_FOUND), FileVersion(vi.dir + L"\\libvlc.dll").c_str(), vi.dir.c_str());
    if (!vi.wrongArchDir.empty())
        return Fmt(Tr(S_VLC_WRONGARCH), vi.wrongArch.c_str(), vi.wrongArchDir.c_str(), ProcessArchName(), VLC_URL);
    return Fmt(Tr(S_VLC_NOTFOUND), VLC_URL);
}

// ---------------------------------------------------------------------------
// Source dialog
// ---------------------------------------------------------------------------
// Arranges the source dialog from top to bottom and shows only the fields of the selected type:
//   Name, Type, Address (+ hint below it, + Folder/File buttons), Theme, [Refresh], [User, Password, TCP],
//   [Subfolders], OK/Cancel. New sources are enabled; the check box in the list switches them on/off. The dialog height follows the content.
static void UpdateSourceUi(HWND dlg, bool center = false)
{
    SourceType t = (SourceType)std::max(0, ComboGet(dlg, IDC_S_TYPE));
    StrId hint = t == SourceType::Image ? S_HINT_IMAGE : t == SourceType::Stream ? S_HINT_STREAM : t == SourceType::Rtsp ? S_HINT_RTSP : S_HINT_LOCAL;
    SetText(dlg, IDC_S_HINT, Tr(hint));

    auto dlu = [&](int x, int y) { RECT r{ 0, 0, x, y }; MapDialogRect(dlg, &r); return POINT{ r.right, r.bottom }; };
    auto show = [&](int id, bool v) { ShowWindow(GetDlgItem(dlg, id), v ? SW_SHOW : SW_HIDE); };
    auto place = [&](int id, int x, int y, int w, int h) {
        SetWindowPos(GetDlgItem(dlg, id), nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    };
    const POINT lblX = dlu(7, 0), ctlX = dlu(90, 0), ctlW = dlu(213, 0), lblW = dlu(80, 0);
    const int editH = dlu(0, 13).y, lblH = dlu(0, 10).y, lblOff = dlu(0, 2).y;
    const int rowStep = dlu(0, 18).y, chkStep = dlu(0, 14).y, gap = dlu(0, 6).y;
    int y = dlu(0, 7).y;

    auto row = [&](int lbl, int ctl, int w, int dropH = 0) {
        show(lbl, true); show(ctl, true);
        place(lbl, lblX.x, y + lblOff, lblW.x, lblH);
        place(ctl, ctlX.x, y, w, dropH ? dropH : editH);
        y += rowStep;
    };
    auto hideRow = [&](int lbl, int ctl) { show(lbl, false); show(ctl, false); };

    row(IDC_S_NAMELBL, IDC_S_NAME, ctlW.x);
    row(IDC_S_TYPELBL, IDC_S_TYPE, ctlW.x, dlu(0, 100).y);
    row(IDC_S_URLLBL, IDC_S_URL, ctlW.x);

    // hint directly below the address, height measured from the text
    {
        y -= dlu(0, 3).y;
        HWND h = GetDlgItem(dlg, IDC_S_HINT);
        HDC dc = GetDC(h);
        HGDIOBJ of = SelectObject(dc, (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
        // measured a little narrower than the control, so the static never needs more lines than measured
        int hintW = ctlW.x - dlu(8, 0).x;
        RECT r{ 0, 0, hintW, 0 };
        DrawTextW(dc, Tr(hint), -1, &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
        SelectObject(dc, of);
        ReleaseDC(h, dc);
        place(IDC_S_HINT, ctlX.x, y, hintW, r.bottom);
        y += r.bottom + gap;
    }

    bool local = t == SourceType::Local;
    show(IDC_S_FOLDER, local);
    show(IDC_S_FILE, local);
    if (local) {
        place(IDC_S_FOLDER, ctlX.x, y - dlu(0, 3).y, dlu(60, 0).x, editH);
        place(IDC_S_FILE, ctlX.x + dlu(64, 0).x, y - dlu(0, 3).y, dlu(60, 0).x, editH);
        y += rowStep;
    }

    row(IDC_S_THEMELBL, IDC_S_THEME, dlu(120, 0).x, dlu(0, 140).y);

    if (t == SourceType::Image) row(IDC_S_INTLBL, IDC_S_INTERVAL, dlu(45, 0).x);
    else hideRow(IDC_S_INTLBL, IDC_S_INTERVAL);

    bool rtsp = t == SourceType::Rtsp;
    if (rtsp) {
        row(IDC_S_USERLBL, IDC_S_USER, dlu(120, 0).x);
        row(IDC_S_PASSLBL, IDC_S_PASS, dlu(120, 0).x);
    } else {
        hideRow(IDC_S_USERLBL, IDC_S_USER);
        hideRow(IDC_S_PASSLBL, IDC_S_PASS);
    }
    show(IDC_S_TCP, rtsp);
    if (rtsp) { place(IDC_S_TCP, ctlX.x, y, ctlW.x, lblH); y += chkStep; }
    show(IDC_S_RECURSIVE, local);
    if (local) { place(IDC_S_RECURSIVE, ctlX.x, y, ctlW.x, lblH); y += chkStep; }
    y += gap;

    // buttons right-aligned at the bottom
    const POINT bt = dlu(53, 15);
    RECT rcClient;
    GetClientRect(dlg, &rcClient);
    int right = rcClient.right - dlu(7, 0).x;
    place(IDCANCEL, right - bt.x, y, bt.x, bt.y);
    place(IDOK, right - bt.x - dlu(5, 0).x - bt.x, y, bt.x, bt.y);
    y += bt.y + dlu(0, 7).y;

    // adapt the dialog height
    RECT wr{ 0, 0, rcClient.right, y };
    AdjustWindowRectEx(&wr, (DWORD)GetWindowLongW(dlg, GWL_STYLE), FALSE, (DWORD)GetWindowLongW(dlg, GWL_EXSTYLE));
    RECT cur;
    GetWindowRect(dlg, &cur);
    int w = wr.right - wr.left, h = wr.bottom - wr.top;
    int x = cur.left, top = cur.top;
    if (center) {
        RECT ref;
        HWND owner = GetWindow(dlg, GW_OWNER);
        if (owner) GetWindowRect(owner, &ref);
        else SystemParametersInfoW(SPI_GETWORKAREA, 0, &ref, 0);
        x = ref.left + ((ref.right - ref.left) - w) / 2;
        top = ref.top + ((ref.bottom - ref.top) - h) / 2;
    }
    SetWindowPos(dlg, nullptr, x, top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(dlg, nullptr, TRUE);
}

static INT_PTR CALLBACK SourceDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    Source* s = (Source*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp == GetDlgItem(dlg, IDC_S_HINT)) {
            HDC dc = (HDC)wp;
            SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
            SetBkMode(dc, TRANSPARENT);
            return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
        }
        break;
    case WM_INITDIALOG: {
        s = (Source*)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)s);
        SetWindowTextW(dlg, Tr(s->name.empty() ? S_SRC_TITLE_ADD : S_SRC_TITLE_EDIT));
        SetText(dlg, IDC_S_NAMELBL, Tr(S_SRC_NAME));
        SetText(dlg, IDC_S_TYPELBL, Tr(S_SRC_TYPE));
        SetText(dlg, IDC_S_URLLBL, Tr(S_SRC_URL));
        SetText(dlg, IDC_S_FOLDER, Tr(S_SRC_FOLDER));
        SetText(dlg, IDC_S_FILE, Tr(S_SRC_FILE));
        SetText(dlg, IDC_S_THEMELBL, Tr(S_SRC_THEME));
        SetText(dlg, IDC_S_INTLBL, Tr(S_SRC_INTERVAL));
        SetText(dlg, IDC_S_USERLBL, Tr(S_SRC_USER));
        SetText(dlg, IDC_S_PASSLBL, Tr(S_SRC_PASS));
        SetText(dlg, IDC_S_TCP, Tr(S_SRC_TCP));
        SetText(dlg, IDC_S_RECURSIVE, Tr(S_SRC_RECURSIVE));
        SetText(dlg, IDOK, Tr(S_BTN_OK));
        SetText(dlg, IDCANCEL, Tr(S_BTN_CANCEL));
        for (int i = 0; i < 4; ++i) ComboAdd(dlg, IDC_S_TYPE, TypeName((SourceType)i, false));
        for (int i = 0; i < T_COUNT; ++i) ComboAdd(dlg, IDC_S_THEME, ThemeName((Theme)i));
        SetText(dlg, IDC_S_NAME, s->name);
        ComboSel(dlg, IDC_S_TYPE, (int)s->type);
        SetText(dlg, IDC_S_URL, s->url);
        ComboSel(dlg, IDC_S_THEME, (int)s->theme);
        SetDlgItemInt(dlg, IDC_S_INTERVAL, s->interval, FALSE);
        SetText(dlg, IDC_S_USER, s->user);
        SetText(dlg, IDC_S_PASS, s->password);
        Check(dlg, IDC_S_TCP, s->rtspTcp);
        Check(dlg, IDC_S_RECURSIVE, s->recursive);
        SendDlgItemMessageW(dlg, IDC_S_URL, EM_SETLIMITTEXT, 2048, 0);
        UpdateSourceUi(dlg, true);
        if (s->cryptFailed) PostMessageW(dlg, WM_APP + 7, 0, 0);   // hint once the dialog is visible
        return TRUE;
    }
    case WM_APP + 7:
        MessageBoxW(dlg, Tr(S_MSG_CRYPT), APP_DISPLAY, MB_ICONWARNING);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_S_TYPE:
            if (HIWORD(wp) == CBN_SELCHANGE) UpdateSourceUi(dlg);
            break;
        case IDC_S_FOLDER:
        case IDC_S_FILE: {
            std::wstring p = PickPath(dlg, LOWORD(wp) == IDC_S_FOLDER, GetText(dlg, IDC_S_URL));
            if (!p.empty()) {
                SetText(dlg, IDC_S_URL, p);
                if (GetText(dlg, IDC_S_NAME).empty()) {
                    size_t k = p.find_last_of(L'\\');
                    SetText(dlg, IDC_S_NAME, k == std::wstring::npos ? p : p.substr(k + 1));
                }
            }
            break;
        }
        case IDOK: {
            std::wstring name = GetText(dlg, IDC_S_NAME), url = GetText(dlg, IDC_S_URL);
            if (name.empty() || url.empty()) {
                MessageBoxW(dlg, Tr(S_MSG_NAME_URL), APP_DISPLAY, MB_ICONWARNING);
                return TRUE;
            }
            std::wstring user = GetTextRaw(dlg, IDC_S_USER), pass = GetTextRaw(dlg, IDC_S_PASS);
            if (s->cryptFailed && (url != s->url || !user.empty() || !pass.empty()))
                s->cryptFailed = false;   // new credentials entered: store them, drop the old blobs
            s->name = name;
            s->url = url;
            s->type = (SourceType)std::max(0, ComboGet(dlg, IDC_S_TYPE));
            s->theme = (Theme)std::max(0, ComboGet(dlg, IDC_S_THEME));
            s->interval = GetInt(dlg, IDC_S_INTERVAL, 300, 10, 86400);
            if (!s->cryptFailed) {
                s->user = user;
                s->password = pass;
            }
            s->rtspTcp = Checked(dlg, IDC_S_TCP);
            s->recursive = Checked(dlg, IDC_S_RECURSIVE);
            if (NeedsVlc(s->type) && !VlcFind(s_workSet.vlcPath).found)
                MessageBoxW(dlg, Tr(S_MSG_NEED_VLC), APP_DISPLAY, MB_ICONINFORMATION);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Settings dialog
// ---------------------------------------------------------------------------
// order of the layouts in the combo box
static const struct { int id; StrId text; } kLayouts[] = {
    { LAY_AUTO, S_LAY_AUTO }, { LAY_1, S_LAY_1 }, { LAY_2H, S_LAY_2H }, { LAY_2X2, S_LAY_4 }, { LAY_3X3, S_LAY_9 },
    { LAY_4X4, S_LAY_16 }, { LAY_1P3, S_LAY_1P3 }, { LAY_1P4, S_LAY_1P4 }, { LAY_1P5, S_LAY_1P5 },
    { LAY_1P7, S_LAY_1P7 }, { LAY_2P3, S_LAY_2P3 } };
static const int kLayoutCount = (int)(sizeof(kLayouts) / sizeof(kLayouts[0]));

static int SelectedLayout(HWND dlg)
{
    int i = ComboGet(dlg, IDC_G_LAYOUT);
    return (i >= 0 && i < kLayoutCount) ? kLayouts[i].id : LAY_AUTO;
}

// small sketch of the selected layout (16:9 screen); "automatic" shows 2 x 2
static void DrawLayoutPreview(const DRAWITEMSTRUCT* di, int id)
{
    HDC dc = di->hDC;
    RECT rc = di->rcItem;
    FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    int sw = w, sh = w * 9 / 16;
    if (sh > h) { sh = h; sw = h * 16 / 9; }
    RECT scr{ rc.left + (w - sw) / 2, rc.top + (h - sh) / 2, 0, 0 };
    scr.right = scr.left + sw;
    scr.bottom = scr.top + sh;
    HBRUSH frame = CreateSolidBrush(RGB(40, 40, 44));
    FillRect(dc, &scr, frame);
    DeleteObject(frame);
    LayoutDef L = GetLayout(id == LAY_AUTO ? LAY_2X2 : id);
    for (size_t i = 0; i < L.cells.size(); ++i) {
        const LayoutCell& c = L.cells[i];
        RECT r{ scr.left + c.x * sw / L.cols + 1, scr.top + c.y * sh / L.rows + 1,
                scr.left + (c.x + c.w) * sw / L.cols - 1, scr.top + (c.y + c.h) * sh / L.rows - 1 };
        HBRUSH b = CreateSolidBrush(i == 0 && L.cells.size() > 1 && c.w * c.h > 1 ? RGB(80, 150, 225) : RGB(70, 105, 160));
        FillRect(dc, &r, b);
        DeleteObject(b);
    }
}
static INT_PTR CALLBACK SettingsDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    Settings* st = (Settings*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_DRAWITEM:
        if (wp == IDC_G_LAYOUTPREV) { DrawLayoutPreview((const DRAWITEMSTRUCT*)lp, SelectedLayout(dlg)); return TRUE; }
        break;
    case WM_INITDIALOG:
        st = (Settings*)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)st);
        SetWindowTextW(dlg, Tr(S_SET_TITLE));
        SetText(dlg, IDC_G_LAYOUTLBL, Tr(S_SET_LAYOUT));
        SetText(dlg, IDC_G_MONLBL, Tr(S_SET_MONITORS));
        SetText(dlg, IDC_G_SWITCHLBL, Tr(S_SET_SWITCH));
        SetText(dlg, IDC_G_ORDERLBL, Tr(S_SET_ORDER));
        SetText(dlg, IDC_G_CAPTIONS, Tr(S_SET_CAPTIONS));
        SetText(dlg, IDC_G_CLOCK, Tr(S_SET_CLOCK));
        SetText(dlg, IDC_G_CROSSFADE, Tr(S_SET_CROSSFADE));
        SetText(dlg, IDC_G_AUDIOLBL, Tr(S_SET_AUDIO));
        SetText(dlg, IDC_G_MAXVIDLBL, Tr(S_SET_MAXVIDEO));
        SetText(dlg, IDC_G_RNDSTART, Tr(S_SET_RNDSTART));
        SetText(dlg, IDC_G_CACHELBL, Tr(S_SET_CACHE));
        SetText(dlg, IDC_G_LANGLBL, Tr(S_SET_LANG));
        SetText(dlg, IDC_G_LANGNOTE, Tr(S_SET_LANGNOTE));
        SetText(dlg, IDC_G_LOG, Tr(S_SET_LOG));
        SetText(dlg, IDC_G_OPENLOG, Tr(S_SET_OPENLOG));
        SetText(dlg, IDC_G_VLCLBL, Tr(S_SET_VLCPATH));
        SetText(dlg, IDC_G_BROWSE, Tr(S_SET_BROWSE));
        SetText(dlg, IDOK, Tr(S_BTN_OK));
        SetText(dlg, IDCANCEL, Tr(S_BTN_CANCEL));
        for (int i = 0; i < kLayoutCount; ++i) ComboAdd(dlg, IDC_G_LAYOUT, Tr(kLayouts[i].text));
        ComboAdd(dlg, IDC_G_MONITORS, Tr(S_MON_ALL)); ComboAdd(dlg, IDC_G_MONITORS, Tr(S_MON_PRIMARY));
        ComboAdd(dlg, IDC_G_ORDER, Tr(S_ORD_RANDOM)); ComboAdd(dlg, IDC_G_ORDER, Tr(S_ORD_SEQ));
        ComboAdd(dlg, IDC_G_AUDIO, Tr(S_AUD_MUTE));   ComboAdd(dlg, IDC_G_AUDIO, Tr(S_AUD_FIRST));
        ComboAdd(dlg, IDC_G_LANG, Tr(S_LANG_AUTO));   ComboAdd(dlg, IDC_G_LANG, Tr(S_LANG_DE)); ComboAdd(dlg, IDC_G_LANG, Tr(S_LANG_EN));
        for (int i = 0; i < kLayoutCount; ++i)
            if (kLayouts[i].id == st->layout) ComboSel(dlg, IDC_G_LAYOUT, i);
        ComboSel(dlg, IDC_G_MONITORS, st->monitors);
        ComboSel(dlg, IDC_G_ORDER, st->order);
        ComboSel(dlg, IDC_G_AUDIO, st->audio);
        ComboSel(dlg, IDC_G_LANG, st->language);
        SetDlgItemInt(dlg, IDC_G_SWITCH, st->switchSec, FALSE);
        SetDlgItemInt(dlg, IDC_G_MAXVIDEO, st->maxVideoSec, FALSE);
        SetDlgItemInt(dlg, IDC_G_CACHE, st->cacheMs, FALSE);
        Check(dlg, IDC_G_CAPTIONS, st->captions);
        Check(dlg, IDC_G_CLOCK, st->clock);
        Check(dlg, IDC_G_CROSSFADE, st->crossfade);
        Check(dlg, IDC_G_RNDSTART, st->randomStart);
        Check(dlg, IDC_G_LOG, st->log);
        SetText(dlg, IDC_G_VLCPATH, st->vlcPath);
        SetText(dlg, IDC_G_VLCSTATUS, VlcStatusText(st->vlcPath));
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_G_LAYOUT:
            if (HIWORD(wp) == CBN_SELCHANGE) InvalidateRect(GetDlgItem(dlg, IDC_G_LAYOUTPREV), nullptr, TRUE);
            break;
        case IDC_G_VLCPATH:
            if (HIWORD(wp) == EN_CHANGE) SetText(dlg, IDC_G_VLCSTATUS, VlcStatusText(GetText(dlg, IDC_G_VLCPATH)));
            break;
        case IDC_G_BROWSE: {
            std::wstring p = PickPath(dlg, true, GetText(dlg, IDC_G_VLCPATH));
            if (!p.empty()) SetText(dlg, IDC_G_VLCPATH, p);
            break;
        }
        case IDC_G_OPENLOG:
            ShellExecuteW(dlg, L"open", AppDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case IDOK:
            st->layout = SelectedLayout(dlg);
            st->monitors = std::max(0, ComboGet(dlg, IDC_G_MONITORS));
            st->order = std::max(0, ComboGet(dlg, IDC_G_ORDER));
            st->audio = std::max(0, ComboGet(dlg, IDC_G_AUDIO));
            st->language = std::max(0, ComboGet(dlg, IDC_G_LANG));
            st->switchSec = GetInt(dlg, IDC_G_SWITCH, 30, 5, 86400);
            st->maxVideoSec = GetInt(dlg, IDC_G_MAXVIDEO, 300, 0, 86400);
            st->cacheMs = GetInt(dlg, IDC_G_CACHE, 1000, 100, 10000);
            st->captions = Checked(dlg, IDC_G_CAPTIONS);
            st->clock = Checked(dlg, IDC_G_CLOCK);
            st->crossfade = Checked(dlg, IDC_G_CROSSFADE);
            st->randomStart = Checked(dlg, IDC_G_RNDSTART);
            st->log = Checked(dlg, IDC_G_LOG);
            st->vlcPath = GetText(dlg, IDC_G_VLCPATH);
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Main dialog
// ---------------------------------------------------------------------------
static int SelectedSource(HWND dlg)
{
    HWND lv = GetDlgItem(dlg, IDC_LIST);
    int i = ListView_GetNextItem(lv, -1, LVNI_SELECTED);
    if (i < 0) return -1;
    LVITEMW it{};
    it.mask = LVIF_PARAM;
    it.iItem = i;
    ListView_GetItem(lv, &it);
    return (int)it.lParam;
}

static bool MatchesFilter(const Source& s) { return s_filter < 0 || (int)s.theme == s_filter; }

static void UpdateCount(HWND dlg)
{
    int on = 0;
    for (const Source& s : s_work) on += s.enabled ? 1 : 0;
    SetText(dlg, IDC_COUNT, Fmt(Tr(S_COUNT), on, (int)s_work.size()));
}

static void FillList(HWND dlg, int selectSource = -1)
{
    HWND lv = GetDlgItem(dlg, IDC_LIST);
    s_filling = true;
    SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(lv);
    ListView_RemoveAllGroups(lv);
    for (int r = 0; r < R_COUNT; ++r) {
        bool any = false;
        for (const Source& s : s_work) if (s.region == r && MatchesFilter(s)) { any = true; break; }
        if (!any) continue;
        std::wstring hdr = RegionName((Region)r);
        LVGROUP g{};
        g.cbSize = sizeof(g);
        g.mask = LVGF_HEADER | LVGF_GROUPID;
        g.pszHeader = &hdr[0];
        g.iGroupId = r;
        ListView_InsertGroup(lv, -1, &g);
    }
    int row = 0, selRow = -1;
    for (int r = 0; r < R_COUNT; ++r) {
        for (int i = 0; i < (int)s_work.size(); ++i) {
            const Source& s = s_work[i];
            if (s.region != r || !MatchesFilter(s)) continue;
            LVITEMW it{};
            it.mask = LVIF_TEXT | LVIF_PARAM | LVIF_GROUPID;
            it.iItem = row;
            it.pszText = (LPWSTR)s.name.c_str();
            it.lParam = i;
            it.iGroupId = r;
            int idx = ListView_InsertItem(lv, &it);
            ListView_SetItemText(lv, idx, 1, (LPWSTR)TypeName(s.type, true));
            ListView_SetItemText(lv, idx, 2, (LPWSTR)ThemeName(s.theme));
            std::wstring iv = s.type == SourceType::Image ? Fmt(L"%d s", s.interval) : std::wstring(L"–");
            ListView_SetItemText(lv, idx, 3, &iv[0]);
            std::wstring url = MaskUrl(s.url);   // never show credentials embedded in a URL
            ListView_SetItemText(lv, idx, 4, &url[0]);
            ListView_SetItemText(lv, idx, 5, (LPWSTR)s.operatorName.c_str());
            ListView_SetCheckState(lv, idx, s.enabled);
            if (i == selectSource) selRow = idx;
            ++row;
        }
    }
    SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
    if (selRow >= 0) {
        ListView_SetItemState(lv, selRow, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(lv, selRow, FALSE);
    }
    s_filling = false;
    UpdateCount(dlg);
}

static void UpdateButtons(HWND dlg)
{
    int i = SelectedSource(dlg);
    bool sel = i >= 0;
    EnableWindow(GetDlgItem(dlg, IDC_EDIT), sel);
    EnableWindow(GetDlgItem(dlg, IDC_DELETE), sel && !s_work[i].builtin);
    EnableWindow(GetDlgItem(dlg, IDC_PREVIEW), sel);
    EnableWindow(GetDlgItem(dlg, IDC_GROUP), sel);
    EnableWindow(GetDlgItem(dlg, IDC_WEB), sel && !s_work[i].infoUrl.empty());
}

static void EditSelected(HWND dlg)
{
    int i = SelectedSource(dlg);
    if (i < 0) return;
    if (s_work[i].builtin) {
        if (MessageBoxW(dlg, Tr(S_MSG_BUILTIN_EDIT), APP_DISPLAY, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        Source c = s_work[i];
        c.builtin = false;
        c.region = R_CUSTOM;
        c.id = L"custom-new";
        c.name += Tr(S_COPY_SUFFIX);
        c.enabled = true;
        if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SOURCE), dlg, SourceDlgProc, (LPARAM)&c) == IDOK) {
            s_work.push_back(c);
            FillList(dlg, (int)s_work.size() - 1);
        }
        return;
    }
    Source c = s_work[i];
    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SOURCE), dlg, SourceDlgProc, (LPARAM)&c) == IDOK) {
        s_work[i] = c;
        FillList(dlg, i);
    }
}

static void InitMainDialog(HWND dlg)
{
    SetWindowTextW(dlg, Fmt(Tr(S_MAIN_TITLE), APP_DISPLAY).c_str());
    HICON ic = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    HICON icb = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)ic);
    SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)icb);
    SetText(dlg, IDC_DOWNLOAD, Tr(S_BTN_DOWNLOAD));
    SetText(dlg, IDC_SETTINGS, Tr(S_BTN_SETTINGS));
    SetText(dlg, IDC_FILTERLBL, Tr(S_FILTER));
    SetText(dlg, IDC_ADD, Tr(S_BTN_ADD));
    SetText(dlg, IDC_EDIT, Tr(S_BTN_EDIT));
    SetText(dlg, IDC_DELETE, Tr(S_BTN_DELETE));
    SetText(dlg, IDC_PREVIEW, Tr(S_BTN_PREVIEW));
    SetText(dlg, IDC_ALLON, Tr(S_BTN_ALLON));
    SetText(dlg, IDC_ALLOFF, Tr(S_BTN_ALLOFF));
    SetText(dlg, IDC_GROUP, Tr(S_BTN_GROUP));
    SetText(dlg, IDC_WEB, Tr(S_BTN_WEB));
    SetText(dlg, IDOK, Tr(S_BTN_OK));
    SetText(dlg, IDCANCEL, Tr(S_BTN_CANCEL));
    SetText(dlg, IDC_INFO, Fmt(Tr(S_INFO_LINE), APP_DISPLAY, APP_VERSION, APP_URL_SHORT));
    SetText(dlg, IDC_WARRANTY, Tr(S_WARRANTY));
    SetText(dlg, IDC_VLCSTATUS, VlcStatusText(s_workSet.vlcPath));

    ComboAdd(dlg, IDC_FILTER, Tr(S_ALL_THEMES));
    for (int t = 0; t < T_COUNT; ++t) ComboAdd(dlg, IDC_FILTER, ThemeName((Theme)t));
    ComboSel(dlg, IDC_FILTER, 0);

    HWND lv = GetDlgItem(dlg, IDC_LIST);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    RECT rc;
    GetClientRect(lv, &rc);
    int w = rc.right - GetSystemMetrics(SM_CXVSCROLL);
    struct { StrId id; int pct; } cols[] = { { S_COL_NAME, 40 }, { S_COL_TYPE, 9 }, { S_COL_THEME, 15 }, { S_COL_INTERVAL, 9 },
                                            { S_COL_URL, 45 }, { S_COL_OPERATOR, 25 } };
    for (int c = 0; c < 6; ++c) {
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.pszText = (LPWSTR)Tr(cols[c].id);
        col.cx = w * cols[c].pct / 100;
        ListView_InsertColumn(lv, c, &col);
    }
    ListView_EnableGroupView(lv, TRUE);
    FillList(dlg);
    UpdateButtons(dlg);
}

static INT_PTR CALLBACK MainDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        InitMainDialog(dlg);
        return TRUE;
    case WM_NOTIFY: {
        NMHDR* nh = (NMHDR*)lp;
        if (nh->idFrom == IDC_LIST) {
            if (nh->code == LVN_ITEMCHANGED && !s_filling) {
                NMLISTVIEW* nl = (NMLISTVIEW*)lp;
                if ((nl->uChanged & LVIF_STATE) && ((nl->uNewState ^ nl->uOldState) & LVIS_STATEIMAGEMASK) && nl->iItem >= 0) {
                    LVITEMW it{};
                    it.mask = LVIF_PARAM;
                    it.iItem = nl->iItem;
                    ListView_GetItem(nh->hwndFrom, &it);
                    int i = (int)it.lParam;
                    if (i >= 0 && i < (int)s_work.size()) {
                        s_work[i].enabled = ListView_GetCheckState(nh->hwndFrom, nl->iItem) != 0;
                        UpdateCount(dlg);
                    }
                }
                UpdateButtons(dlg);
            } else if (nh->code == NM_DBLCLK) {
                EditSelected(dlg);
            }
        } else if (nh->idFrom == IDC_INFO && (nh->code == NM_CLICK || nh->code == NM_RETURN)) {
            OpenUrl(dlg, APP_URL);
        }
        break;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_FILTER:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                s_filter = ComboGet(dlg, IDC_FILTER) - 1;
                FillList(dlg);
                UpdateButtons(dlg);
            }
            break;
        case IDC_DOWNLOAD:
            OpenUrl(dlg, VLC_URL);
            break;
        case IDC_SETTINGS: {
            Settings tmp = s_workSet;
            if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SETTINGS), dlg, SettingsDlgProc, (LPARAM)&tmp) == IDOK) {
                s_workSet = tmp;
                SetText(dlg, IDC_VLCSTATUS, VlcStatusText(s_workSet.vlcPath));
            }
            break;
        }
        case IDC_ADD: {
            Source s;
            s.region = R_CUSTOM;
            s.theme = T_OTHER;
            s.type = SourceType::Image;
            s.enabled = true;
            s.interval = 300;
            if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SOURCE), dlg, SourceDlgProc, (LPARAM)&s) == IDOK) {
                s.id = L"custom-new";
                s_work.push_back(s);
                if (!MatchesFilter(s)) { s_filter = -1; ComboSel(dlg, IDC_FILTER, 0); }
                FillList(dlg, (int)s_work.size() - 1);
                UpdateButtons(dlg);
            }
            break;
        }
        case IDC_EDIT:
            EditSelected(dlg);
            UpdateButtons(dlg);
            break;
        case IDC_DELETE: {
            int i = SelectedSource(dlg);
            if (i < 0) break;
            if (s_work[i].builtin) { MessageBoxW(dlg, Tr(S_MSG_BUILTIN_DEL), APP_DISPLAY, MB_ICONINFORMATION); break; }
            if (MessageBoxW(dlg, Fmt(Tr(S_MSG_DELETE), s_work[i].name.c_str()).c_str(), APP_DISPLAY, MB_YESNO | MB_ICONQUESTION) == IDYES) {
                s_work.erase(s_work.begin() + i);
                FillList(dlg);
                UpdateButtons(dlg);
            }
            break;
        }
        case IDC_PREVIEW: {
            int i = SelectedSource(dlg);
            if (i < 0) break;
            Settings backup = g_settings;
            g_settings = s_workSet;
            ShowSourcePreview(dlg, s_work[i]);
            g_settings = backup;
            break;
        }
        case IDC_ALLON:
        case IDC_ALLOFF: {
            bool on = LOWORD(wp) == IDC_ALLON;
            for (Source& s : s_work) if (MatchesFilter(s)) s.enabled = on;
            FillList(dlg, SelectedSource(dlg));
            break;
        }
        case IDC_GROUP: {
            int i = SelectedSource(dlg);
            if (i < 0) break;
            Region r = s_work[i].region;
            bool anyOn = false;
            for (const Source& s : s_work) if (s.region == r && MatchesFilter(s) && s.enabled) anyOn = true;
            for (Source& s : s_work) if (s.region == r && MatchesFilter(s)) s.enabled = !anyOn;
            FillList(dlg, i);
            break;
        }
        case IDC_WEB: {
            int i = SelectedSource(dlg);
            if (i >= 0) OpenUrl(dlg, s_work[i].infoUrl);
            break;
        }
        case IDOK:
            g_sources = s_work;
            g_settings = s_workSet;
            SaveConfig();
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

int RunConfig(HWND owner)
{
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_LINK_CLASS | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    s_work = g_sources;
    s_workSet = g_settings;
    INT_PTR r = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_MAIN), owner, MainDlgProc, 0);
    CoUninitialize();
    return r == IDOK ? 0 : 1;
}
