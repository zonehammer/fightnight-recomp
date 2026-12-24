// Fight Night Champion's button icons, drawn fresh for PlayStation controllers and for
// the keyboard and mouse, in the look of the game's own: glossy silver shapes, black
// lettering, a dark outline. Plain functions with no runtime dependencies, so the result
// can be checked offline (fnc_prompts.cpp puts them in the game).
#pragma once
#include "prompt_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace wet::fnc_prompt_art
{
    using prompt_art::Label;
    using prompt_art::Rgba;
    using prompt_art::Symbol;

    enum class Shape { Face, Shoulder, Trigger, Stick, StickSide, StickPress, Pad, Dpad, Pill, Guide };
    enum Dir : int { None = 0, U = 1, D = 2, L = 4, R = 8 };

    struct Icon
    {
        const char* name;
        uint64_t hash;      // FNV-64 of the texture as the game loads it
        int w, h;           // the texture
        int vw, vh;         // the part of it that is shown (from the top left)
        Shape shape;
        Symbol sym;         // the pad button (LStick / RStick for the sticks, Up for the d-pad)
        int dirs;           // arrows around it
    };

    inline const std::vector<Icon>& Icons()
    {
        using S = Symbol;
        static const std::vector<Icon> kIcons = {
            { "A", 0x34C2B64360C96331ull, 32, 32, 22, 22, Shape::Face, S::Cross, 0 },
            { "A", 0xD56D6647B64A9874ull, 32, 32, 22, 22, Shape::Face, S::Cross, 0 },
            { "B", 0xC762420E4180BCB9ull, 32, 32, 22, 22, Shape::Face, S::Circle, 0 },
            { "B", 0x5004C3C3D3602AD1ull, 32, 32, 22, 22, Shape::Face, S::Circle, 0 },
            { "X", 0x625FB2DED6419900ull, 32, 32, 22, 22, Shape::Face, S::Square, 0 },
            { "Y", 0x0FBE81AB4A102E81ull, 32, 32, 22, 22, Shape::Face, S::Triangle, 0 },
            { "LB", 0xADE92B00D8CB7AD1ull, 36, 32, 32, 22, Shape::Shoulder, S::L1, 0 },
            { "RB", 0x34D0DC3C9D107974ull, 36, 32, 33, 22, Shape::Shoulder, S::R1, 0 },
            { "LT", 0x3B5CD22E1FE1F30Dull, 32, 32, 30, 28, Shape::Trigger, S::L2, 0 },
            { "RT", 0x7D4913973BC53820ull, 32, 32, 30, 28, Shape::Trigger, S::R2, 0 },
            { "Back", 0xD29FD8B0F27924D5ull, 32, 32, 26, 22, Shape::Pill, S::Back, 0 },
            { "Start", 0xD080C3E194C8A19Cull, 32, 32, 26, 22, Shape::Pill, S::Start, 0 },
            { "Guide", 0x0EA7DC894395003Cull, 32, 32, 28, 29, Shape::Guide, S::None, 0 },
            { "Controller", 0x26A2086D0CF70375ull, 64, 48, 64, 46, Shape::Pad, S::None, 0 },
            { "Left stick press", 0xB113864FA453A234ull, 44, 32, 41, 28, Shape::StickPress, S::LPress, 0 },
            { "Right stick press", 0x2BCA7072FC163133ull, 44, 32, 41, 28, Shape::StickPress, S::RPress, 0 },
            { "Left stick", 0x24649151CEEB1123ull, 44, 32, 41, 28, Shape::StickSide, S::LStick, 0 },
            { "Right stick", 0xD2E7141C3C573914ull, 44, 32, 41, 28, Shape::StickSide, S::RStick, 0 },
            { "Left stick", 0xCC12563814108B00ull, 32, 32, 32, 32, Shape::Stick, S::LStick, 0 },
            { "Left stick any", 0x29A6F67E2EF9F579ull, 52, 52, 51, 51, Shape::Stick, S::LStick, U | D | L | R },
            { "Left stick down", 0xD9451402CA8D26BDull, 32, 44, 32, 42, Shape::Stick, S::LStick, D },
            { "Left stick left", 0x2BE79F8972FC00D2ull, 44, 32, 41, 31, Shape::Stick, S::LStick, L },
            { "Left stick left / right", 0x0ACC2FB3C903FD06ull, 52, 32, 51, 32, Shape::Stick, S::LStick, L | R },
            { "Left stick right", 0xC97F7F44E4820CD0ull, 44, 32, 41, 31, Shape::Stick, S::LStick, R },
            { "Left stick up", 0x7AE76EEED1196C8Bull, 32, 44, 32, 41, Shape::Stick, S::LStick, U },
            { "Left stick up / down", 0x59210FEDEFE54D8Cull, 32, 52, 31, 51, Shape::Stick, S::LStick, U | D },
            { "Right stick", 0xC67AEB2C59D76CE1ull, 32, 32, 32, 31, Shape::Stick, S::RStick, 0 },
            { "Right stick any", 0x78D30D22849B97AFull, 52, 52, 51, 51, Shape::Stick, S::RStick, U | D | L | R },
            { "Right stick down", 0x6208CC32C18C3107ull, 32, 44, 32, 42, Shape::Stick, S::RStick, D },
            { "Right stick left", 0x1D91A0F412A746F2ull, 44, 32, 41, 31, Shape::Stick, S::RStick, L },
            { "Right stick left / right", 0x6918B5D7E9599AF0ull, 52, 32, 51, 32, Shape::Stick, S::RStick, L | R },
            { "Right stick right", 0xBFE895CBAD14A186ull, 44, 32, 41, 31, Shape::Stick, S::RStick, R },
            { "Right stick up", 0x7A84C8A2102FDA22ull, 32, 44, 32, 41, Shape::Stick, S::RStick, U },
            { "Right stick up / down", 0xC9D192A5AF754317ull, 32, 52, 31, 51, Shape::Stick, S::RStick, U | D },
            { "D-pad", 0x11DEA674727D272Bull, 32, 32, 31, 31, Shape::Dpad, S::Up, 0 },
            { "D-pad any", 0xB2C73CE83CDEDA2Eull, 52, 52, 50, 50, Shape::Dpad, S::Up, U | D | L | R },
            { "D-pad down", 0xE558EBFF5B76E037ull, 32, 44, 32, 41, Shape::Dpad, S::Up, D },
            { "D-pad left", 0xCF8F0F4F722B9716ull, 40, 32, 40, 31, Shape::Dpad, S::Up, L },
            { "D-pad left / right", 0xB1EC2913C830A9CDull, 52, 32, 50, 31, Shape::Dpad, S::Up, L | R },
            { "D-pad left / right / down", 0x8B55BEBA96698883ull, 52, 44, 50, 41, Shape::Dpad, S::Up, L | R | D },
            { "D-pad right", 0x00DCC26B6C1BA712ull, 40, 32, 40, 31, Shape::Dpad, S::Up, R },
            { "D-pad up", 0x4E773DF25D66C383ull, 32, 44, 32, 41, Shape::Dpad, S::Up, U },
            { "D-pad up / down", 0x9214634F7D89B4AEull, 32, 52, 32, 50, Shape::Dpad, S::Up, U | D },
        };
        return kIcons;
    }

    // ---- Drawing: yes / no shapes at eight times the size, then averaged down ----
    constexpr int kFine = 8;
    struct Canvas
    {
        int w, h;                       // texels
        std::vector<uint8_t> shape, ink, colour;
        std::array<float, 3> tint{ 0, 0, 0 };   // of `colour`
        bool soft = false;              // one even shade, not the buttons' shine
        bool dark = false;              // a black button (PlayStation's face buttons) rather than silver
        Canvas(int w_, int h_) : w(w_), h(h_), shape(size_t(w_) * h_ * kFine * kFine), ink(shape), colour(shape) {}
        void Fill(std::vector<uint8_t>& layer, const std::function<bool(float, float)>& in, uint8_t v = 1)
        {
            for (int y = 0; y < h * kFine; y++)
                for (int x = 0; x < w * kFine; x++)
                    if (in((x + 0.5f) / kFine, (y + 0.5f) / kFine))
                        layer[size_t(y) * w * kFine + x] = v;
        }
    };

    inline std::function<bool(float, float)> RoundRect(float x0, float y0, float x1, float y1, float r)
    {
        return [=](float x, float y) {
            if (x < x0 || x > x1 || y < y0 || y > y1)
                return false;
            const float qx = std::max({ x0 + r - x, x - (x1 - r), 0.0f }), qy = std::max({ y0 + r - y, y - (y1 - r), 0.0f });
            return qx * qx + qy * qy <= r * r;
        };
    }
    inline std::function<bool(float, float)> Disc(float cx, float cy, float r)
    {
        return [=](float x, float y) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; };
    }
    inline std::function<bool(float, float)> Strokes(std::vector<prompt_art::Seg> segs, float width, std::vector<prompt_art::Box> boxes = {})
    {
        return [=](float x, float y) {
            for (auto& s : segs)
                if (prompt_art::SegDist(x, y, s) <= width * 0.5f)
                    return true;
            for (auto& b : boxes)
                if (x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1)
                    return true;
            return false;
        };
    }
    // Lettering as tall as the box allows.
    inline void Letters(Canvas& c, const std::string& text, float cx, float cy, float bw, float bh, float weight = 0.2f)
    {
        const int n = int(text.size());
        if (!n)
            return;
        const float th = std::min(bh, bw / (n * 0.62f + (n - 1) * 0.30f)), cw = th * 0.62f, gap = th * 0.30f;
        std::vector<prompt_art::Seg> segs;
        float x = cx - (n * cw + (n - 1) * gap) * 0.5f;
        for (char ch : text)
        {
            prompt_art::Glyph(ch, x, cy - th * 0.5f, th, th, segs);
            x += cw + gap;
        }
        c.Fill(c.ink, Strokes(segs, std::max(1.3f, th * weight)));
    }
    // An arrowhead like the ones the game puts round its sticks: a bent bar.
    inline void Arrow(Canvas& c, int dir, float cx, float cy, float half, float depth, float thick)
    {
        std::vector<prompt_art::Seg> segs;
        const float s = dir == U || dir == L ? 1.0f : -1.0f;
        if (dir == U || dir == D)
            segs = { { cx - half, cy + s * depth * 0.5f, cx, cy - s * depth * 0.5f }, { cx, cy - s * depth * 0.5f, cx + half, cy + s * depth * 0.5f } };
        else
            segs = { { cx + s * depth * 0.5f, cy - half, cx - s * depth * 0.5f, cy }, { cx - s * depth * 0.5f, cy, cx + s * depth * 0.5f, cy + half } };
        c.Fill(c.shape, Strokes(segs, thick));
    }
    inline void Mouse(Canvas& c, float cx, float cy, float height, int button)
    {
        const float mh = height, mw = mh * 0.70f, x0 = cx - mw / 2, x1 = cx + mw / 2, y0 = cy - mh / 2, y1 = cy + mh / 2, split = y0 + mh * 0.42f;
        c.Fill(c.shape, RoundRect(x0, y0, x1, y1, mw * 0.48f));
        const float line = std::max(1.2f, mw * 0.09f);
        c.Fill(c.ink, Strokes({ { x0, split, x1, split }, { cx, y0, cx, split } }, line));
        auto body = RoundRect(x0, y0, x1, y1, mw * 0.48f);
        if (button == 0 || button == 1)
            c.Fill(c.ink, [=](float x, float y) { return body(x, y) && y < split && (button == 0 ? x < cx : x > cx); });
        else if (button == 2)
            c.Fill(c.ink, RoundRect(cx - mw * 0.14f, y0 + mh * 0.09f, cx + mw * 0.14f, split - mh * 0.05f, mw * 0.12f));
    }
    // One key with its name on.
    inline void Key(Canvas& c, const Label& label, float x0, float y0, float x1, float y1)
    {
        if (label.kind == Label::Kind::Mouse)
            return Mouse(c, (x0 + x1) / 2, (y0 + y1) / 2, y1 - y0, label.mouseButton);
        c.Fill(c.shape, RoundRect(x0, y0, x1, y1, std::min(x1 - x0, y1 - y0) * 0.2f));
        Letters(c, label.text, (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) * 0.80f, (y1 - y0) * 0.60f, label.text.size() > 2 ? 0.17f : 0.2f);
    }

    // The picture: silver lit from above (or black), the lettering, and a dark outline round it all.
    inline std::vector<Rgba> Finish(const Canvas& c)
    {
        std::vector<Rgba> out(size_t(c.w) * c.h);
        const int W = c.w * kFine, H = c.h * kFine;
        // How far down the shape each fine row is, for the light.
        int top = H, bottom = 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (c.shape[size_t(y) * W + x])
                {
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
        // The outline: anything within a texel or so of the shape.
        const int reach = kFine + kFine / 4;
        std::vector<uint8_t> across(c.shape.size()), line(c.shape.size());
        auto spread = [&](const std::vector<uint8_t>& from, std::vector<uint8_t>& to, bool rows) {
            const int outer = rows ? H : W, inner = rows ? W : H;
            for (int o = 0; o < outer; o++)
            {
                int last = -100000;
                auto at = [&](int i) { return rows ? size_t(o) * W + i : size_t(i) * W + o; };
                for (int i = 0; i < inner; i++)
                {
                    if (from[at(i)]) last = i;
                    if (i - last <= reach) to[at(i)] = 1;
                }
                last = 100000;
                for (int i = inner - 1; i >= 0; i--)
                {
                    if (from[at(i)]) last = i;
                    if (last - i <= reach) to[at(i)] = 1;
                }
            }
        };
        spread(c.shape, across, true);
        std::vector<uint8_t> down(c.shape.size());
        spread(c.shape, down, false);
        for (size_t i = 0; i < line.size(); i++)
            line[i] = across[i] | down[i];
        for (int y = 0; y < c.h; y++)
            for (int x = 0; x < c.w; x++)
            {
                float r = 0, g = 0, b = 0, a = 0;
                for (int sy = 0; sy < kFine; sy++)
                    for (int sx = 0; sx < kFine; sx++)
                    {
                        const int fy = y * kFine + sy;
                        const size_t i = size_t(fy) * W + x * kFine + sx;
                        float cr, cg, cb;
                        if (c.colour[i])
                            cr = c.tint[0], cg = c.tint[1], cb = c.tint[2];
                        else if (c.ink[i])
                            cr = cg = cb = 14;
                        else if (c.shape[i])
                        {
                            const float t = float(fy - top) / float(std::max(1, bottom - top));
                            const float v = c.soft ? 250 - 52 * t : c.dark ? (t < 0.5f ? 74 - 44 * t : 40 - 18 * t) : (t < 0.62f ? 252 - 26 * t : 214 - 34 * t);
                            cr = cg = cb = v;
                        }
                        else if (line[i])
                            cr = cg = cb = 18;
                        else
                            continue;
                        r += cr; g += cg; b += cb; a++;
                    }
                Rgba& p = out[size_t(y) * c.w + x];
                if (a > 0)
                    p = { uint8_t(r / a), uint8_t(g / a), uint8_t(b / a), uint8_t(a * 255 / (kFine * kFine)) };
                else
                    p = { 18, 18, 18, 0 };
            }
        return out;
    }

    inline std::array<float, 3> SymbolTint(Symbol s)
    {
        switch (s)
        {
        case Symbol::Cross: return { 120, 168, 246 };
        case Symbol::Circle: return { 246, 96, 96 };
        case Symbol::Square: return { 238, 138, 200 };
        default: return { 70, 214, 172 };
        }
    }
    inline void PlayStationFace(Canvas& c, Symbol s, float cx, float cy, float r)
    {
        c.dark = true;
        c.Fill(c.shape, Disc(cx, cy, r));
        c.tint = SymbolTint(s);
        const float k = r * 0.52f, width = std::max(1.5f, r * 0.24f);
        if (s == Symbol::Cross)
            c.Fill(c.colour, Strokes({ { cx - k, cy - k, cx + k, cy + k }, { cx + k, cy - k, cx - k, cy + k } }, width));
        else if (s == Symbol::Circle)
            c.Fill(c.colour, [=](float x, float y) { return std::fabs(std::hypot(x - cx, y - cy) - r * 0.56f) <= width / 2; });
        else if (s == Symbol::Square)
            c.Fill(c.colour, Strokes({ { cx - k, cy - k, cx + k, cy - k }, { cx + k, cy - k, cx + k, cy + k }, { cx + k, cy + k, cx - k, cy + k }, { cx - k, cy + k, cx - k, cy - k } }, width));
        else
            c.Fill(c.colour, Strokes({ { cx, cy - r * 0.64f, cx + r * 0.60f, cy + r * 0.38f }, { cx + r * 0.60f, cy + r * 0.38f, cx - r * 0.60f, cy + r * 0.38f }, { cx - r * 0.60f, cy + r * 0.38f, cx, cy - r * 0.64f } }, width));
    }

    // Where the stick or d-pad itself goes, with room left for its arrows.
    struct Middle { float cx, cy, r; };
    inline Middle PlaceArrows(Canvas& c, const Icon& icon)
    {
        const float x0 = 1.5f, y0 = 1.5f, x1 = icon.vw - 1.5f, y1 = icon.vh - 1.5f, room = 10.0f;
        const float left = x0 + (icon.dirs & L ? room : 0), right = x1 - (icon.dirs & R ? room : 0);
        const float up = y0 + (icon.dirs & U ? room : 0), down = y1 - (icon.dirs & D ? room : 0);
        Middle m{ (left + right) / 2, (up + down) / 2, std::min(right - left, down - up) / 2 };
        const float half = std::min(8.0f, m.r * 0.72f);
        if (icon.dirs & U) Arrow(c, U, m.cx, y0 + 3.4f, half, 4.4f, 3.4f);
        if (icon.dirs & D) Arrow(c, D, m.cx, y1 - 3.4f, half, 4.4f, 3.4f);
        if (icon.dirs & L) Arrow(c, L, x0 + 3.4f, m.cy, half, 4.4f, 3.4f);
        if (icon.dirs & R) Arrow(c, R, x1 - 3.4f, m.cy, half, 4.4f, 3.4f);
        return m;
    }

    // The icon for a PlayStation controller. False: the game's own does as it is.
    inline bool PlayStation(const Icon& icon, std::vector<Rgba>& out)
    {
        Canvas c(icon.w, icon.h);
        const float w = float(icon.vw), h = float(icon.vh), cx = w / 2, cy = h / 2;
        switch (icon.shape)
        {
        case Shape::Face: PlayStationFace(c, icon.sym, cx, cy, 9.7f); break;
        case Shape::Shoulder:
            c.Fill(c.shape, RoundRect(2, 3, w - 2, h - 2.5f, 4.0f));
            Letters(c, icon.sym == Symbol::L1 ? "L1" : "R1", cx, cy + 0.2f, w * 0.7f, 11.0f, 0.22f);
            break;
        case Shape::Trigger:
        {
            // Rounder at the top, as the triggers are.
            auto body = RoundRect(2.5f, 2, w - 2.5f, h + 6, 9.0f);
            auto foot = RoundRect(2.5f, -8, w - 2.5f, h - 2.5f, 3.0f);
            c.Fill(c.shape, [=](float x, float y) { return body(x, y) && foot(x, y); });
            Letters(c, icon.sym == Symbol::L2 ? "L2" : "R2", cx, cy + 0.6f, w * 0.66f, 13.0f, 0.22f);
            break;
        }
        case Shape::Stick:
        {
            const Middle m = PlaceArrows(c, icon);
            c.Fill(c.shape, Disc(m.cx, m.cy, m.r - 0.3f));
            c.Fill(c.ink, [=](float x, float y) { return std::fabs(std::hypot(x - m.cx, y - m.cy) - m.r * 0.80f) <= 0.55f; });
            Letters(c, icon.sym == Symbol::LStick ? "L" : "R", m.cx + (icon.sym == Symbol::LStick ? 0.4f : 0), m.cy, m.r, m.r * 0.92f, 0.24f);
            break;
        }
        case Shape::StickSide:
        case Shape::StickPress:
        {
            const bool press = icon.shape == Shape::StickPress, left = icon.sym == Symbol::LStick || icon.sym == Symbol::LPress;
            const float top = press ? 6.5f : 2.5f, bottom = top + 13.5f;
            c.Fill(c.shape, RoundRect(2.5f, top, w - 2.5f, bottom, 6.7f));
            c.Fill(c.shape, RoundRect(cx - 7, bottom + 1.8f, cx + 7, std::min(h - 1.5f, bottom + 6.0f), 1.0f));
            if (press)
                c.Fill(c.shape, [=](float x, float y) { return y >= 1.2f && y <= 5.2f && std::fabs(x - cx) <= (5.2f - y) * 1.5f; });
            Letters(c, press ? (left ? "L3" : "R3") : (left ? "L" : "R"), cx, (top + bottom) / 2, w * 0.6f, 9.6f, 0.23f);
            break;
        }
        case Shape::Pill:
            if (icon.sym == Symbol::Start)
                return false;       // a triangle to the right, the same on both
            c.Fill(c.shape, RoundRect(2, 3, w - 2, h - 3, (h - 6) / 2));
            c.Fill(c.ink, RoundRect(cx - 5, cy - 2.8f, cx + 5, cy + 2.8f, 0.6f));
            break;
        case Shape::Guide:
            c.Fill(c.shape, Disc(cx, cy, 11.8f));
            Letters(c, "PS", cx, cy, 14, 11, 0.2f);
            break;
        case Shape::Pad:
        {
            // A DualSense from the front: wide shoulders, handles that taper outwards, both
            // sticks low between them. Its right half as an outline, from the middle of the top round to
            // the middle of the bottom; the left is the same turned over.
            static const std::vector<std::array<float, 2>> half = [] {
                std::vector<std::array<float, 2>> p{ { 0, 5.6f }, { 12, 5.6f } };
                auto curve = [&](float x1, float y1, float x2, float y2, float x3, float y3) {
                    const auto from = p.back();
                    for (int i = 1; i <= 14; i++)
                    {
                        const float t = i / 14.0f, u = 1 - t, a = u * u * u, b = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;
                        p.push_back({ a * from[0] + b * x1 + d * x2 + e * x3, a * from[1] + b * y1 + d * y2 + e * y3 });
                    }
                };
                curve(14, 4.0f, 21, 3.6f, 24.0f, 5.8f);        // the shoulder
                curve(27.6f, 9.5f, 30.4f, 24.0f, 30.6f, 35.0f);   // down the outside
                curve(30.7f, 40.5f, 29.4f, 43.6f, 26.6f, 43.6f);  // the end of the handle
                curve(23.0f, 43.6f, 21.6f, 37.5f, 18.6f, 34.6f);  // and up inside it
                curve(17.2f, 33.4f, 15.6f, 33.2f, 13.5f, 33.2f);
                p.push_back({ 0, 33.2f });
                return p;
            }();
            c.soft = true;
            c.Fill(c.shape, [&](float px, float py) {
                const float x = std::fabs(px - cx);
                bool in = false;
                for (size_t i = 0, k = half.size() - 1; i < half.size(); k = i++)
                    if ((half[i][1] > py) != (half[k][1] > py) &&
                        x < (half[k][0] - half[i][0]) * (py - half[i][1]) / (half[k][1] - half[i][1]) + half[i][0])
                        in = !in;
                return in;
            });
            // The touchpad's edge, narrower at the bottom.
            auto pad = [=](float px, float py, float less) {
                return py >= 7.4f + less && py <= 19.4f - less && std::fabs(px - cx) <= 11.4f - less - (py - 7.4f) * 0.10f;
            };
            c.Fill(c.ink, [=](float px, float py) { return pad(px, py, 0) && !pad(px, py, 1.2f); });
            for (float side : { -10.2f, 10.2f })    // the sticks: a dark well with the cap in it
                c.Fill(c.ink, [=](float px, float py) {
                    const float d = std::hypot(px - cx - side, py - 26.6f);
                    return d <= 5.3f && !(d <= 3.6f && d >= 0.0f);
                });
            c.Fill(c.ink, Strokes({}, 1, { { cx - 21.0f, 11.6f, cx - 18.0f, 20.6f }, { cx - 24.0f, 14.6f, cx - 15.0f, 17.6f } }));
            for (auto [dx, dy] : { std::pair{ 0.0f, -4.0f }, { 0.0f, 4.0f }, { -4.0f, 0.0f }, { 4.0f, 0.0f } })
                c.Fill(c.ink, Disc(cx + 19.5f + dx, 16.1f + dy, 1.75f));
            break;
        }
        default: return false;      // the d-pad
        }
        out = Finish(c);
        return true;
    }

    // The icon for the keyboard and mouse. key(sym): what that pad button is on them, or
    // false; move: the four movement keys (up, left, down, right); look: the right stick
    // is the mouse.
    using KeyFor = std::function<bool(Symbol, Label&)>;
    inline bool Keyboard(const Icon& icon, const KeyFor& key, const std::array<std::string, 4>& move, bool look, std::vector<Rgba>& out)
    {
        Canvas c(icon.w, icon.h);
        const float w = float(icon.vw), h = float(icon.vh);
        Label label;
        auto text = [](const std::string& s) { Label l; l.text = s; return l; };
        switch (icon.shape)
        {
        case Shape::Face:
        case Shape::Shoulder:
        case Shape::Trigger:
        case Shape::Pill:
        case Shape::StickPress:
        {
            if (!key(icon.sym, label))
                return false;
            const bool wide = label.kind == Label::Kind::Text && label.text.size() > 1;
            const float side = std::min(w, h) - 3, half = (wide ? w - 3 : side) / 2;
            Key(c, label, w / 2 - half, h / 2 - side / 2, w / 2 + half, h / 2 + side / 2);
            break;
        }
        case Shape::Stick:
        case Shape::StickSide:
        case Shape::Dpad:
        {
            if (icon.sym == Symbol::RStick)
            {
                if (!look)
                    return false;
                const Middle m = PlaceArrows(c, icon);
                Mouse(c, m.cx, m.cy, m.r * 2 - 0.5f, -1);
                break;
            }
            std::array<Label, 4> k;     // up, left, down, right
            if (icon.shape == Shape::Dpad)
            {
                static const Symbol kDpad[4] = { Symbol::Up, Symbol::Left, Symbol::Down, Symbol::Right };
                for (int i = 0; i < 4; i++)
                    if (!key(kDpad[i], k[i]))
                        return false;
            }
            else
                for (int i = 0; i < 4; i++)
                    if ((k[i] = text(move[i])).text.empty())
                        return false;
            int dirs = icon.dirs ? icon.dirs : U | D | L | R;
            const float x0 = 1.5f, y0 = 1.5f, x1 = w - 1.5f, y1 = h - 1.5f, gap = 2.6f;
            const bool across = (dirs & (L | R)) != 0, both = (dirs & U) && across;
            const int columns = across ? (dirs == L || dirs == R ? 1 : 3) : 1, rows = both || dirs == (U | D) ? 2 : 1;
            const int used = dirs == (L | R) ? 2 : columns;
            const float size = std::min((x1 - x0 - gap * (used - 1)) / used, (y1 - y0 - gap * (rows - 1)) / rows);
            const float cx = w / 2, cy = h / 2, step = size + gap;
            auto put = [&](const Label& l, float px, float py) { Key(c, l, px - size / 2, py - size / 2, px + size / 2, py + size / 2); };
            const float low = rows == 2 ? cy + step / 2 : cy, high = rows == 2 ? cy - step / 2 : cy;
            if (dirs & U) put(k[0], cx, high);
            if (dirs & D) put(k[2], cx, low);
            if (dirs & L) put(k[1], used == 1 ? cx : used == 2 ? cx - step / 2 : cx - step, low);
            if (dirs & R) put(k[3], used == 1 ? cx : used == 2 ? cx + step / 2 : cx + step, low);
            break;
        }
        case Shape::Pad:
        {
            c.Fill(c.shape, RoundRect(3, 9, w - 3, 37, 4));
            for (int row = 0; row < 3; row++)
                for (int i = 0; i < 9; i++)
                    c.Fill(c.ink, RoundRect(7 + i * 5.7f, 13 + row * 5.6f, 7 + i * 5.7f + 3.9f, 13 + row * 5.6f + 3.7f, 0.6f));
            c.Fill(c.ink, RoundRect(18, 30, w - 18, 33.6f, 0.6f));
            break;
        }
        default: return false;
        }
        out = Finish(c);
        return true;
    }

    // The big controller on the controls screens: its four face buttons.
    struct Diagram { uint64_t hash; int w, h; float x[4], y[4]; };     // X, Y, A, B
    inline const Diagram kDiagrams[] = {
        { 0x26C73C92F0901062ull, 464, 280, { 330.0f, 367.6f, 363.1f, 400.7f }, { 140.3f, 110.3f, 168.3f, 137.9f } },
        { 0x844535A9E72D2C37ull, 448, 276, { 325.5f, 362.8f, 358.3f, 395.2f }, { 140.3f, 110.3f, 168.3f, 137.9f } },
    };
    inline void PlayStationDiagram(const Diagram& d, std::vector<Rgba>& px)
    {
        static const Symbol kSym[4] = { Symbol::Square, Symbol::Triangle, Symbol::Cross, Symbol::Circle };
        for (int i = 0; i < 4; i++)
        {
            const int size = 40, ox = int(d.x[i]) - size / 2, oy = int(d.y[i]) - size / 2;
            Canvas c(size, size);
            PlayStationFace(c, kSym[i], d.x[i] - float(ox), d.y[i] - float(oy), 16.4f);
            const std::vector<Rgba> button = Finish(c);
            for (int y = 0; y < size; y++)
                for (int x = 0; x < size; x++)
                {
                    const Rgba& s = button[size_t(y) * size + x];
                    Rgba& p = px[size_t(oy + y) * d.w + ox + x];
                    p.r = uint8_t((p.r * (255 - s.a) + s.r * s.a) / 255);
                    p.g = uint8_t((p.g * (255 - s.a) + s.g * s.a) / 255);
                    p.b = uint8_t((p.b * (255 - s.a) + s.b * s.a) / 255);
                }
        }
    }
}
