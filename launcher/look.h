// The look Setup and the launcher share: Fight Night Champion's menus.
// Near-black panels, white text, the menus' orange-gold for headings and
// whatever is picked, and the EA SPORTS red bar and buttons. Painted by hand
// (WM_PAINT, WM_CTLCOLOR*, owner-drawn buttons) with nothing beyond what
// Windows has; uxtheme and dwmapi are loaded when there.
#pragma once
#include <windows.h>
#include <initializer_list>

namespace fnlook
{
    constexpr COLORREF kBg = RGB(17, 17, 19), kField = RGB(31, 32, 36), kFieldLine = RGB(58, 59, 64),
                       kText = RGB(237, 237, 237), kDim = RGB(142, 144, 151), kOff = RGB(96, 98, 104),
                       kGold = RGB(242, 162, 27), kRed = RGB(200, 16, 46), kRedDown = RGB(150, 10, 34),
                       kButton = RGB(42, 43, 48), kButtonDown = RGB(30, 31, 35);

    inline HBRUSH BgBrush() { static HBRUSH b = CreateSolidBrush(kBg); return b; }
    inline HBRUSH FieldBrush() { static HBRUSH b = CreateSolidBrush(kField); return b; }

    // The first of these faces that's installed (Bahnschrift comes with
    // Windows 10 and 11; Impact and Arial with every Windows).
    inline HFONT Font(std::initializer_list<const wchar_t*> faces, int height, int weight)
    {
        HDC dc = GetDC(nullptr);
        const wchar_t* pick = L"Arial";
        for (const wchar_t* face : faces)
        {
            LOGFONTW want{};
            want.lfCharSet = DEFAULT_CHARSET;
            lstrcpynW(want.lfFaceName, face, LF_FACESIZE);
            bool found = false;
            EnumFontFamiliesExW(dc, &want,
                                [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) -> int {
                                    *reinterpret_cast<bool*>(found) = true;
                                    return 0;
                                },
                                LPARAM(&found), 0);
            if (found) { pick = face; break; }
        }
        ReleaseDC(nullptr, dc);
        LOGFONTW lf{};
        lf.lfHeight = -height;
        lf.lfWeight = weight;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        lstrcpynW(lf.lfFaceName, pick, LF_FACESIZE);
        return CreateFontIndirectW(&lf);
    }
    inline HFONT DisplayFont(int height) { return Font({ L"Bahnschrift SemiBold Condensed", L"Bahnschrift Condensed", L"Impact" }, height, FW_SEMIBOLD); }
    inline HFONT HeadingFont(int height) { return Font({ L"Bahnschrift SemiBold", L"Bahnschrift", L"Segoe UI Semibold" }, height, FW_SEMIBOLD); }

    // A visual style by name ("" = none: check boxes, radio buttons and
    // progress bars then take our colours; "DarkMode_CFD" = Windows' own dark
    // combo boxes, "DarkMode_Explorer" = dark scroll bars and list views).
    inline void Theme(HWND w, const wchar_t* name)
    {
        static auto set = reinterpret_cast<HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR)>(
            reinterpret_cast<void*>(GetProcAddress(LoadLibraryW(L"uxtheme.dll"), "SetWindowTheme")));
        if (set)
            set(w, name, *name ? nullptr : L"");
    }
    inline void Unthemed(HWND w) { Theme(w, L""); }

    // A dark title bar (Windows 10 2004+): the panels' colour with a red
    // border on Windows 11.
    inline void DarkTitleBar(HWND w)
    {
        static auto set = reinterpret_cast<HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD)>(
            reinterpret_cast<void*>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute")));
        if (!set)
            return;
        BOOL dark = TRUE;
        set(w, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
        COLORREF caption = kBg, border = kRed;
        set(w, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
        set(w, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof(border));
    }

    inline void Fill(HDC dc, int l, int t, int r, int b, COLORREF c)
    {
        RECT rc{ l, t, r, b };
        COLORREF old = SetBkColor(dc, c);
        ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &rc, nullptr, 0, nullptr);
        SetBkColor(dc, old);
    }

    // The EA SPORTS red bar (from y, `height` tall, across `width`), with a
    // white slanted cut standing on it `fromRight` pixels from the right edge.
    inline void RedBar(HDC dc, int width, int y, int height, int fromRight, int cutHeight, int cutWidth)
    {
        Fill(dc, 0, y, width, y + height, kRed);
        int x = width - fromRight, slant = cutHeight * 2 / 3;
        POINT cut[] = { { x + slant, y - cutHeight }, { x + slant + cutWidth, y - cutHeight },
                        { x + cutWidth, y + height }, { x, y + height } };
        HBRUSH white = CreateSolidBrush(RGB(240, 240, 240));
        HGDIOBJ oldBrush = SelectObject(dc, white);
        HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
        Polygon(dc, cut, 4);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(white);
    }

    // WM_CTLCOLOR*: our text colour on the panel (or field) colour.
    inline LRESULT Colour(HDC dc, COLORREF text, bool field)
    {
        SetTextColor(dc, text);
        SetBkColor(dc, field ? kField : kBg);
        return LRESULT(field ? FieldBrush() : BgBrush());
    }

    // Owner-drawn buttons: primary = red (gold = gold) with bold capitals,
    // the rest dark grey with a thin outline.
    inline void DrawButton(const DRAWITEMSTRUCT& d, bool primary, bool gold, HFONT normal, HFONT bold)
    {
        HDC dc = d.hDC;
        RECT r = d.rcItem;
        bool down = d.itemState & ODS_SELECTED, off = d.itemState & ODS_DISABLED;
        COLORREF face = primary ? (gold ? (down ? RGB(200, 130, 15) : kGold) : (down ? kRedDown : kRed))
                                : (down ? kButtonDown : kButton);
        if (off)
            face = RGB(36, 37, 41);
        Fill(dc, r.left, r.top, r.right, r.bottom, face);
        if (!primary || off)
        {
            HBRUSH line = CreateSolidBrush(kFieldLine);
            FrameRect(dc, &r, line);
            DeleteObject(line);
        }
        wchar_t text[128];
        int n = GetWindowTextW(d.hwndItem, text, 128);
        if (primary)
            CharUpperBuffW(text, DWORD(n));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, off ? kOff : (gold ? RGB(20, 20, 20) : kText));
        HGDIOBJ old = SelectObject(dc, primary ? bold : normal);
        if (down)
            OffsetRect(&r, 0, 1);
        DrawTextW(dc, text, n, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, old);
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT))
        {
            RECT f = d.rcItem;
            InflateRect(&f, -3, -3);
            DrawFocusRect(dc, &f);
        }
    }

    // A push button made owner-drawn (BS_PUSHBUTTON / BS_DEFPUSHBUTTON only).
    inline DWORD OwnerDrawn(DWORD style)
    {
        DWORD type = style & BS_TYPEMASK;
        return type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON ? (style & ~BS_TYPEMASK) | BS_OWNERDRAW : style;
    }
}
