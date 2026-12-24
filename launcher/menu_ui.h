// The launcher's window, drawn like the F1 menu in the game (runtime/src/gpu/fnc_menu.h): the
// sections lean down the left, the open one in gold with a glow, the options are in the game's
// grey pop-up panel with torn white edges, and the prompts are on the torn white footer with
// the red line. Fighter Lab is a tale of the tape: red corner, blue corner. Positions are on a
// 1280 x 720 page; K() scales them to the window.
//
// Every option is one child control of the class below, so Tab, the arrow keys and the mouse
// work as in any window. A row answers the messages of the control it stands for: CB_* (a
// list), BM_*CHECK (on / off) and TBM_* (a slider).
#pragma once

#include "fighterlab_data.h"
#include "menu_fonts.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <objidl.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#ifdef NOMINMAX
namespace Gdiplus
{
    using std::max;
    using std::min;
}
#endif
#include <gdiplus.h>

namespace fnc::ui
{
    enum class Kind { Tab, List, Check, Slider, Button, Lab, Foot, Play, Help, Prompts, Note };

    constexpr wchar_t kClass[] = L"FightNightRow";
    constexpr COLORREF kWhite = RGB(242, 242, 240), kSilver = RGB(228, 227, 223), kDim = RGB(180, 180, 176), kGold = RGB(217, 183, 90),
                       kValue = RGB(245, 179, 53), kRed = RGB(200, 16, 46), kInk = RGB(11, 11, 12), kPaper = RGB(239, 238, 234),
                       kTape = RGB(244, 197, 66), kBack = RGB(5, 5, 6), kOff = RGB(112, 112, 110), kTapeInk = RGB(11, 13, 20);

    inline float s_k = 1;   // pixels per unit of the page
    inline int K(float v) { return int(std::lround(v * s_k)); }

    // ---- The page's measures ----
    constexpr float kPanelX = 372, kPanelY = 116, kPanelW = 500, kPanelH = 410, kRowH = 44;
    constexpr float kLabW = 840, kLabRowH = 36, kLabHead = 42;   // Fighter Lab is wider, over the picture
    constexpr float kListX = 70, kListY = 212;

    inline Gdiplus::Color C(COLORREF c, float a = 1)
    {
        return Gdiplus::Color(BYTE(std::clamp(a, 0.0f, 1.0f) * 255), GetRValue(c), GetGValue(c), GetBValue(c));
    }

    // ---- Lettering (built in: menu_fonts.h). y is always the middle of the capitals. ----
    enum class Type { Head, Text, Bold };   // Anton, Barlow Condensed SemiBold, Barlow Condensed Bold
    struct Lettering { std::unique_ptr<Gdiplus::FontFamily> family; int style = Gdiplus::FontStyleRegular; float cap = 0.7f, ascent = 1; };
    inline Lettering& Of(Type t)
    {
        static Gdiplus::PrivateFontCollection fonts;
        static Lettering all[3];
        static const bool loaded = [] {
            auto add = [](const void* data, size_t size) { fonts.AddMemoryFont(data, INT(size)); };
            add(wet::fonts::kAnton, sizeof wet::fonts::kAnton);
            add(wet::fonts::kBarlow, sizeof wet::fonts::kBarlow);
            add(wet::fonts::kBarlowBold, sizeof wet::fonts::kBarlowBold);
            auto pick = [](Lettering& l, const wchar_t* name, int style, float cap, float ascent, const wchar_t* instead) {
                // Among the built-in ones, by going through them (Wine can't look all of them up by name).
                auto f = std::make_unique<Gdiplus::FontFamily>();
                Gdiplus::FontFamily found[8];
                INT count = 0;
                fonts.GetFamilies(8, found, &count);
                for (INT i = 0; i < count; i++)
                {
                    WCHAR own[LF_FACESIZE] = {};
                    if (found[i].GetFamilyName(own) == Gdiplus::Ok && !lstrcmpiW(own, name))
                        f.reset(found[i].Clone());
                }
                l.style = style, l.cap = cap, l.ascent = ascent;
                if (!f->IsAvailable() || !f->IsStyleAvailable(style))
                {
                    f = std::make_unique<Gdiplus::FontFamily>(instead);
                    if (!f->IsAvailable())
                        f = std::make_unique<Gdiplus::FontFamily>(L"Arial");
                    l.style = Gdiplus::FontStyleBold, l.cap = 0.71f;
                    l.ascent = float(f->GetCellAscent(l.style)) / std::max<float>(1, f->GetEmHeight(l.style));
                }
                l.family = std::move(f);
            };
            pick(all[0], L"Anton", Gdiplus::FontStyleRegular, 0.86f, 1.176f, L"Impact");
            pick(all[1], L"Barlow Condensed SemiBold", Gdiplus::FontStyleRegular, 0.7f, 1.0f, L"Arial Narrow");
            pick(all[2], L"Barlow Condensed", Gdiplus::FontStyleBold, 0.7f, 1.0f, L"Arial Narrow");
            return true;
        }();
        (void)loaded;
        return all[int(t)];
    }
    inline Gdiplus::StringFormat& Format()
    {
        static std::unique_ptr<Gdiplus::StringFormat> f;
        if (!f)
        {
            f.reset(Gdiplus::StringFormat::GenericTypographic()->Clone());
            f->SetFormatFlags(f->GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces | Gdiplus::StringFormatFlagsNoWrap);
        }
        return *f;
    }
    inline Gdiplus::Font& Font(Type t, float px)
    {
        static std::map<std::pair<int, int>, std::unique_ptr<Gdiplus::Font>> cache;
        auto& f = cache[{ int(t), int(px * 8) }];
        if (!f)
            f = std::make_unique<Gdiplus::Font>(Of(t).family.get(), px, Of(t).style, Gdiplus::UnitPixel);
        return *f;
    }

    // ---- A picture to draw on (top-down 32-bit DIB with its own DC). Units of the page, from an origin. ----
    struct Canvas
    {
        int w, h;
        float ox = 0, oy = 0;   // where the page's 0, 0 is, in pixels
        HDC dc;
        HBITMAP bmp;
        HGDIOBJ old;
        uint8_t* bits = nullptr;
        std::unique_ptr<Gdiplus::Graphics> g;
        Canvas(int w_, int h_) : w(std::max(1, w_)), h(std::max(1, h_))
        {
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            dc = CreateCompatibleDC(nullptr);
            void* p = nullptr;
            bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
            bits = static_cast<uint8_t*>(p);
            old = SelectObject(dc, bmp);
            g = std::make_unique<Gdiplus::Graphics>(dc);
            g->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            g->SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        }
        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;
        ~Canvas()
        {
            g.reset();
            SelectObject(dc, old);
            DeleteObject(bmp);
            DeleteDC(dc);
        }
        void Finish()   // before the pixels are read or written directly
        {
            g->Flush(Gdiplus::FlushIntentionSync);
            GdiFlush();
        }
        void Copy(const Canvas& from, int x, int y)
        {
            Finish();
            BitBlt(dc, 0, 0, w, h, from.dc, x, y, SRCCOPY);
            GdiFlush();
        }
        float X(float x) const { return ox + x * s_k; }
        float Y(float y) const { return oy + y * s_k; }

        void Rect(float x, float y, float w_, float h_, COLORREF c, float a = 1)
        {
            Gdiplus::SolidBrush brush(C(c, a));
            g->FillRectangle(&brush, X(x), Y(y), w_ * s_k, h_ * s_k);
        }
        void Shade(float x, float y, float w_, float h_, COLORREF c0, float a0, COLORREF c1, float a1)   // top to bottom
        {
            Gdiplus::LinearGradientBrush brush(Gdiplus::PointF(0, Y(y) - 0.5f), Gdiplus::PointF(0, Y(y + h_) + 0.5f), C(c0, a0), C(c1, a1));
            g->FillRectangle(&brush, X(x), Y(y), w_ * s_k, h_ * s_k);
        }
        void Across(float x, float y, float w_, float h_, COLORREF c0, float a0, COLORREF c1, float a1)   // left to right
        {
            Gdiplus::LinearGradientBrush brush(Gdiplus::PointF(X(x) - 0.5f, 0), Gdiplus::PointF(X(x + w_) + 0.5f, 0), C(c0, a0), C(c1, a1));
            g->FillRectangle(&brush, X(x), Y(y), w_ * s_k, h_ * s_k);
        }
        void Disc(float x, float y, float r, COLORREF c, float a = 1)
        {
            Gdiplus::SolidBrush brush(C(c, a));
            g->FillEllipse(&brush, X(x - r), Y(y - r), r * 2 * s_k, r * 2 * s_k);
        }
        void Shape(std::vector<Gdiplus::PointF> p, COLORREF c, float a = 1, float line = 0)   // line: only its outline
        {
            for (auto& q : p)
                q = Gdiplus::PointF(X(q.X), Y(q.Y));
            if (line > 0)
            {
                Gdiplus::Pen pen(C(c, a), std::max(1.0f, line * s_k));
                g->DrawPolygon(&pen, p.data(), INT(p.size()));
                return;
            }
            Gdiplus::SolidBrush brush(C(c, a));
            g->FillPolygon(&brush, p.data(), INT(p.size()));
        }
        void Lines(std::vector<Gdiplus::PointF> p, COLORREF c, float width)
        {
            for (auto& q : p)
                q = Gdiplus::PointF(X(q.X), Y(q.Y));
            Gdiplus::Pen pen(C(c), width * s_k);
            g->DrawLines(&pen, p.data(), INT(p.size()));
        }
        void Round(float x, float y, float w_, float h_, float r, COLORREF c)
        {
            Gdiplus::GraphicsPath path;
            const float X0 = X(x), Y0 = Y(y), W = w_ * s_k, H = h_ * s_k, d = r * 2 * s_k;
            path.AddArc(X0, Y0, d, d, 180, 90);
            path.AddArc(X0 + W - d, Y0, d, d, 270, 90);
            path.AddArc(X0 + W - d, Y0 + H - d, d, d, 0, 90);
            path.AddArc(X0, Y0 + H - d, d, d, 90, 90);
            path.CloseFigure();
            Gdiplus::SolidBrush brush(C(c));
            g->FillPath(&brush, &path);
        }
        // Torn paper along a line, as the F1 menu's: solid, then a ragged edge. dir -1: ragged side up.
        void Torn(float x0, float x1, float y, int dir, float solid, float rag, COLORREF c, uint32_t seed)
        {
            const int n = std::max(8, int((x1 - x0) / 7));
            auto noise = [&](int i) {
                uint32_t v = (uint32_t(i) + seed * 977u) * 2654435761u;
                v ^= v >> 15, v *= 2246822519u, v ^= v >> 13;
                return float(v & 1023) / 1023.0f;
            };
            std::vector<Gdiplus::PointF> p{ { x1, y }, { x0, y } };
            for (int i = 0; i <= n; i++)
            {
                const float wave = 0.5f + 0.5f * std::sin(i * 0.31f + seed) * std::sin(i * 0.083f + seed * 2.0f);
                p.push_back({ x0 + (x1 - x0) * i / n, y + dir * (solid + rag * (wave * 0.65f + noise(i) * 0.35f)) });
            }
            Shape(std::move(p), c);
        }
        // Returns the width, in units. align 0 left, 0.5 middle, 1 right; track: space between letters.
        float Text(Type t, float size, float x, float y, COLORREF c, const std::wstring& text, float align = 0, float track = 0, float a = 1);
        // Two lines at most.
        void Wrapped(Type t, float size, float x, float y, float room, COLORREF c, const std::wstring& text);
    };

    inline float Width(Type t, float size, const std::wstring& text, float track = 0)
    {
        static Canvas c(1, 1);
        Gdiplus::RectF box;
        c.g->MeasureString(text.c_str(), INT(text.size()), &Font(t, size * s_k), Gdiplus::PointF(0, 0), &Format(), &box);
        return box.Width / s_k + track * float(text.size());
    }
    // Where the middle of a capital comes out, in ems below the top given to DrawString: found by
    // drawing one, as Windows and Wine count a font's height differently.
    inline float Middle(Type t)
    {
        static float found[3] = { -1, -1, -1 };
        float& m = found[int(t)];
        if (m >= 0)
            return m;
        constexpr float kSize = 160;
        Canvas c(200, 400);
        Gdiplus::SolidBrush white(C(RGB(255, 255, 255)));
        c.g->DrawString(L"H", 1, &Font(t, kSize), Gdiplus::PointF(20, 0), &Format(), &white);
        c.Finish();
        int top = -1, bottom = -1;
        for (int y = 0; y < c.h; y++)
            for (int x = 0; x < c.w; x++)
                if (c.bits[(size_t(y) * c.w + x) * 4 + 1] > 127)
                    top = top < 0 ? y : top, bottom = y;
        const Lettering& l = Of(t);
        return m = top < 0 ? l.ascent - l.cap / 2 : (top + bottom + 1) / 2.0f / kSize;
    }
    // A heading's outline, for the glow; y is the middle of its capitals. Pixels.
    inline void Outline(Gdiplus::GraphicsPath& path, float size, float x, float y, const std::wstring& text)
    {
        const Lettering& l = Of(Type::Head);
        static const float middle = [&] {
            Gdiplus::GraphicsPath h;
            h.AddString(L"H", 1, l.family.get(), l.style, 200, Gdiplus::PointF(0, 0), &Format());
            Gdiplus::RectF box;
            h.GetBounds(&box);
            return (box.Y + box.Height / 2) / 200;
        }();
        path.AddString(text.c_str(), INT(text.size()), l.family.get(), l.style, size, Gdiplus::PointF(x, y - middle * size), &Format());
    }
    inline float Canvas::Text(Type t, float size, float x, float y, COLORREF c, const std::wstring& text, float align, float track, float a)
    {
        const float width = Width(t, size, text, track);
        Gdiplus::SolidBrush brush(C(c, a));
        Gdiplus::Font& font = Font(t, size * s_k);
        float at = X(x - width * align);
        const float top = Y(y) - Middle(t) * size * s_k;
        if (track <= 0)
            g->DrawString(text.c_str(), INT(text.size()), &font, Gdiplus::PointF(at, top), &Format(), &brush);
        else
            for (const wchar_t ch : text)
            {
                g->DrawString(&ch, 1, &font, Gdiplus::PointF(at, top), &Format(), &brush);
                at += (Width(t, size, std::wstring(1, ch)) + track) * s_k;
            }
        return width;
    }
    inline void Canvas::Wrapped(Type t, float size, float x, float y, float room, COLORREF c, const std::wstring& text)
    {
        for (;; size -= 1)
        {
            std::vector<std::wstring> lines(1);
            size_t at = 0;
            while (at < text.size())
            {
                size_t end = std::min(text.find(L' ', at), text.size());
                const std::wstring word = text.substr(at, end - at), longer = lines.back().empty() ? word : lines.back() + L" " + word;
                if (!lines.back().empty() && Width(t, size, longer) > room)
                    lines.push_back(word);
                else
                    lines.back() = longer;
                at = end + 1;
            }
            if (lines.size() > 2 && size > 15)
                continue;
            for (size_t i = 0; i < lines.size(); i++)
                Text(t, size, x, y + float(i) * size * 1.2f, c, lines[i]);
            return;
        }
    }
    inline std::wstring Upper(std::wstring s)
    {
        CharUpperBuffW(s.data(), DWORD(s.size()));
        return s;
    }

    // ---- The controls ----
    struct RowData
    {
        Kind kind = Kind::Button;
        std::wstring button, help, suffix;
        std::vector<std::wstring> items;
        int value = 0, lo = 0, hi = 100;
        bool dragging = false;
        int index = 0;   // Tab: which section. Lab: a slider, or kLabFighter / kLabSave
    };
    inline RowData* Data(HWND h) { return reinterpret_cast<RowData*>(GetWindowLongPtrW(h, GWLP_USERDATA)); }

    struct Section { std::wstring name, note, help; std::vector<HWND> rows; HWND tab = nullptr; bool lab = false; int scroll = 0; };
    inline std::vector<Section> s_sections;
    inline int s_section = 0;
    inline HWND s_lit = nullptr, s_help = nullptr, s_prompts = nullptr;
    inline std::vector<HWND> s_feet;   // the buttons under the options, then FIGHT NOW
    inline int s_padKind = 2;          // the prompts: 0 Xbox, 1 PlayStation, 2 keyboard and mouse

    constexpr int kLabFighter = -2, kLabSave = -1;
    inline wet::fighterlab::File s_lab;
    inline bool s_labChanged = false;
    inline int s_corner = 0;           // the corner the arrow keys change
    inline std::function<void(int)> s_labSave;   // asks for a name and a place

    inline float PanelW() { return s_sections[size_t(s_section)].lab ? kLabW : kPanelW; }
    inline float RowH(const Section& s) { return s.lab ? kLabRowH : kRowH; }
    inline float RowsTop(const Section& s) { return kPanelY + (s.lab ? kLabHead : 7); }
    inline int Fits(const Section& s) { return int((kPanelY + kPanelH - 4 - RowsTop(s)) / RowH(s)); }

    // ---- The page ----
    inline std::unique_ptr<Canvas> s_page, s_wall;   // without / with the open section
    inline std::unique_ptr<Gdiplus::Bitmap> s_art, s_own;   // the project's picture; your own, for the right side

    // A section's name, leaning as on the F1 menu. state 0 plain, 1 hovered, 2 open; bar: the cursor is here.
    // The names' tops: the open one is larger.
    inline float ListTop(int i) { return kListY + float(i) * 46.5f + (i > s_section ? 9.0f : 0.0f); }
    inline void DrawName(Canvas& c, int i, int state, bool bar)
    {
        const float size = state == 2 ? 44.0f : 36.0f, y = ListTop(i) + (state == 2 ? 27.5f : 23.0f);
        const std::wstring text = Upper(s_sections[size_t(i)].name);
        const float shear = 0.07f, turn = -0.035f, x0 = c.X(kListX), y0 = c.Y(kListY);
        const Gdiplus::Matrix lean(1, turn, -shear, 1 - turn * shear, shear * y0, -turn * x0 + turn * shear * y0);
        c.g->SetTransform(&lean);
        if (state == 2)
        {
            // The glow: its outline, wider and wider.
            Gdiplus::GraphicsPath path;
            Outline(path, size * s_k, c.X(kListX), c.Y(y), text);
            for (int r = 9; r > 0; r--)
            {
                Gdiplus::Pen pen(C(RGB(226, 178, 60), 0.055f), r * 3.0f * s_k);
                pen.SetLineJoin(Gdiplus::LineJoinRound);
                c.g->DrawPath(&pen, &path);
            }
        }
        else
            c.Text(Type::Head, size, kListX, y + 2, RGB(0, 0, 0), text, 0, 0, 0.6f);
        c.Text(Type::Head, size, kListX, y, state == 2 ? kGold : state == 1 ? RGB(236, 214, 150) : kSilver, text);
        if (bar)
            c.Rect(kListX - 15, y - size * 0.43f, 7, size * 0.86f, kRed);
        c.g->ResetTransform();
    }

    inline void PaintPage()
    {
        s_page = std::make_unique<Canvas>(K(1280), K(720));
        s_wall = std::make_unique<Canvas>(K(1280), K(720));
        Canvas& c = *s_page;
        c.Rect(0, 0, 1280, 720, kBack);
        if (s_own)
        {
            // Your own picture (launcher_banner.png / .jpg next to the launcher), filling the right side.
            const float w = float(s_own->GetWidth()), h = float(s_own->GetHeight()), W = 720, H = 720, s = std::max(W / w, H / h);
            c.g->SetClip(Gdiplus::RectF(c.X(560), 0, W * s_k, H * s_k));
            c.g->DrawImage(s_own.get(), Gdiplus::RectF(c.X(560 + (W - w * s) / 2), c.Y((H - h * s) / 2), w * s * s_k, h * s * s_k), 0, 0, w, h, Gdiplus::UnitPixel);
            c.g->ResetClip();
        }
        else if (s_art)
        {
            const float w = float(s_art->GetWidth()), h = float(s_art->GetHeight()), s = 1267.0f / w;
            c.g->DrawImage(s_art.get(), Gdiplus::RectF(c.X(84), c.Y(-4), w * s * s_k, h * s * s_k), 0, 0, w, h, Gdiplus::UnitPixel);
        }
        c.Rect(0, 0, 590, 720, kBack);
        c.Across(589, 0, 180, 720, kBack, 1, kBack, 0.80f);
        c.Across(768, 0, 282, 720, kBack, 0.80f, kBack, 0);
        c.Shade(0, 500, 1280, 196, kBack, 0, kBack, 1);
        c.Rect(0, 695, 1280, 25, kBack);
        if (s_art)
        {
            // The title, taken from the picture: lighter than the page or left out.
            const float w = float(s_art->GetWidth()) / 1712, h = float(s_art->GetHeight()) / 1152;
            Canvas t(K(236), K(178));
            t.g->DrawImage(s_art.get(), Gdiplus::RectF(0, 0, float(t.w), float(t.h)), 8 * w, 176 * h, 945 * w, 713 * h, Gdiplus::UnitPixel);
            t.Finish();
            c.Finish();
            const int x0 = K(44), y0 = K(20);
            for (int y = 0; y < t.h && y + y0 < c.h; y++)
                for (int x = 0; x < t.w && x + x0 < c.w; x++)
                {
                    const float u = float(x) / t.w, v = float(y) / t.h;
                    const float edge = std::clamp(std::min({ u / 0.03f, (1 - u) / 0.03f, v / 0.03f, (1 - v) / 0.12f }), 0.0f, 1.0f);
                    const uint8_t* from = t.bits + (size_t(y) * t.w + x) * 4;
                    uint8_t* to = c.bits + (size_t(y + y0) * c.w + x + x0) * 4;
                    for (int i = 0; i < 3; i++)
                        to[i] = uint8_t(std::max(float(to[i]), std::clamp((from[i] * 1.45f - 58) * 0.9f, 0.0f, 255.0f) * edge));
                }
        }
        c.Finish();
    }

    // The page with the open section's panel, heading and list.
    inline void PaintSection()
    {
        if (!s_page || !s_wall)
            return;
        Canvas& c = *s_wall;
        c.Copy(*s_page, 0, 0);
        const Section& now = s_sections[size_t(s_section)];
        const float w = PanelW();
        if (now.lab)
            c.Rect(0, 0, 1280, 720, kBack, 0.6f);
        for (int i = 0; i < int(s_sections.size()); i++)
            DrawName(c, i, i == s_section ? 2 : 0, false);
        c.Text(Type::Head, 34, kPanelX + 18, 90, kWhite, Upper(now.name));
        c.Text(Type::Text, 18, kPanelX + w - 18, 93, RGB(185, 185, 182), now.note, 1);
        if (now.lab)
        {
            c.Shade(kPanelX, kPanelY, w, kPanelH, RGB(14, 16, 24), 0.98f, RGB(9, 11, 18), 0.98f);
            c.Shade(kPanelX, kPanelY, 16, kPanelH, RGB(200, 20, 40), 1, RGB(140, 10, 26), 1);
            c.Shade(kPanelX + w - 16, kPanelY, 16, kPanelH, RGB(28, 79, 192), 1, RGB(16, 50, 134), 1);
            c.Rect(kPanelX, kPanelY - 5, w, 5, kTape);
            c.Shade(kPanelX + 16, kPanelY, w - 32, 38, RGB(27, 32, 48), 1, RGB(23, 27, 40), 1);
            const float mid = kPanelX + w / 2, y = kPanelY + 19;
            c.Text(Type::Bold, 21, mid - 128, y, RGB(255, 140, 140), L"Your fighter", 1);
            c.Text(Type::Head, 17, mid, y, kTape, L"TALE OF THE TAPE", 0.5f, 0.6f);
            c.Text(Type::Bold, 21, mid + 128, y, RGB(147, 184, 255), L"Opponent");
            c.Torn(kPanelX, kPanelX + w, kPanelY + kPanelH, 1, 1.2f, 3.2f, kTape, 5);
        }
        else
        {
            c.Shade(kPanelX, kPanelY, w, kPanelH, RGB(72, 72, 74), 0.96f, RGB(25, 25, 27), 0.96f);
            c.Torn(kPanelX, kPanelX + w, kPanelY, -1, 1.2f, 3.2f, RGB(233, 232, 228), 3);
            c.Torn(kPanelX, kPanelX + w, kPanelY + kPanelH, 1, 1.2f, 3.2f, RGB(233, 232, 228), 8);
        }
        // How far down it is, when there is more than fits.
        const int fits = Fits(now), count = int(now.rows.size());
        if (count > fits)
        {
            const float x = kPanelX + w - (now.lab ? 23.0f : 7.0f), y = RowsTop(now), h = fits * RowH(now);
            c.Rect(x, y, 3, h, RGB(255, 255, 255), 0.14f);
            c.Rect(x, y + h * now.scroll / count, 3, h * fits / count, kGold);
        }
        c.Finish();
    }

    inline void Light(HWND row)
    {
        if (row == s_lit)
            return;
        HWND before = s_lit;
        s_lit = row;
        for (HWND h : { before, row })
            if (h && IsWindow(h))
                InvalidateRect(h, nullptr, FALSE);
        RowData* d = row ? Data(row) : nullptr;
        if (s_help && !s_sections.empty())
            SetWindowTextW(s_help, d && !d->help.empty() ? d->help.c_str() : s_sections[size_t(s_section)].help.c_str());
        if (s_prompts)
            InvalidateRect(s_prompts, nullptr, FALSE);
    }

    // Puts the open section's rows in place, from its scroll position.
    inline void PlaceRows()
    {
        for (int i = 0; i < int(s_sections.size()); i++)
        {
            Section& s = s_sections[size_t(i)];
            const int fits = Fits(s), count = int(s.rows.size());
            s.scroll = std::clamp(s.scroll, 0, std::max(0, count - fits));
            for (int r = 0; r < count; r++)
            {
                const bool shown = i == s_section && r >= s.scroll && r < s.scroll + fits;
                const float y = RowsTop(s) + float(r - s.scroll) * RowH(s), x = kPanelX + (s.lab ? 16 : 0), w = s.lab ? kLabW - 32 - 8 : kPanelW - (count > fits ? 8 : 0);
                if (shown)
                    SetWindowPos(s.rows[size_t(r)], nullptr, K(x), K(y), K(x + w) - K(x), K(y + RowH(s)) - K(y), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
                ShowWindow(s.rows[size_t(r)], shown ? SW_SHOWNA : SW_HIDE);
            }
            RECT at{ K(38), K(ListTop(i) - 2), K(326), K(ListTop(i) + (i == s_section ? 56.0f : 46.0f)) };
            SetWindowPos(s.tab, nullptr, at.left, at.top, at.right - at.left, at.bottom - at.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        }
    }
    inline void Show(HWND window, int section)
    {
        s_section = std::clamp(section, 0, int(s_sections.size()) - 1);
        SendMessageW(window, WM_SETREDRAW, FALSE, 0);
        PlaceRows();
        PaintSection();
        SendMessageW(window, WM_SETREDRAW, TRUE, 0);
        if (s_help)
            SetWindowTextW(s_help, s_sections[size_t(s_section)].help.c_str());
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE);
    }
    inline bool Scroll(HWND window, int by)
    {
        Section& s = s_sections[size_t(s_section)];
        const int before = s.scroll;
        s.scroll = std::clamp(s.scroll + by, 0, std::max(0, int(s.rows.size()) - Fits(s)));
        if (s.scroll == before)
            return false;
        Show(window, s_section);
        return true;
    }
    // Moves to a row of the open section, scrolling to it.
    inline void FocusRow(HWND window, int row)
    {
        Section& s = s_sections[size_t(s_section)];
        if (s.rows.empty())
            return;
        row = std::clamp(row, 0, int(s.rows.size()) - 1);
        const int fits = Fits(s), to = row < s.scroll ? row : row >= s.scroll + fits ? row - fits + 1 : s.scroll;
        if (to != s.scroll)
            Scroll(window, to - s.scroll);
        SetFocus(s.rows[size_t(row)]);
    }
    inline int RowOf(HWND h)
    {
        auto& rows = s_sections[size_t(s_section)].rows;
        auto it = std::find(rows.begin(), rows.end(), h);
        return it == rows.end() ? -1 : int(it - rows.begin());
    }

    inline std::wstring TextOf(HWND h)
    {
        std::wstring s(size_t(GetWindowTextLengthW(h)) + 1, L'\0');
        s.resize(size_t(GetWindowTextW(h, s.data(), int(s.size()))));
        return s;
    }

    // ---- Fighter Lab's rows ----
    inline std::wstring Wide(const std::string& s)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
        std::wstring w(size_t(std::max(n, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
        return w;
    }
    struct LabChoice { std::wstring name; wet::fighterlab::Build build; };
    inline std::vector<LabChoice> LabFighters()
    {
        std::vector<LabChoice> all;
        for (auto& b : wet::fighterlab::MakePresets())
            all.push_back({ Wide(b.name), b });
        for (auto& b : s_lab.slot)
            if (!b.name.empty())
                all.push_back({ Wide(b.name) + L"  (yours)", b });
        return all;
    }
    inline bool Plain(const wet::fighterlab::Build& b)
    {
        return std::all_of(std::begin(b.v), std::end(b.v), [](float x) { return x == 1.0f; });
    }
    inline int LabPick(int corner, const std::vector<LabChoice>& all)
    {
        const auto& now = s_lab.corner[corner];
        if (now.name == "Normal")   // changed since: neither Normal nor any other
            return Plain(now) ? 0 : -1;
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].build.name == now.name)
                return int(i);
        return Plain(now) ? 0 : -1;
    }
    inline std::wstring LabText(int index, int corner)
    {
        const auto& now = s_lab.corner[corner];
        if (index == kLabSave)
            return L"Save...";
        if (index == kLabFighter)
            return Plain(now) ? L"Normal" : now.name.empty() || now.name == "Normal" ? L"Custom" : Wide(now.name);
        return std::to_wstring(int(std::lround(now.v[index] * 100))) + L"%";
    }
    // A cell of a row, in the row's own units: 0 left (red), 1 right (blue).
    struct Cell { float x0, x1, text, bar0, bar1; };
    inline Cell CellOf(int corner, float w)
    {
        const float half = w / 2 + 4, gap = 100;   // + 4: the row is short of the scroll bar at its right
        return corner ? Cell{ half + gap, w, half + gap + 40, half + gap + 134, w - 16 } : Cell{ 0, half - gap, half - gap - 40, 14, half - gap - 134 };
    }
    // Where a value sits on its bar: 100% in the middle, the thousands squeezed in at the end.
    inline float LabPlace(int i, int v)
    {
        const float lo = wet::fighterlab::kInfo[i].lo * 100, hi = wet::fighterlab::kInfo[i].hi * 100;
        return v <= 100 ? 0.5f * (v - lo) / (100 - lo) : 0.5f + 0.5f * std::sqrt((v - 100) / (hi - 100));
    }
    inline int LabFrom(int i, float t)
    {
        const float lo = wet::fighterlab::kInfo[i].lo * 100, hi = wet::fighterlab::kInfo[i].hi * 100;
        const float v = t <= 0.5f ? lo + t * 2 * (100 - lo) : 100 + (t * 2 - 1) * (t * 2 - 1) * (hi - 100);
        return std::clamp(int(std::lround(v / 5)) * 5, int(std::lround(lo)), int(std::lround(hi)));
    }

    inline void PaintArrow(Canvas& c, float x, float y, int dir, COLORREF col)
    {
        c.Lines({ { x - dir * 2.5f, y - 5.5f }, { x + dir * 2.5f, y }, { x - dir * 2.5f, y + 5.5f } }, col, 2.4f);
    }
    inline void PaintLab(HWND hwnd, Canvas& c, const RowData& d)
    {
        const float w = float(c.w) / s_k, h = float(c.h) / s_k, mid = h / 2 - 0.5f;
        const bool lit = hwnd == s_lit;
        for (int corner = 0; corner < 2; corner++)
        {
            const Cell at = CellOf(corner, w);
            const bool on = lit && corner == s_corner;
            if (on)
                c.Rect(at.x0, 0, at.x1 - at.x0, h - 1, kWhite);
            const int now = d.index >= 0 ? int(std::lround(s_lab.corner[corner].v[d.index] * 100)) : 0;
            const bool own = d.index >= 0 ? now == 100 : d.index == kLabFighter && Plain(s_lab.corner[corner]);
            const float tw = c.Text(Type::Bold, 22, at.text, mid, on ? kTapeInk : own ? RGB(178, 184, 200) : kTape, LabText(d.index, corner), corner ? 0.0f : 1.0f);
            if (on && d.index != kLabSave)
            {
                const float left = corner ? at.text : at.text - tw;
                PaintArrow(c, left - 17, mid, -1, kTapeInk);
                PaintArrow(c, left + tw + 17, mid, 1, kTapeInk);
            }
            if (d.index < 0)
                continue;
            const float middle = (at.bar0 + at.bar1) / 2, x = at.bar0 + (at.bar1 - at.bar0) * LabPlace(d.index, now);
            c.Rect(at.bar0, mid - 2, at.bar1 - at.bar0, 4, on ? RGB(176, 180, 190) : RGB(48, 55, 76));
            c.Rect(std::min(middle, x), mid - 2, std::abs(x - middle), 4, corner ? RGB(58, 116, 236) : RGB(222, 36, 54));
            c.Rect(middle - 1, mid - 6, 2, 12, on ? RGB(120, 124, 134) : RGB(90, 98, 122));
            c.Rect(x - 3.5f, mid - 8.5f, 7, 17, on ? kTapeInk : kWhite);
        }
        c.Text(Type::Text, 20, w / 2 + 4, mid, lit ? kTape : kWhite, TextOf(hwnd), 0.5f);
        c.Rect(0, h - 1, w, 1, RGB(43, 49, 68));
    }

    // ---- Drawing a control ----
    inline void PaintFace(Canvas& c, wchar_t which, float x, float y, float r)
    {
        if (s_padKind != 1)
        {
            c.Disc(x, y, r, which == L'A' ? RGB(62, 140, 52) : which == L'B' ? RGB(190, 36, 40) : RGB(196, 146, 16));
            c.Text(Type::Bold, r * 1.45f, x, y, RGB(255, 255, 255), std::wstring(1, which), 0.5f);
            return;
        }
        c.Disc(x, y, r, RGB(28, 29, 34));
        const float d = r * 0.42f, t = r * 0.22f;
        if (which == L'A')
        {
            c.Lines({ { x - d, y - d }, { x + d, y + d } }, RGB(120, 168, 246), t);
            c.Lines({ { x + d, y - d }, { x - d, y + d } }, RGB(120, 168, 246), t);
        }
        else if (which == L'B')
        {
            Gdiplus::Pen pen(C(RGB(246, 96, 96)), t * s_k);
            c.g->DrawEllipse(&pen, c.X(x - r * 0.5f), c.Y(y - r * 0.5f), r * s_k, r * s_k);
        }
        else
            c.Shape({ { x, y - r * 0.56f }, { x + r * 0.52f, y + r * 0.34f }, { x - r * 0.52f, y + r * 0.34f } }, RGB(74, 206, 156), 1, t);
    }
    inline void PaintPrompts(Canvas& c)
    {
        // c's origin is the page's: this control covers the footer.
        const float x0 = 44, x1 = 1236, y = 626, h = 40, mid = y + h / 2 + 1;
        c.Shape({ { x0 + 15, y }, { x1, y }, { x1 - 15, y + h }, { x0, y + h } }, kPaper);
        c.Torn(x0 + 17, x1 - 2, y + 0.5f, -1, 0, 3.4f, kPaper, 11);
        c.Shape({ { x0, y + h }, { x1 - 15, y + h }, { x1 - 16, y + h + 3 }, { x0 - 1, y + h + 3 } }, kRed);
        float x = 82;
        auto words = [&](const wchar_t* text) { x += c.Text(Type::Bold, 20, x, mid, RGB(17, 17, 17), text) + 26; };
        auto cap = [&](const wchar_t* text) {
            const float w = Width(Type::Bold, 16, text) + 16;
            c.Round(x, mid - 12, w, 24, 6, RGB(43, 44, 49));
            c.Text(Type::Bold, 16, x + w / 2, mid, RGB(255, 255, 255), text, 0.5f);
            x += w + 8;
        };
        auto button = [&](wchar_t which) { PaintFace(c, which, x + 12, mid, 12), x += 32; };
        RowData* d = s_lit ? Data(s_lit) : nullptr;
        const bool list = !d || d->kind == Kind::Tab, lab = d && d->kind == Kind::Lab;
        if (s_padKind == 2)
        {
            cap(L"Arrows"), words(L"Move and change");
            cap(L"Enter"), words(L"Select");
            if (lab)
                cap(L"C"), words(L"Other corner");
            cap(L"Esc"), words(L"Close");
        }
        else
        {
            const bool ps = s_padKind == 1;
            button(L'A'), words(list ? L"Options" : L"Change");
            button(L'B'), words(L"Sections");
            cap(ps ? L"L1 / R1" : L"LB / RB"), words(L"Section");
            if (lab)
                button(L'Y'), words(L"Other corner");
            cap(ps ? L"Options" : L"Start"), words(L"Fight now");
        }
    }

    inline void PaintRow(HWND hwnd, Canvas& c)
    {
        RowData& d = *Data(hwnd);
        RECT r;
        GetWindowRect(hwnd, &r);
        MapWindowPoints(nullptr, GetParent(hwnd), reinterpret_cast<POINT*>(&r), 2);
        if (s_wall)
            c.Copy(*s_wall, r.left, r.top);
        const bool enabled = IsWindowEnabled(hwnd), lit = hwnd == s_lit && enabled;
        const float w = float(c.w) / s_k, h = float(c.h) / s_k, mid = h / 2;
        const std::wstring text = TextOf(hwnd);

        switch (d.kind)
        {
        case Kind::Help: c.Wrapped(Type::Text, 20, 0, 11, w, RGB(220, 220, 216), text); return;
        case Kind::Note:
        {
            float size = 17;
            while (size > 12 && Width(Type::Text, size, text) > w)
                size -= 0.5f;
            c.Text(Type::Text, size, d.index ? w : 0, mid, d.value ? kValue : RGB(196, 196, 192), text, d.index ? 1.0f : 0.0f);
            return;
        }
        case Kind::Prompts:
            c.ox = -float(r.left), c.oy = -float(r.top);
            PaintPrompts(c);
            return;
        case Kind::Tab:
            if (lit)
            {
                c.ox = -float(r.left), c.oy = -float(r.top);
                DrawName(c, d.index, d.index == s_section ? 2 : 1, hwnd == GetFocus());
            }
            return;
        case Kind::Foot:
        case Kind::Play:
        {
            const bool play = d.kind == Kind::Play;
            const float lean = play ? 15.0f : h * 0.22f, e = 1;
            const std::vector<Gdiplus::PointF> shape{ { lean + e, e }, { w - e, e }, { w - lean - e, h - e }, { e, h - e } };
            if (play)
            {
                c.Shape(shape, !enabled ? RGB(52, 40, 42) : lit ? RGB(232, 34, 66) : kRed);
                if (lit)
                    c.Shape(shape, kWhite, 1, 2);
                c.Text(Type::Head, 40, w / 2, mid, enabled ? RGB(255, 255, 255) : kOff, text, 0.5f, 1.2f);
            }
            else
            {
                c.Shape(shape, lit ? kGold : RGB(50, 50, 53), lit ? 1.0f : 0.94f);
                if (!lit)
                    c.Shape(shape, RGB(140, 140, 138), 1, 1.3f);
                c.Text(Type::Head, 16, w / 2, mid, lit ? kInk : kWhite, Upper(text), 0.5f, 0.5f);
            }
            return;
        }
        case Kind::Lab: PaintLab(hwnd, c, d); return;
        default: break;
        }

        // An option: its label, then the value at the right.
        if (lit)
            c.Rect(0, 0, w, h, kGold);
        const COLORREF ink = !enabled ? kOff : lit ? kInk : kValue;
        c.Text(Type::Text, 23, 22, mid, !enabled ? kOff : lit ? kInk : kWhite, text);
        if (d.kind == Kind::Slider)
        {
            const float x1 = w - 88, x0 = x1 - 170, x = x0 + (x1 - x0) * float(d.value - d.lo) / float(std::max(1, d.hi - d.lo));
            c.Rect(x0, mid - 2.5f, x1 - x0, 5, lit ? RGB(120, 96, 34) : RGB(112, 112, 114));
            c.Rect(x0, mid - 2.5f, x - x0, 5, ink);
            c.Rect(x - 3.5f, mid - 9, 7, 18, lit ? kInk : kWhite);
            c.Text(Type::Bold, 23, w - 22, mid, ink, std::to_wstring(d.value) + d.suffix, 1);
            return;
        }
        const bool off = d.kind == Kind::Check && !d.value, arrows = lit && d.kind != Kind::Button;
        const std::wstring value = d.kind == Kind::Button ? d.button : d.kind == Kind::Check ? (d.value ? L"On" : L"Off")
                                   : d.value >= 0 && size_t(d.value) < d.items.size() ? d.items[size_t(d.value)] : L"";
        float size = 23;
        const float room = w - 70 - Width(Type::Text, 23, text);
        while (size > 14 && Width(Type::Bold, size, value) > room)
            size -= 0.5f;
        const float right = w - (arrows ? 40 : 22), tw = c.Text(Type::Bold, size, right, mid, off && !lit ? kDim : ink, value, 1);
        if (arrows)
        {
            PaintArrow(c, right - tw - 15, mid, -1, kInk);
            PaintArrow(c, w - 25, mid, 1, kInk);
        }
    }

    // ---- The list that opens from a row (an owner-drawn menu) ----
    struct MenuItem { int id; std::wstring text; bool current; };   // id 0: a line
    inline std::vector<MenuItem> s_menuItems;
    inline bool s_byKey = false;   // opened with a key (or a controller, which sends keys): the current choice starts lit
    inline int PickFrom(HWND owner, const std::vector<MenuItem>& items, POINT at, UINT align)
    {
        s_menuItems = items;
        int current = 0;
        for (size_t i = 0; i < items.size(); i++)
            if (items[i].current)
                current = int(i);
        static HBRUSH back = CreateSolidBrush(RGB(28, 28, 31));
        HMENU menu = CreatePopupMenu();
        MENUINFO mi{ sizeof(mi) };
        mi.fMask = MIM_BACKGROUND;
        mi.hbrBack = back;
        SetMenuInfo(menu, &mi);
        for (size_t i = 0; i < s_menuItems.size(); i++)
            AppendMenuW(menu, MF_OWNERDRAW | (s_menuItems[i].id ? 0 : MF_DISABLED), UINT_PTR(s_menuItems[i].id), LPCWSTR(i));
        if (s_byKey)
        {
            MSG typed;   // the Enter that opened the list would choose from it
            while (PeekMessageW(&typed, nullptr, WM_CHAR, WM_CHAR, PM_REMOVE)) {}
            for (int i = 0; i <= current; i++)
                PostMessageW(owner, WM_KEYDOWN, VK_DOWN, 0);
        }
        s_byKey = false;
        const int pick = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_TOPALIGN | align, at.x, at.y, 0, owner, nullptr);
        DestroyMenu(menu);
        return pick;
    }
    inline POINT Below(HWND row, float x)   // x: units from the row's left
    {
        RECT r;
        GetWindowRect(row, &r);
        return { r.left + K(x), r.bottom };
    }
    // For the window's WM_MEASUREITEM / WM_DRAWITEM.
    inline bool MenuMessage(UINT msg, LPARAM lp)
    {
        if (msg == WM_MEASUREITEM)
        {
            auto& m = *reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (m.CtlType != ODT_MENU || m.itemData >= s_menuItems.size())
                return false;
            m.itemWidth = UINT(std::max(K(Width(Type::Text, 21, s_menuItems[m.itemData].text) + 30), K(200)));
            m.itemHeight = UINT(s_menuItems[m.itemData].id ? K(33) : K(12));
            return true;
        }
        if (msg == WM_DRAWITEM)
        {
            auto& d = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (d.CtlType != ODT_MENU || d.itemData >= s_menuItems.size())
                return false;
            const MenuItem& item = s_menuItems[d.itemData];
            const int w = d.rcItem.right - d.rcItem.left, h = d.rcItem.bottom - d.rcItem.top;
            Canvas c(w, h);
            const float uw = w / s_k, uh = h / s_k;
            const bool hot = item.id && (d.itemState & ODS_SELECTED);
            c.Rect(0, 0, uw, uh, hot ? kGold : RGB(28, 28, 31));
            if (!item.id)
                c.Rect(14, uh / 2, uw - 28, 1, RGB(120, 120, 118));
            else
                c.Text(Type::Text, 21, 18, uh / 2, hot ? kInk : item.current ? kValue : kWhite, item.text);
            c.Finish();
            BitBlt(d.hDC, d.rcItem.left, d.rcItem.top, w, h, c.dc, 0, 0, SRCCOPY);
            return true;
        }
        return false;
    }

    // ---- What a control does ----
    inline void Clicked(HWND h) { SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), LPARAM(h)); }
    inline void Chosen(HWND h) { SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), CBN_SELCHANGE), LPARAM(h)); }

    inline void LabUse(int corner, const wet::fighterlab::Build& b)
    {
        s_lab.corner[corner] = b;
        s_labChanged = true;
        for (HWND row : s_sections[size_t(s_section)].rows)
            InvalidateRect(row, nullptr, FALSE);
    }
    inline void LabSet(HWND h, int index, int corner, int percent)
    {
        s_lab.corner[corner].v[index] = wet::fighterlab::Valid(index, percent / 100.0f);
        s_labChanged = true;
        InvalidateRect(h, nullptr, FALSE);
        if (!s_sections[size_t(s_section)].rows.empty())
            InvalidateRect(s_sections[size_t(s_section)].rows[0], nullptr, FALSE);   // the name: Normal / Custom
    }
    // One step left or right. Lists stop at their ends, and left is off and right is on
    // for a switch: going round took Left on the first language to the last one, when it
    // was meant as the way back to the sections. False: there was nothing further.
    inline bool Change(HWND h, int by)
    {
        RowData& d = *Data(h);
        if (d.kind == Kind::Lab)
        {
            if (d.index >= 0)
                LabSet(h, d.index, s_corner, wet::fighterlab::Step(d.index, int(std::lround(s_lab.corner[s_corner].v[d.index] * 100)), by));
            else if (d.index == kLabFighter)
            {
                const auto all = LabFighters();
                const int at = LabPick(s_corner, all), to = at < 0 ? 0 : std::clamp(at + by, 0, int(all.size()) - 1);
                if (to == at)
                    return false;
                LabUse(s_corner, all[size_t(to)].build);
            }
            return true;
        }
        if (d.kind == Kind::Check || d.kind == Kind::List)
        {
            const int to = std::clamp(d.value + by, 0, d.kind == Kind::Check ? 1 : std::max(0, int(d.items.size()) - 1));
            if (to == d.value)
                return false;
            d.value = to;
        }
        else if (d.kind == Kind::Slider)
            d.value = std::clamp(d.value + by * std::max(1, (d.hi - d.lo) / 100), d.lo, d.hi);
        InvalidateRect(h, nullptr, FALSE);
        if (d.kind == Kind::List)
            Chosen(h);
        return true;
    }
    inline void Press(HWND h)
    {
        RowData& d = *Data(h);
        if (d.kind == Kind::Check)
            Change(h, d.value ? -1 : 1);
        else if (d.kind == Kind::List)
        {
            std::vector<MenuItem> items;
            for (size_t i = 0; i < d.items.size(); i++)
                items.push_back({ int(i) + 1, d.items[i], int(i) == d.value });
            if (int pick = PickFrom(GetParent(h), items, Below(h, kPanelW - 8), TPM_RIGHTALIGN))
            {
                d.value = pick - 1;
                Chosen(h);
            }
            InvalidateRect(h, nullptr, FALSE);
        }
        else if (d.kind == Kind::Lab)
        {
            if (d.index == kLabSave && s_labSave)
                s_labSave(s_corner);
            else if (d.index == kLabFighter)
            {
                const auto all = LabFighters();
                const int at = LabPick(s_corner, all);
                std::vector<MenuItem> items;
                for (size_t i = 0; i < all.size(); i++)
                    items.push_back({ int(i) + 1, all[i].name, int(i) == at });
                const float w = kLabW - 40;
                if (int pick = PickFrom(GetParent(h), items, Below(h, s_corner ? CellOf(1, w).x0 : CellOf(0, w).x1), s_corner ? TPM_LEFTALIGN : TPM_RIGHTALIGN))
                    LabUse(s_corner, all[size_t(pick) - 1].build);
            }
        }
        else if (d.kind != Kind::Slider)
            Clicked(h);
    }
    inline void OtherCorner(HWND h)
    {
        s_corner = 1 - s_corner;
        InvalidateRect(h, nullptr, FALSE);
    }

    inline LRESULT CALLBACK RowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        RowData* d = Data(h);
        if (!d)
            return DefWindowProcW(h, msg, wp, lp);
        const bool still = d->kind == Kind::Help || d->kind == Kind::Note || d->kind == Kind::Prompts;
        RECT size;
        GetClientRect(h, &size);
        const float w = float(size.right) / s_k;
        auto drag = [&](float x) {
            if (d->kind == Kind::Lab)
            {
                const Cell at = CellOf(s_corner, w);
                LabSet(h, d->index, s_corner, LabFrom(d->index, std::clamp((x - at.bar0) / (at.bar1 - at.bar0), 0.0f, 1.0f)));
                return;
            }
            const float x1 = w - 88, x0 = x1 - 170;
            d->value = d->lo + int(std::lround(std::clamp((x - x0) / (x1 - x0), 0.0f, 1.0f) * float(d->hi - d->lo)));
            InvalidateRect(h, nullptr, FALSE);
        };
        switch (msg)
        {
        case WM_NCDESTROY:
            if (s_lit == h) s_lit = nullptr;
            if (s_help == h) s_help = nullptr;
            if (s_prompts == h) s_prompts = nullptr;
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            delete d;
            break;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            Canvas c(size.right, size.bottom);
            PaintRow(h, c);
            c.Finish();
            BitBlt(dc, 0, 0, size.right, size.bottom, c.dc, 0, 0, SRCCOPY);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_SETTEXT:
        case WM_ENABLE: InvalidateRect(h, nullptr, FALSE); break;
        case WM_NCHITTEST: return still ? HTTRANSPARENT : HTCLIENT;
        case WM_GETDLGCODE:
        {
            LRESULT code = DLGC_WANTARROWS | DLGC_WANTCHARS;
            if (lp && reinterpret_cast<MSG*>(lp)->message == WM_KEYDOWN && wp == VK_RETURN)
                code |= DLGC_WANTMESSAGE;
            return code;
        }
        case WM_SETFOCUS: Light(h); InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_MOUSEMOVE:
        {
            // Only when the mouse really moved: a list closing over a row must not choose it.
            // Nor must the window opening under it.
            POINT now;
            GetCursorPos(&now);
            static POINT last = now;
            const float x = GET_X_LPARAM(lp) / s_k;
            if (now.x != last.x || now.y != last.y)
            {
                Light(h);
                if (d->kind == Kind::Lab && !d->dragging)
                    if (const int corner = x > w / 2 ? 1 : 0; corner != s_corner)
                        OtherCorner(h);
            }
            last = now;
            if (d->dragging)
                drag(x);
            return 0;
        }
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONDOWN:
        {
            SetFocus(h);
            const float x = GET_X_LPARAM(lp) / s_k;
            if (d->kind == Kind::Slider || (d->kind == Kind::Lab && d->index >= 0))
            {
                const Cell at = CellOf(s_corner, w);
                const float x0 = d->kind == Kind::Lab ? at.bar0 : w - 258, x1 = d->kind == Kind::Lab ? at.bar1 : w - 88;
                if (x > x0 - 12 && x < x1 + 12)
                {
                    d->dragging = true;
                    SetCapture(h);
                    drag(x);
                }
                else if (d->kind == Kind::Lab && x > at.x0 && x < at.x1)
                    Change(h, x < (s_corner ? at.text + 20 : at.text - Width(Type::Bold, 22, LabText(d->index, s_corner)) / 2) ? -1 : 1);
                return 0;
            }
            if (d->kind == Kind::List)
            {
                const std::wstring now = d->value >= 0 && size_t(d->value) < d->items.size() ? d->items[size_t(d->value)] : L"";
                if (x > w - 38)
                    return Change(h, 1), 0;
                if (std::abs(x - (w - 55 - Width(Type::Bold, 23, now))) < 12)
                    return Change(h, -1), 0;
            }
            Press(h);
            return 0;
        }
        case WM_LBUTTONUP:
            if (d->dragging)
                ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED: d->dragging = false; return 0;
        case WM_MOUSEWHEEL: return SendMessageW(GetParent(h), msg, wp, lp);
        case WM_KEYDOWN:
        {
            Light(h);   // the keyboard's place, not the mouse's
            HWND window = GetParent(h);
            const int row = RowOf(h), rows = int(s_sections[size_t(s_section)].rows.size());
            const auto foot = std::find(s_feet.begin(), s_feet.end(), h);
            switch (wp)
            {
            case VK_LEFT:
            case VK_RIGHT:
                if (d->kind == Kind::Tab)
                {
                    if (wp == VK_RIGHT)
                        FocusRow(window, s_sections[size_t(s_section)].scroll);
                }
                else if (foot != s_feet.end())
                {
                    const int to = int(foot - s_feet.begin()) + (wp == VK_LEFT ? -1 : 1);
                    if (to >= 0 && to < int(s_feet.size()) && IsWindowEnabled(s_feet[size_t(to)]))
                        SetFocus(s_feet[size_t(to)]);
                    else if (to < 0)
                        SetFocus(s_sections[size_t(s_section)].tab);
                }
                else if (d->kind == Kind::Button || (d->kind == Kind::Lab && d->index == kLabSave))
                {
                    if (wp == VK_LEFT)
                        SetFocus(s_sections[size_t(s_section)].tab);
                }
                else
                {
                    // Left at the first value goes back to the sections (not while the key is held).
                    if (!Change(h, wp == VK_LEFT ? -1 : 1) && wp == VK_LEFT && !(lp & (1 << 30)))
                        SetFocus(s_sections[size_t(s_section)].tab);
                }
                return 0;
            case VK_UP:
            case VK_DOWN:
            {
                const int by = wp == VK_UP ? -1 : 1;
                if (d->kind == Kind::Tab)   // along the list, showing each section
                {
                    const int to = s_section + by;
                    if (to >= 0 && to < int(s_sections.size()))
                    {
                        Show(window, to);
                        SetFocus(s_sections[size_t(to)].tab);
                    }
                    else if (by > 0 && !s_feet.empty())
                        SetFocus(s_feet[0]);
                }
                else if (foot != s_feet.end())
                {
                    if (by < 0)
                        FocusRow(window, rows - 1);
                }
                else if (row + by < 0)
                    SetFocus(s_sections[size_t(s_section)].tab);
                else if (row + by >= rows)
                    SetFocus(s_feet[0]);
                else
                    FocusRow(window, row + by);
                return 0;
            }
            case 'C':
                if (d->kind == Kind::Lab)
                    OtherCorner(h);
                return 0;
            case VK_RETURN:
            case VK_SPACE:
                if (d->kind == Kind::Tab)
                    FocusRow(window, s_sections[size_t(s_section)].scroll);
                else
                {
                    s_byKey = true;
                    Press(h);
                    s_byKey = false;
                }
                return 0;
            }
            break;
        }
        // What the rows stand for.
        case CB_ADDSTRING: d->items.push_back(reinterpret_cast<const wchar_t*>(lp)); return LRESULT(d->items.size()) - 1;
        case CB_GETCURSEL:
        case BM_GETCHECK:
        case TBM_GETPOS: return d->value;
        case CB_SETCURSEL:
        case BM_SETCHECK: d->value = int(wp); InvalidateRect(h, nullptr, FALSE); return 0;
        case TBM_SETRANGE: d->lo = short(LOWORD(lp)), d->hi = short(HIWORD(lp)); return 0;
        case TBM_SETPOS: d->value = std::clamp(int(lp), d->lo, d->hi); InvalidateRect(h, nullptr, FALSE); return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    // The window as a PNG: the page, then each visible control in its place.
    inline bool Snapshot(HWND window, const wchar_t* file)
    {
        Canvas all(K(1280), K(720));
        all.Copy(*s_wall, 0, 0);
        for (HWND h = GetWindow(window, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT))
        {
            if (!Data(h) || !IsWindowVisible(h))
                continue;
            RECT r;
            GetWindowRect(h, &r);
            MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&r), 2);
            Canvas c(r.right - r.left, r.bottom - r.top);
            PaintRow(h, c);
            c.Finish();
            BitBlt(all.dc, r.left, r.top, c.w, c.h, c.dc, 0, 0, SRCCOPY);
        }
        all.Finish();
        Gdiplus::Bitmap picture(all.w, all.h, all.w * 4, PixelFormat32bppRGB, all.bits);
        const CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
        return picture.Save(file, &png, nullptr) == Gdiplus::Ok;
    }

    inline void Register(HINSTANCE instance)
    {
        static ULONG_PTR token;
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&token, &input, nullptr);
        WNDCLASSEXW wc{ sizeof(wc) };
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = RowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClass;
        RegisterClassExW(&wc);
    }

    // x, y, w, h: units of the page.
    inline HWND Make(HWND parent, Kind kind, int id, const wchar_t* text, float x, float y, float w, float h, const wchar_t* help = L"", int index = 0)
    {
        const bool still = kind == Kind::Help || kind == Kind::Note || kind == Kind::Prompts;
        HWND c = CreateWindowExW(0, kClass, text, WS_CHILD | WS_VISIBLE | (still ? 0 : WS_TABSTOP), K(x), K(y), K(x + w) - K(x), K(y + h) - K(y), parent,
                                 reinterpret_cast<HMENU>(intptr_t(id)), GetModuleHandleW(nullptr), nullptr);
        auto* d = new RowData;
        d->kind = kind;
        d->help = help;
        d->index = index;
        SetWindowLongPtrW(c, GWLP_USERDATA, LONG_PTR(d));
        if (kind == Kind::Help)
            s_help = c;
        else if (kind == Kind::Prompts)
            s_prompts = c;
        else if (kind == Kind::Foot || kind == Kind::Play)
            s_feet.push_back(c);
        return c;
    }
}
