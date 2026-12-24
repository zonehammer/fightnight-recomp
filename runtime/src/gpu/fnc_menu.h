// The F1 menu: Fight Night Champion's own menus carried on, over the fight. The sections lean
// down a black slab at the left (the open one larger, in gold with a glow), the options are in
// the game's grey pop-up panel with torn white edges, and the prompts are on the torn white
// footer with the red line. Fighter Lab is a tale of the tape: red corner, blue corner.
//
// Drawn with Dear ImGui's draw lists; the lettering is built in (menu_fonts.h). Positions are on
// a 1280 x 720 page, scaled to the window. The launcher (launcher/menu_ui.h) is laid out alike.
// Only xenia_bridge.cpp includes this; what it needs from there comes through Host.
#pragma once

#include "../achievements.h"
#include "../fnc_fighterlab.h"
#include "../input.h"
#include "../keybinds.h"
#include "../menu_fonts.h"
#include "../options.h"
#include "renderer.h"
#include "wet_version.h"

#if __has_include("third_party/imgui/imgui.h")   // as Xenia's own files have it
#include "third_party/imgui/imgui.h"
#include "third_party/imgui/imgui_internal.h"
#else
#include "imgui.h"
#include "imgui_internal.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include <vector>

namespace wet::menu
{
    struct Host
    {
        std::function<void()> applyPicture;      // anti-aliasing, scaling, colours changed
        std::function<void()> watchTextures;     // gore or prompts changed
        std::function<void()> close;
        std::function<void()> quit;
        std::function<bool()> isFullscreen;
        std::function<void(bool)> setFullscreen;
        std::function<bool()> nisMissing;
        std::function<ImTextureID(uint32_t)> icon;   // an achievement's picture
    };

    // ---- Lettering ----
    // Sizes are the em size, as a page would give them; y is the middle of the capitals.
    struct Lettering { ImFont* font = nullptr; float line = 1.2f, cap = 0.7f, ascent = 1.0f; };
    inline Lettering s_anton{ nullptr, 1.505f, 0.86f, 1.176f }, s_text{ nullptr, 1.2f, 0.7f, 1.0f }, s_bold{ nullptr, 1.2f, 0.7f, 1.0f };
    constexpr float kTextPx = 52.0f;   // Barlow as built into the font texture

    // Before the font texture is made. False: Xenia's own font stays.
    inline bool LoadFonts(ImGuiIO& io)
    {
        static const ImWchar kLatin[] = { 0x0020, 0x007E, 0x00A0, 0x00FF, 0x0152, 0x0153, 0x2013, 0x2014, 0x2018, 0x2019,
                                          0x201C, 0x201D, 0x2022, 0x2022, 0x2026, 0x2026, 0x2122, 0x2122, 0 };
        static const ImWchar kCapitals[] = { 0x0020, 0x005F, 0 };
        auto add = [&](const unsigned char* data, int size, float px, const ImWchar* ranges) {
            ImFontConfig cfg;
            cfg.FontDataOwnedByAtlas = false;
            cfg.OversampleH = 1;
            cfg.OversampleV = 1;
            return io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(data), size, px, &cfg, ranges);
        };
        s_text.font = add(fonts::kBarlow, int(sizeof fonts::kBarlow), kTextPx, kLatin);
        s_bold.font = add(fonts::kBarlowBold, int(sizeof fonts::kBarlowBold), kTextPx, kLatin);
        s_anton.font = add(fonts::kAnton, int(sizeof fonts::kAnton), 110.0f, kCapitals);
        if (!s_text.font || !s_bold.font || !s_anton.font)
            s_text.font = s_bold.font = s_anton.font = nullptr;
        return s_text.font != nullptr;
    }

    class Menu
    {
    public:
        Host host;

        static constexpr ImU32 kWhite = IM_COL32(242, 242, 240, 255), kSilver = IM_COL32(228, 227, 223, 255), kDim = IM_COL32(180, 180, 176, 255),
                               kGold = IM_COL32(217, 183, 90, 255), kValue = IM_COL32(245, 179, 53, 255), kRed = IM_COL32(200, 16, 46, 255),
                               kInk = IM_COL32(11, 11, 12, 255), kPaper = IM_COL32(239, 238, 234, 255), kTape = IM_COL32(244, 197, 66, 255),
                               kRedCorner = IM_COL32(200, 20, 40, 255), kBlueCorner = IM_COL32(28, 79, 192, 255);

        // The size and spacing of everything ImGui draws by itself (lists, pop-ups), and of the
        // other overlays that share it. k: pixels per unit of the 1280 x 720 page.
        static void Style(ImGuiIO& io, float k)
        {
            if (s_text.font)
            {
                io.FontDefault = s_text.font;
                io.FontGlobalScale = 23.0f * s_text.line * k / kTextPx;
            }
            static float applied = 0;
            if (applied == k)
                return;
            applied = k;
            ImGuiStyle& st = ImGui::GetStyle();
            st = ImGuiStyle();
            st.WindowPadding = ImVec2(16, 12);
            st.FramePadding = ImVec2(10, 5);
            st.ItemSpacing = ImVec2(12, 6);
            st.ItemInnerSpacing = ImVec2(7, 5);
            st.ScrollbarSize = 10;
            st.WindowBorderSize = 0;
            st.PopupBorderSize = 1;
            st.FrameBorderSize = 0;
            st.ScaleAllSizes(k);
            auto rgb = [](int r, int g, int b, float a = 1) { return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a); };
            const ImVec4 gold = rgb(217, 183, 90), red = rgb(200, 16, 46), field = rgb(52, 52, 55), fieldHi = rgb(84, 82, 74), none(0, 0, 0, 0);
            ImVec4* c = st.Colors;
            c[ImGuiCol_Text] = rgb(242, 242, 240);
            c[ImGuiCol_TextDisabled] = rgb(184, 184, 180);
            c[ImGuiCol_WindowBg] = rgb(17, 17, 19, 0.97f);
            c[ImGuiCol_ChildBg] = none;
            c[ImGuiCol_PopupBg] = rgb(28, 28, 31, 0.98f);
            c[ImGuiCol_Border] = rgb(233, 232, 228, 0.55f);
            c[ImGuiCol_FrameBg] = field;
            c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = fieldHi;
            c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = gold;
            c[ImGuiCol_Button] = field;
            c[ImGuiCol_ButtonHovered] = fieldHi;
            c[ImGuiCol_ButtonActive] = red;
            c[ImGuiCol_Header] = rgb(217, 183, 90, 0.22f);
            c[ImGuiCol_HeaderHovered] = c[ImGuiCol_HeaderActive] = rgb(217, 183, 90, 0.42f);
            c[ImGuiCol_Separator] = rgb(255, 255, 255, 0.15f);
            c[ImGuiCol_ScrollbarBg] = none;
            c[ImGuiCol_ScrollbarGrab] = rgb(217, 183, 90, 0.55f);
            c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = gold;
            c[ImGuiCol_PlotHistogram] = red;
            c[ImGuiCol_TextSelectedBg] = rgb(217, 183, 90, 0.35f);
            c[ImGuiCol_NavHighlight] = gold;
            c[ImGuiCol_ModalWindowDimBg] = rgb(0, 0, 0, 0.6f);
        }
        static float ScaleOf(const ImGuiIO& io)
        {
            return std::max(0.5f, std::min(io.DisplaySize.x / 1280.0f, io.DisplaySize.y / 720.0f));
        }

        void Closed() { shown_ = false; }

        // ---- The controller ----
        // Every connected controller drives it: d-pad or left stick move, left / right change the
        // lit option, right or A goes from the sections to the options, B back to the sections,
        // then closes, down past the last one reaches the buttons, LB / RB change section, the
        // right stick scrolls, Y changes corner in Fighter Lab. ImGui's own way of moving (whatever
        // is nearest) is only used inside an open list or pop-up. Back + Start opens and closes
        // the menu (input.cpp).
        void FeedPad(ImGuiIO& io)
        {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
            io.KeyRepeatDelay = 0.45f;   // a slow tap moves one row, not two
            HostPadState p;
            if (OverlayPadState(p))
                io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
            else
                io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
            // One axis at a time, so pushing the stick down a little crooked doesn't change an option.
            const int reachX = side_ ? 11000 : 17000, reachY = vert_ ? 11000 : 17000;
            const bool mostlyX = std::abs(int(p.lx)) > std::abs(int(p.ly));
            const int vert = (p.buttons & 0x0002) ? 1 : (p.buttons & 0x0001) ? -1
                             : !mostlyX && p.ly < -reachY ? 1 : !mostlyX && p.ly > reachY ? -1 : 0;
            const int side = vert ? 0 : (p.buttons & 0x0004) ? -1 : (p.buttons & 0x0008) ? 1
                             : mostlyX && p.lx < -reachX ? -1 : mostlyX && p.lx > reachX ? 1 : 0;
            const double time = ImGui::GetTime();
            auto step = [time](int now, int& before, double& next, double repeat) {
                const bool fresh = now != before, go = now && (fresh || time >= next);
                if (go || fresh)
                    next = time + (fresh ? 0.4 : repeat);
                before = now;
                return go ? now : 0;
            };
            const bool sideFresh = side != side_;
            const int goSide = step(side, side_, sideNext_, 0.09), goVert = step(vert, vert_, vertNext_, 0.12);
            const uint16_t pressed = p.buttons & ~padBefore_;
            padBefore_ = p.buttons;

            const bool free = !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
            step_ = 0;
            if (free && (goSide || goVert || p.buttons))
            {
                ImGui::GetCurrentContext()->NavDisableHighlight = false;   // the controller's cursor, not the mouse's
                ImGui::GetCurrentContext()->NavDisableMouseHover = true;
            }
            if (free && toOptions_ > 0)
            {
                if (goVert)
                    pendingVert_ = goVert;   // still on its way into the options: move once there
            }
            else if (free)
            {
                const int down = goVert ? goVert : pendingVert_, foot = stopCount_ - 1;
                pendingVert_ = 0;
                if (sectionLit_ >= 0 || toSections_ > 0 || stopOn_ < 0)   // the sections (or nowhere: back to them)
                {
                    if (sectionLit_ < 0 && !toSections_)
                    {
                        if (down || goSide)
                            toSections_ = 2;
                    }
                    else if (down > 0 && section_ == sectionCount_ - 1)
                        toSections_ = 0, wantStop_ = foot, wantCol_ = 0, footFromSections_ = true;
                    else if (down && section_ + down >= 0)
                        section_ += down, toSections_ = 2;
                    else if (goSide > 0 && sideFresh)
                        toOptions_ = 2;
                }
                else if (down)
                {
                    if (down < 0 && stopOn_ == foot && (footFromSections_ || foot == 0))
                        toSections_ = 2;
                    else if (stopOn_ + down >= 0 && stopOn_ + down <= foot)
                    {
                        wantStop_ = stopOn_ + down, wantCol_ = stopOn_ == foot ? 0 : colOn_;
                        footFromSections_ = false;
                    }
                }
                else if (goSide && onValue_)
                    step_ = goSide;
                else if (goSide)
                    wantStop_ = stopOn_, wantCol_ = std::clamp(colOn_ + goSide, 0, colsOn_ - 1);
                else if ((pressed & 0x8000) && onValue_ && colsOn_ > 1)   // Y: the other corner
                    wantStop_ = stopOn_, wantCol_ = colOn_ ? 0 : 1;
            }
            io.AddKeyEvent(ImGuiKey_GamepadFaceDown, (p.buttons & 0x1000) != 0);
            io.AddKeyEvent(ImGuiKey_GamepadFaceRight, (p.buttons & 0x2000) != 0);
            io.AddKeyEvent(ImGuiKey_GamepadDpadUp, !free && goVert < 0);
            io.AddKeyEvent(ImGuiKey_GamepadDpadDown, !free && goVert > 0);
            io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, !free && goSide < 0);
            io.AddKeyEvent(ImGuiKey_GamepadDpadRight, !free && goSide > 0);
            scroll_ = free && std::abs(int(p.ry)) > 9000 ? -p.ry / 32767.0f * 900 * k_ * io.DeltaTime : 0.0f;
            if (!free && std::abs(int(p.ry)) > 9000)
                io.AddMouseWheelEvent(0, p.ry / 32767.0f * 0.35f);

            if (free && (pressed & 0x0300))   // LB, RB
            {
                section_ = (section_ + sectionCount_ + ((pressed & 0x0100) ? -1 : 1)) % sectionCount_;
                toSections_ = 2;
            }
            if ((pressed & 0x2000) && free)   // B
            {
                if (stopOn_ >= 0 || toOptions_ > 0)
                    toSections_ = 2, toOptions_ = 0;
                else
                    host.close();
            }
            if (pressed)
                takeFocus_ = true;
        }

        // ---- The page ----
        void Draw(ImGuiIO& io)
        {
            k_ = ScaleOf(io);
            Style(io, k_);
            const float k = k_;
            ox_ = std::floor((io.DisplaySize.x - 1280 * k) * 0.5f);
            oy_ = std::floor((io.DisplaySize.y - 720 * k) * 0.5f);
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);
            if (!shown_ || (takeFocus_ && !ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow)))
                ImGui::SetNextWindowFocus();   // so the controller drives this window
            takeFocus_ = false;
            if (!shown_)
            {
                toOptions_ = 0;
                toSections_ = io.BackendFlags & ImGuiBackendFlags_HasGamepad ? 3 : 0;
                capture_ = -1;
            }
            shown_ = true;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            const bool visible = ImGui::Begin("###settings", nullptr,
                                              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                                                  ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::PopStyleVar();
            if (!visible)
            {
                ImGui::End();
                return;
            }

            struct Section { const char* name; const char* note; const char* help; void (Menu::*draw)(); };
            static const Section kSections[] = {
                { "GENERAL", "Changes save by themselves", "Language, button prompts and saves.", &Menu::General },
                { "DISPLAY", "Changes save by themselves", "Window, resolution and V-Sync.", &Menu::Display },
                { "GRAPHICS", "What the picture looks like", "Anti-aliasing, scaling and the look of the picture.", &Menu::Graphics },
                { "PERFORMANCE", "Changes save by themselves", "Frame rate and shader loading.", &Menu::Performance },
                { "CONTROLS", "Changes save by themselves", "Controller, mouse and keyboard.", &Menu::Controls },
                { "CHEATS", "Changes apply straight away", "Health, stamina, gore and the round clock.", &Menu::Cheats },
                { "FIGHTER LAB", "Changes apply straight away", "Bodies and stats past the game's limits, for both corners.", &Menu::Lab },
                { "ACHIEVEMENTS", "", "What you have unlocked so far.", &Menu::Achievements },
            };
            sectionCount_ = int(std::size(kSections));
            section_ = std::clamp(section_, 0, sectionCount_ - 1);
            help_ = nullptr;
            litBefore_ = litNow_;
            litNow_ = 0;
            stopNow_ = stopOn_ = -1;
            onValue_ = false;
            seen_ = false;

            dl_ = ImGui::GetWindowDrawList();
            const ImVec2 all = io.DisplaySize;
            dl_->AddRectFilled(ImVec2(0, 0), all, IM_COL32(4, 4, 6, 168));

            // The slab, to the edge of the screen however wide it is, and its red line.
            {
                const float lean = 0.0875f, top = X(452) + Y(0) * lean, bottom = top - all.y * lean, w = std::max(2.0f, 3 * k);
                const ImVec2 slab[4] = { ImVec2(0, 0), ImVec2(top, 0), ImVec2(bottom, all.y), ImVec2(0, all.y) };
                dl_->AddConvexPolyFilled(slab, 4, IM_COL32(4, 4, 6, 238));
                const ImVec2 line[4] = { ImVec2(top, 0), ImVec2(top + w, 0), ImVec2(bottom + w, all.y), ImVec2(bottom, all.y) };
                dl_->AddConvexPolyFilled(line, 4, kRed);
            }
            Text(s_anton, 25, 58, 58, IM_COL32(201, 200, 196, 255), "BETWEEN ROUNDS", 0, 0.5f);
            DrawSections(io, kSections, sectionCount_);
            const Section& now = kSections[section_];

            // The options.
            lab_ = now.draw == &Menu::Lab;
            Text(s_anton, 34, 488, 58, kWhite, now.name);
            Text(s_text, 20, 1192, 62, IM_COL32(208, 208, 204, 255), now.note, 1);
            if (lab_)
                Tape();
            else
                Panel(kPanelX, kPanelY, kPanelW, kPanelH);
            const float headH = lab_ ? 47.0f : 6.0f, side = lab_ ? 16.0f : 0.0f;
            ImGui::SetCursorScreenPos(ImVec2(X(kPanelX + side), Y(kPanelY + headH)));
            ImGui::PushID(section_);   // each section keeps its own place
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
            if (ImGui::BeginChild("options", ImVec2((kPanelW - side * 2) * k, (kPanelH - headH - 6) * k), false,
                                  ImGuiWindowFlags_NavFlattened | ImGuiWindowFlags_NoScrollbar))
            {
                ImDrawList* page = dl_;
                dl_ = ImGui::GetWindowDrawList();
                if (scroll_ != 0)
                    ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + scroll_, 0.0f, ImGui::GetScrollMaxY()));
                at_ = ImGui::GetCursorScreenPos();
                rowW_ = (kPanelW - side * 2) * k;
                (this->*now.draw)();
                ImGui::SetCursorScreenPos(at_);
                ImGui::Dummy(ImVec2(1, 1));
                // How far down it is, when there is more than fits.
                const float more = ImGui::GetScrollMaxY(), h = ImGui::GetWindowHeight();
                dl_ = page;
                if (more > 1)
                {
                    const float x = X(kPanelX + kPanelW - side - 7), y = Y(kPanelY + headH), bar = h * h / (h + more), w = 3 * k;
                    dl_->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(255, 255, 255, 36));
                    dl_->AddRectFilled(ImVec2(x, y + (h - bar) * ImGui::GetScrollY() / more), ImVec2(x + w, y + (h - bar) * ImGui::GetScrollY() / more + bar), kGold);
                }
            }
            toOptions_ = seen_ ? toOptions_ : 0;
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopID();

            // One line or two of help for whatever is lit.
            Wrapped(s_text, 21, 488, 541, 704, IM_COL32(226, 226, 222, 255), help_ ? help_ : now.help);

            // Always in view: the three buttons.
            float x = 488;
            if (SlantButton("Reset to defaults", x, 590))
                ImGui::OpenPopup("Reset every option?");
            Stop(0);
            if (SlantButton("Handheld preset", x, 590))
                ImGui::OpenPopup("Use the handheld preset?");
            Stop(1);
            if (SlantButton("Quit to desktop", x, 590, true))
                ImGui::OpenPopup("Quit to desktop?");
            Stop(2);
            stopCount_ = stopNow_ + 1;
            wantStop_ = -1;

            Footer();
            // Close, for the mouse.
            {
                const float s = 34 * k;
                const ImVec2 lo(X(1222), Y(28));
                ImGui::SetCursorScreenPos(lo);
                ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
                if (ImGui::InvisibleButton("##close", ImVec2(s, s)))
                    host.close();
                ImGui::PopItemFlag();
                const ImU32 col = ImGui::IsItemHovered() ? kGold : kSilver;
                const ImVec2 c(lo.x + s / 2, lo.y + s / 2);
                const float d = 8 * k;
                dl_->AddLine(ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d), col, 3 * k);
                dl_->AddLine(ImVec2(c.x + d, c.y - d), ImVec2(c.x - d, c.y + d), col, 3 * k);
            }
            Popups();
            Trace(kSections[section_].name);
            ImGui::End();
        }

    private:
        static constexpr float kPanelX = 470, kPanelY = 92, kPanelW = 740, kPanelH = 426, kRowH = 46.0f, kLabRowH = 41.5f;

        float X(float x) const { return ox_ + x * k_; }
        float Y(float y) const { return oy_ + y * k_; }

        // ---- Drawing ----
        static ImU32 Fade(ImU32 c, float a)
        {
            return (c & ~IM_COL32_A_MASK) | (ImU32(((c >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT);
        }
        float Width(const Lettering& f, float size, const char* text) const
        {
            return f.font->CalcTextSizeA(size * f.line * k_, FLT_MAX, 0, text).x;
        }
        // At a place in pixels; align 0 left, 1 right, 0.5 middle. track: extra space between letters.
        float TextAt(const Lettering& f, float size, float x, float midY, ImU32 col, const char* text, float align = 0, float track = 0)
        {
            const float px = size * f.line * k_, w = Width(f, size, text) + (track > 0 ? track * k_ * float(std::strlen(text)) : 0);
            x -= w * align;
            const float top = midY + (f.cap / 2 - f.ascent) * size * k_;
            if (track <= 0)
                dl_->AddText(f.font, px, ImVec2(x, top), col, text);
            else
                for (const char* p = text; *p; p++)
                {
                    const char one[2] = { *p, 0 };
                    dl_->AddText(f.font, px, ImVec2(x, top), col, one);
                    x += f.font->CalcTextSizeA(px, FLT_MAX, 0, one).x + track * k_;
                }
            return w;
        }
        float Text(const Lettering& f, float size, float x, float y, ImU32 col, const char* text, float align = 0, float track = 0)
        {
            return TextAt(f, size, X(x), Y(y), col, text, align, track);
        }
        void Wrapped(const Lettering& f, float size, float x, float y, float w, ImU32 col, const char* text)
        {
            while (size > 16 && f.font->CalcTextSizeA(size * f.line * k_, FLT_MAX, w * k_, text).y > size * 1.2f * k_ * 2.2f)
                size -= 1;
            dl_->AddText(f.font, size * f.line * k_, ImVec2(X(x), Y(y) + (f.cap / 2 - f.ascent) * size * k_), col, text, nullptr, w * k_);
        }
        // Torn paper along a line: solid for `solid` units, then a ragged edge up to `rag` more.
        // dir -1: the ragged side is up.
        void Torn(float x0, float x1, float y, int dir, float solid, float rag, ImU32 col, uint32_t seed)
        {
            const int n = std::max(8, int((x1 - x0) / 7));
            auto noise = [&](int i) {
                uint32_t h = (uint32_t(i) + seed * 977u) * 2654435761u;
                h ^= h >> 15, h *= 2246822519u, h ^= h >> 13;
                return float(h & 1023) / 1023.0f;
            };
            auto edge = [&](int i) {   // long uneven waves with small nicks in them
                const float wave = 0.5f + 0.5f * std::sin(i * 0.31f + seed) * std::sin(i * 0.083f + seed * 2.0f);
                return solid + rag * (wave * 0.65f + noise(i) * 0.35f);
            };
            const ImDrawListFlags flags = dl_->Flags;
            dl_->Flags &= ~ImDrawListFlags_AntiAliasedFill;   // pieces side by side: no seams
            for (int i = 0; i < n; i++)
            {
                const float a = X(x0 + (x1 - x0) * i / n), b = X(x0 + (x1 - x0) * (i + 1) / n), base = Y(y);
                const ImVec2 q[4] = { ImVec2(a, base), ImVec2(b, base), ImVec2(b, base + dir * edge(i + 1) * k_), ImVec2(a, base + dir * edge(i) * k_) };
                dl_->AddConvexPolyFilled(q, 4, col);
            }
            dl_->Flags = flags;
        }
        void Shade(float x, float y, float w, float h, ImU32 top, ImU32 bottom)
        {
            dl_->AddRectFilledMultiColor(ImVec2(X(x), Y(y)), ImVec2(X(x + w), Y(y + h)), top, top, bottom, bottom);
        }
        // The game's grey pop-up: darker towards its foot, torn white edges above and below.
        void Panel(float x, float y, float w, float h)
        {
            Shade(x, y, w, h, IM_COL32(74, 74, 76, 246), IM_COL32(24, 24, 26, 246));
            Torn(x, x + w, y, -1, 1.2f, 3.2f, IM_COL32(233, 232, 228, 255), 3);
            Torn(x, x + w, y + h, 1, 1.2f, 3.2f, IM_COL32(233, 232, 228, 255), 8);
        }
        // Fighter Lab's: a scorecard between the red and the blue corner.
        void Tape()
        {
            const float x = kPanelX, y = kPanelY, w = kPanelW, h = kPanelH;
            Shade(x, y, w, h, IM_COL32(14, 16, 24, 250), IM_COL32(9, 11, 18, 250));
            Shade(x, y, 16, h, kRedCorner, IM_COL32(140, 10, 26, 255));
            Shade(x + w - 16, y, 16, h, kBlueCorner, IM_COL32(16, 50, 134, 255));
            Shade(x, y - 5, w, 5, kTape, kTape);
            Shade(x + 16, y, w - 32, 42, IM_COL32(27, 32, 48, 255), IM_COL32(23, 27, 40, 255));
            Text(s_bold, 23, x + w / 2 - 112, y + 21, IM_COL32(255, 140, 140, 255), "Your fighter", 1);
            Text(s_anton, 18, x + w / 2, y + 21, kTape, "TALE OF THE TAPE", 0.5f, 0.6f);
            Text(s_bold, 23, x + w / 2 + 112, y + 21, IM_COL32(147, 184, 255, 255), "Opponent");
            Torn(x, x + w, y + h, 1, 1.2f, 3.2f, kTape, 5);
        }

        // ---- The sections ----
        template <class S> void DrawSections(ImGuiIO& io, const S* sections, int count)
        {
            // Leaning: turned a little to the left and sheared, line after line further left.
            const float turn = -0.035f, shear = 0.07f, x0 = X(70), y0 = Y(104);
            const int before = sectionLit_;
            sectionLit_ = -1;
            float y = 0;
            for (int i = 0; i < count; i++)
            {
                const bool wasOn = i == section_;
                const float size = wasOn ? 48.0f : 39.0f, h = size * 1.24f + 4, mid = (y + h / 2) * k_, w = Width(s_anton, size, sections[i].name);
                ImGui::SetCursorScreenPos(ImVec2(x0 - 12 * k_ - mid * shear, y0 + mid - h / 2 * k_ - w * 0.017f));
                ImGui::PushID(i);
                if (ImGui::InvisibleButton("section", ImVec2(std::max(w, 200 * k_) + 24 * k_, h * k_)))
                {
                    section_ = i;
                    if (io.NavVisible)   // picked with a controller: on to its options
                        toOptions_ = 2;
                }
                if (toSections_ > 0 && i == section_)
                {
                    toSections_--;
                    FocusItem();
                }
                if (ImGui::IsItemFocused() && io.NavVisible)
                {
                    sectionLit_ = i;
                    if (i != section_ && !toSections_)
                    {
                        if (before >= 0)
                            section_ = i;
                        else
                            toSections_ = 1;   // back from the options: to the one that is showing
                    }
                }
                ImGui::PopID();
                const bool focus = ImGui::IsItemFocused() && io.NavVisible, hot = ImGui::IsItemHovered() || focus;
                if (hot)
                    help_ = sections[i].help;
                const int v0 = dl_->VtxBuffer.Size;
                const ImU32 col = wasOn ? kGold : hot ? IM_COL32(236, 214, 150, 255) : kSilver;
                if (wasOn)
                {
                    // A soft glow: the word itself, many times, a little apart.
                    for (int ring = 1; ring <= 5; ring++)
                        for (int a = 0; a < 12; a++)
                        {
                            const float t = a * 3.14159265f / 6 + ring * 0.26f, r = ring * 2.4f * k_;
                            TextAt(s_anton, size, x0 + std::cos(t) * r, y0 + mid + std::sin(t) * r, Fade(IM_COL32(226, 178, 60, 255), 0.040f), sections[i].name);
                        }
                }
                else
                    TextAt(s_anton, size, x0, y0 + mid + 2 * k_, IM_COL32(0, 0, 0, 150), sections[i].name);
                TextAt(s_anton, size, x0, y0 + mid, col, sections[i].name);
                if (focus)   // where the controller is: a red bar before the word
                    dl_->AddRectFilled(ImVec2(x0 - 15 * k_, y0 + mid - size * 0.43f * k_), ImVec2(x0 - 8 * k_, y0 + mid + size * 0.43f * k_), kRed);
                for (int v = v0; v < dl_->VtxBuffer.Size; v++)
                {
                    ImVec2& p = dl_->VtxBuffer[v].pos;
                    const float px = p.x - x0 - (p.y - y0) * shear, py = p.y - y0;
                    p = ImVec2(x0 + px, y0 + px * std::sin(turn) + py);
                }
                y += h;
            }
        }

        // ---- What the controller can stop at ----
        void FocusItem()
        {
            ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
            ImGui::GetCurrentContext()->NavDisableHighlight = false;
            ImGui::GetCurrentContext()->NavDisableMouseHover = true;
        }
        void Stop(int col = 0)   // after an item; col > 0 is beside the one before
        {
            if (col == 0)
                stopNow_++;
            if (wantStop_ == stopNow_ && (col == 0 || col == wantCol_))
            {
                FocusItem();
                ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
            }
            if (ImGui::IsItemFocused())
                stopOn_ = stopNow_, colOn_ = col, colsOn_ = col + 1;
            else if (stopOn_ == stopNow_)
                colsOn_ = std::max(colsOn_, col + 1);
        }
        // An option's own item. Returns left / right on it this frame.
        int Option(int col = 0)
        {
            Stop(col);
            if (!seen_)
            {
                seen_ = true;
                if (toOptions_ > 0)
                {
                    toOptions_--;
                    FocusItem();
                }
            }
            if (!ImGui::IsItemFocused())
                return 0;
            litNow_ = ImGui::GetItemID();
            onValue_ = true;
            return step_;
        }
        // One thing is lit: the controller's, or the mouse's once the mouse moves.
        bool Lit(ImGuiID id, ImVec2 lo, ImVec2 hi)
        {
            return ImGui::GetCurrentContext()->NavDisableMouseHover ? litBefore_ == id
                                                                    : ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(lo, hi);
        }

        // ---- Rows ----
        struct Row { ImVec2 lo, hi; float mid = 0; bool lit = false; };
        // The whole row is the item: its label is drawn, the value is up to the caller.
        Row Begin(const char* label, const char* help, bool stops = true)
        {
            Row r;
            r.lo = at_, r.hi = ImVec2(at_.x + rowW_, at_.y + kRowH * k_);
            r.mid = (r.lo.y + r.hi.y) / 2;
            ImGui::SetCursorScreenPos(r.lo);
            ImGui::PushID(label);
            r.lit = stops && Lit(ImGui::GetID("##v"), r.lo, r.hi);
            if (r.lit)
            {
                dl_->AddRectFilled(r.lo, r.hi, kGold);
                if (help)
                    help_ = help;
            }
            TextAt(s_text, 25, r.lo.x + 26 * k_, r.mid, r.lit ? kInk : kWhite, label);
            at_.y = r.hi.y;
            return r;
        }
        void End() { ImGui::PopID(); }
        bool Press(const Row& r) { return ImGui::InvisibleButton("##v", ImVec2(r.hi.x - r.lo.x, r.hi.y - r.lo.y)); }
        void Arrow(float x, float y, int dir, ImU32 col)
        {
            const float s = 6 * k_;
            const ImVec2 p[3] = { ImVec2(x - dir * s * 0.45f, y - s), ImVec2(x + dir * s * 0.45f, y), ImVec2(x - dir * s * 0.45f, y + s) };
            dl_->AddPolyline(p, 3, col, 0, 2.6f * k_);
        }
        // The value at the right, between arrows when lit. Returns where the left arrow is.
        float Value(const Row& r, const char* text, bool off, bool arrows)
        {
            const float right = r.hi.x - (r.lit && arrows ? 44 : 26) * k_;
            const float w = TextAt(s_bold, 25, right, r.mid, r.lit ? kInk : off ? kDim : kValue, text, 1);
            if (r.lit && arrows)
            {
                Arrow(right - w - 16 * k_, r.mid, -1, kInk);
                Arrow(r.hi.x - 28 * k_, r.mid, 1, kInk);
            }
            return right - w - 16 * k_;
        }
        bool Check(const char* label, bool* v, const char* help = nullptr)
        {
            Row r = Begin(label, help);
            bool changed = Press(r);
            if (const int by = Option())   // left is off, right is on
                changed |= *v != (by > 0);
            if (changed)
                *v = !*v;
            Value(r, *v ? "On" : "Off", !*v, true);
            End();
            return changed;
        }
        bool List(const char* label, int* index, const char* const* items, int count, const char* help = nullptr)
        {
            Row r = Begin(label, help);
            int pick = std::clamp(*index, 0, count - 1);
            const bool pressed = Press(r);
            if (const int by = Option())
                pick = std::clamp(pick + by, 0, count - 1);   // stops at the ends
            const float left = Value(r, items[pick], false, true);
            ChooseFrom(r, pressed, left, pick, count, [&](int i) { return items[i]; });
            End();
            const bool changed = pick != *index;
            *index = pick;
            return changed;
        }
        // A click on an arrow steps; anywhere else, or A, opens the list.
        template <class Name> void ChooseFrom(const Row& r, bool pressed, float left, int& pick, int count, Name name)
        {
            if (pressed)
            {
                const ImGuiIO& io = ImGui::GetIO();
                const bool mouse = io.MouseReleased[0];
                if (mouse && std::abs(io.MousePos.x - left) < 14 * k_)
                    pick = std::max(0, pick - 1);
                else if (mouse && io.MousePos.x > r.hi.x - 40 * k_ && !lab_)
                    pick = std::min(pick + 1, count - 1);
                else
                    ImGui::OpenPopup("list");
            }
            if (!ImGui::IsPopupOpen("list"))
                return;
            const float below = Y(700) - r.hi.y, above = r.lo.y - Y(20), need = (count * 34 + 24) * k_;
            const bool up = need > below && above > below;
            ImGui::SetNextWindowPos(ImVec2(r.hi.x - 8 * k_, up ? r.lo.y : r.hi.y), ImGuiCond_Always, ImVec2(1, up ? 1.0f : 0.0f));
            ImGui::SetNextWindowSizeConstraints(ImVec2(230 * k_, 0), ImVec2(520 * k_, std::max(above, below)));
            if (ImGui::BeginPopup("list"))
            {
                if (stopNow_ >= 0)
                    stopOn_ = stopNow_;   // the cursor is still here
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12 * k_, 6 * k_));
                for (int i = 0; i < count; i++)
                {
                    ImGui::PushID(i);
                    if (ImGui::Selectable(name(i), i == pick))
                        pick = i;
                    if (ImGui::IsWindowAppearing() && i == pick)
                        ImGui::SetItemDefaultFocus();
                    ImGui::PopID();
                }
                ImGui::PopStyleVar();
                ImGui::EndPopup();
            }
        }
        void Bar(float x0, float x1, float y, float full, bool lit)
        {
            const float h = 2.5f * k_, x = x0 + (x1 - x0) * std::clamp(full, 0.0f, 1.0f);
            dl_->AddRectFilled(ImVec2(x0, y - h), ImVec2(x1, y + h), lit ? IM_COL32(120, 96, 34, 255) : IM_COL32(255, 255, 255, 46));
            dl_->AddRectFilled(ImVec2(x0, y - h), ImVec2(x, y + h), lit ? kInk : kValue);
            dl_->AddRectFilled(ImVec2(x - 3.5f * k_, y - 9 * k_), ImVec2(x + 3.5f * k_, y + 9 * k_), lit ? kInk : kWhite);
        }
        bool Slider(const char* label, int* v, int lo, int hi, const char* format = "%d", const char* help = nullptr)
        {
            Row r = Begin(label, help);
            const float x1 = r.hi.x - 122 * k_, x0 = x1 - 230 * k_;
            Press(r);
            int now = *v;
            if (ImGui::IsItemActive() && ImGui::GetIO().MouseDown[0])
                now = lo + int(std::lround(std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.0f, 1.0f) * float(hi - lo)));
            if (const int by = Option())
                now = std::clamp(now + by * std::max(1, (hi - lo) / 100), lo, hi);
            Bar(x0, x1, r.mid, float(now - lo) / float(hi - lo), r.lit);
            char text[32];
            std::snprintf(text, sizeof text, format, now);
            TextAt(s_bold, 25, r.hi.x - 26 * k_, r.mid, r.lit ? kInk : kValue, text, 1);
            End();
            const bool changed = now != *v;
            *v = now;
            return changed;
        }
        bool ButtonRow(const char* label, const char* button, const char* help = nullptr)
        {
            Row r = Begin(label, help);
            const bool pressed = Press(r);
            rightClicked_ = ImGui::IsItemClicked(ImGuiMouseButton_Right);
            Option();
            onValue_ = false;   // nothing to change with left / right
            Value(r, button, false, false);
            End();
            return pressed;
        }
        void Fact(const char* label, const char* value)
        {
            Row r = Begin(label, nullptr, false);
            TextAt(s_text, 23, r.hi.x - 26 * k_, r.mid, kDim, value, 1);
            End();
        }
        void Note(const char* text)
        {
            const float px = 20 * s_text.line * k_, w = rowW_ - 52 * k_;
            const ImVec2 m = s_text.font->CalcTextSizeA(px, FLT_MAX, w, text);
            dl_->AddText(s_text.font, px, ImVec2(at_.x + 26 * k_, at_.y + 5 * k_), kValue, text, nullptr, w);
            at_.y += m.y + 12 * k_;
        }

        // ---- The buttons under the options, and in pop-ups ----
        bool SlantButton(const char* label, float& x, float y, bool red = false)
        {
            const float h = 32;
            std::string caps = label;
            for (char& c : caps)
                c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
            const float tw = Width(s_anton, 17, caps.c_str()) / k_ + 0.5f * float(caps.size()), full = tw + 44;
            ImGui::SetCursorScreenPos(ImVec2(X(x), Y(y)));
            const bool pressed = SlantItem(label, caps.c_str(), ImVec2(X(x), Y(y)), ImVec2(X(x + full), Y(y + h)), red);
            x += full + 6;
            return pressed;
        }
        bool SlantItem(const char* id, const char* caps, ImVec2 lo, ImVec2 hi, bool red)
        {
            const bool pressed = ImGui::InvisibleButton(id, ImVec2(hi.x - lo.x, hi.y - lo.y));
            const bool hot = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
            const float lean = (hi.y - lo.y) * 0.22f;
            const ImVec2 p[4] = { ImVec2(lo.x + lean, lo.y), ImVec2(hi.x, lo.y), ImVec2(hi.x - lean, hi.y), ImVec2(lo.x, hi.y) };
            dl_->AddConvexPolyFilled(p, 4, hot ? (red ? kRed : kGold) : IM_COL32(50, 50, 53, 240));
            if (!hot)
                dl_->AddPolyline(p, 4, red ? kRed : IM_COL32(140, 140, 138, 255), ImDrawFlags_Closed, std::max(1.0f, 1.3f * k_));
            TextAt(s_anton, 17, (lo.x + hi.x) / 2, (lo.y + hi.y) / 2, hot && !red ? kInk : kWhite, caps, 0.5f, 0.5f);
            return pressed;
        }
        bool PopupButton(const char* label, bool red = false)
        {
            std::string caps = label;
            for (char& c : caps)
                c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
            const float w = Width(s_anton, 17, caps.c_str()) + (0.5f * float(caps.size()) + 52) * k_, h = 36 * k_;
            const ImVec2 lo = ImGui::GetCursorScreenPos();
            dl_ = ImGui::GetWindowDrawList();
            return SlantItem(label, caps.c_str(), lo, ImVec2(lo.x + w, lo.y + h), red);
        }

        // ---- The footer: torn paper, a red line, and what the buttons do ----
        void Footer()
        {
            const float x0 = 44, x1 = 1236, y = 637, h = 41;
            {
                const ImVec2 p[4] = { ImVec2(X(x0 + 15), Y(y)), ImVec2(X(x1), Y(y)), ImVec2(X(x1 - 15), Y(y + h)), ImVec2(X(x0), Y(y + h)) };
                dl_->AddConvexPolyFilled(p, 4, kPaper);
                Torn(x0 + 17, x1 - 2, y + 0.5f, -1, 0, 3.4f, kPaper, 11);
                const ImVec2 q[4] = { ImVec2(X(x0), Y(y + h)), ImVec2(X(x1 - 15), Y(y + h)), ImVec2(X(x1 - 16), Y(y + h + 3)), ImVec2(X(x0 - 1), Y(y + h + 3)) };
                dl_->AddConvexPolyFilled(q, 4, kRed);
            }
            float x = 82;
            const float mid = y + h / 2 + 1;
            const int kind = renderer_host::WantedPrompts() & 3;   // 0 Xbox, 1 PlayStation, 2 keyboard and mouse
            auto words = [&](const char* text) { x += Text(s_bold, 21, x, mid, IM_COL32(17, 17, 17, 255), text) / k_ + 26; };
            auto cap = [&](const char* text) {
                const float w = Width(s_bold, 17, text) / k_ + 16;
                dl_->AddRectFilled(ImVec2(X(x), Y(mid - 12)), ImVec2(X(x + w), Y(mid + 12)), IM_COL32(43, 44, 49, 255), 6 * k_);
                Text(s_bold, 17, x + w / 2, mid, IM_COL32_WHITE, text, 0.5f);
                x += w + 8;
            };
            auto button = [&](char which) { Face(which, x + 13, mid, 13, kind == 1), x += 34; };
            if (kind == 2)
            {
                cap("Click"), words("Change");
                cap("Wheel"), words("Scroll");
                cap("F1"), words("Back to the fight");
                cap("F11"), words("Fullscreen");
            }
            else
            {
                button('A'), words(sectionLit_ >= 0 ? "Options" : "Change");
                button('B'), words(sectionLit_ >= 0 ? "Back to the fight" : "Sections");
                cap(kind == 1 ? "L1 / R1" : "LB / RB"), words("Section");
                if (lab_)
                    button('Y'), words("Other corner");
                cap(kind == 1 ? "Share + Options" : "Back + Start"), words("Open or close");
            }
            std::string version = "Version " WET_VERSION;
#if GAME_FNC_TU2
            version += "     Title Update #2";
#endif
            Text(s_text, 18, 60, 698, IM_COL32(196, 196, 192, 255), version.c_str());
        }
        // A face button: the console's letter in its colour, or PlayStation's shape.
        void Face(char which, float x, float y, float r, bool ps)
        {
            const ImVec2 c(X(x), Y(y));
            const float s = r * k_;
            if (!ps)
            {
                const ImU32 col = which == 'A' ? IM_COL32(62, 140, 52, 255) : which == 'B' ? IM_COL32(190, 36, 40, 255)
                                  : which == 'X' ? IM_COL32(40, 92, 180, 255) : IM_COL32(196, 146, 16, 255);
                dl_->AddCircleFilled(c, s, col, 32);
                const char text[2] = { which, 0 };
                TextAt(s_bold, r * 1.45f, c.x, c.y, IM_COL32_WHITE, text, 0.5f);
                return;
            }
            dl_->AddCircleFilled(c, s, IM_COL32(28, 29, 34, 255), 32);
            const float t = s * 0.22f, d = s * 0.42f;
            if (which == 'A')
            {
                const ImU32 blue = IM_COL32(120, 168, 246, 255);
                dl_->AddLine(ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d), blue, t);
                dl_->AddLine(ImVec2(c.x + d, c.y - d), ImVec2(c.x - d, c.y + d), blue, t);
            }
            else if (which == 'B')
                dl_->AddCircle(c, s * 0.5f, IM_COL32(246, 96, 96, 255), 32, t);
            else if (which == 'Y')
                dl_->AddTriangle(ImVec2(c.x, c.y - s * 0.56f), ImVec2(c.x + s * 0.52f, c.y + s * 0.34f), ImVec2(c.x - s * 0.52f, c.y + s * 0.34f),
                                 IM_COL32(74, 206, 156, 255), t);
            else
                dl_->AddRect(ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d), IM_COL32(236, 132, 198, 255), 0, 0, t);
        }

        // ---- Pop-ups: the game's, with a torn edge above and below ----
        bool BeginPopupPage(const char* title)
        {
            const ImGuiIO& io = ImGui::GetIO();
            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.45f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.13f, 0.13f, 0.14f, 1));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(34 * k_, 24 * k_));
            const bool open = ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
            if (!open)
                return false;
            dl_ = ImGui::GetWindowDrawList();
            const ImVec2 p = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
            const float x0 = (p.x - ox_) / k_, x1 = (p.x + s.x - ox_) / k_, y0 = (p.y - oy_) / k_, y1 = (p.y + s.y - oy_) / k_;
            dl_->PushClipRectFullScreen();
            Torn(x0, x1, y0, -1, 1.5f, 3.5f, IM_COL32(233, 232, 228, 255), 21);
            Torn(x0, x1, y1, 1, 1.5f, 3.5f, IM_COL32(233, 232, 228, 255), 27);
            dl_->PopClipRect();
            std::string caps = title;
            for (char& c : caps)
                c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            TextAt(s_anton, 28, at.x, at.y + 14 * k_, kWhite, caps.c_str());
            ImGui::Dummy(ImVec2(Width(s_anton, 28, caps.c_str()), 38 * k_));
            return true;
        }
        void Popups()
        {
            if (BeginPopupPage("Reset every option?"))
            {
                ImGui::TextUnformatted("Every option goes back to its default, cheats included.");
                ImGui::TextDisabled("Kept: key bindings, monitor, fullscreen, resolution, anti-aliasing, scaling and Fighter Lab.");
                ImGui::Dummy(ImVec2(1, 8 * k_));
                if (PopupButton("Reset"))
                {
                    options::ResetDefaults();
                    host.applyPicture();
                    host.watchTextures();
                    ImGui::CloseCurrentPopup();
                }
                CancelButton();
                ImGui::EndPopup();
            }
            if (BeginPopupPage("Use the handheld preset?"))
            {
                ImGui::TextUnformatted("For handheld PCs (Ryzen Z1 Extreme and similar):");
                ImGui::TextDisabled("720p upscaled with AMD FSR, FXAA, 40 FPS, V-Sync on, shaders built before play.");
                ImGui::TextDisabled("The resolution and V-Sync change at the next start.");
                ImGui::Dummy(ImVec2(1, 8 * k_));
                if (PopupButton("Apply"))
                {
                    options::ApplyHandheldPreset();
                    host.applyPicture();
                    ImGui::CloseCurrentPopup();
                }
                CancelButton();
                ImGui::EndPopup();
            }
            if (BeginPopupPage("Quit to desktop?"))
            {
                ImGui::TextUnformatted("Progress since the last save will be lost.");
                ImGui::Dummy(ImVec2(1, 8 * k_));
                if (PopupButton("Quit", true))
                    host.quit();
                CancelButton();
                ImGui::EndPopup();
            }
            if (goreOpen_)
            {
                goreOpen_ = false;
                ImGui::OpenPopup("Extreme content");
            }
            if (BeginPopupPage("Extreme content"))
            {
                ImGui::TextUnformatted("Gore mode shows graphic blood and injuries, far beyond the original game.");
                ImGui::TextUnformatted("It isn't suitable for children, and some players may find it upsetting.");
                ImGui::TextDisabled("You can turn it off again at any time.");
                ImGui::Dummy(ImVec2(1, 8 * k_));
                if (PopupButton("Turn on gore", true))
                {
                    options::SetGore(goreAsked_);
                    host.watchTextures();
                    ImGui::CloseCurrentPopup();
                }
                CancelButton();
                ImGui::EndPopup();
            }
            if (saveOpen_)
            {
                saveOpen_ = false;
                ImGui::OpenPopup("Save this fighter");
            }
            if (BeginPopupPage("Save this fighter"))
            {
                ImGui::TextUnformatted("Name");
                ImGui::SameLine(0, 14 * k_);
                ImGui::SetNextItemWidth(330 * k_);
                ImGui::InputText("##name", name_, sizeof name_);
                ImGui::TextDisabled("Pick one of the ten places to save it in:");
                int first = 0;   // where the controller starts: the first empty place
                for (int i = fighterlab::kSlots; i-- > 0;)
                    if (fighterlab::Slot(i).name.empty())
                        first = i;
                for (int i = 0; i < fighterlab::kSlots; i++)
                {
                    const std::string old = fighterlab::Slot(i).name;
                    if (i % 2)
                        ImGui::SameLine(250 * k_);
                    ImGui::PushID(i);
                    if (ImGui::Selectable((std::to_string(i + 1) + ".  " + (old.empty() ? "(empty)" : old)).c_str(), false,
                                          ImGuiSelectableFlags_DontClosePopups, ImVec2(205 * k_, 0)))
                    {
                        fighterlab::Build now = fighterlab::Current(saveCorner_);
                        now.name = name_[0] ? name_ : "Fighter " + std::to_string(i + 1);
                        fighterlab::SaveSlot(i, now);
                        fighterlab::Use(saveCorner_, now);
                        ImGui::CloseCurrentPopup();
                    }
                    if (i == first && ImGui::IsWindowAppearing())
                        ImGui::SetItemDefaultFocus();
                    ImGui::PopID();
                }
                ImGui::Dummy(ImVec2(1, 8 * k_));
                if (PopupButton("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
        void CancelButton()
        {
            ImGui::SameLine();
            if (PopupButton("Cancel"))
                ImGui::CloseCurrentPopup();
        }

        // ---- General ----
        void General()
        {
            {
                static const int kIds[] = { 0, 1, 3, 4, 5, 6 };
                static const char* const kNames[] = { "Automatic (Windows)", "English", "Deutsch", "Fran\xC3\xA7" "ais", "Espa\xC3\xB1" "ol", "Italiano" };
                const int setting = options::LanguageSetting();
                int pick = 0;
                for (int i = 0; i < 6; i++)
                    if (kIds[i] == setting)
                        pick = i;
                if (List("Language", &pick, kNames, 6, "Text and speech. Takes effect at the next start."))
                    options::SetLanguage(kIds[pick]);
            }
            {
                static const char* const kNames[] = { "Automatic", "Xbox", "PlayStation", "Keyboard / mouse" };
                int pick = options::ButtonPrompts();
                if (List("Button prompts", &pick, kNames, 4,
                         "Automatic: keyboard and mouse with no controller connected, PlayStation symbols with a PlayStation controller, Xbox otherwise."))
                {
                    options::SetButtonPrompts(pick);
                    host.watchTextures();
                }
            }
            bool on = options::ShowFps();
            if (Check("FPS counter", &on, "Shows the frame rate at the top left while you play."))
                options::SetShowFps(on);
            on = options::SkipIntro();
            if (Check("Skip intro movies", &on, "Straight to the title screen at startup (no logo and legal movies)."))
                options::SetSkipIntro(on);
            on = options::AchievementPopups();
            if (Check("Achievement pop-ups", &on, "Shows a pop-up when you unlock an achievement."))
                options::SetAchievementPopups(on);
            on = options::SaveBackups();
            if (Check("Back up saves at start", &on, "Each start copies the saves and achievements to game\\hdd\\save-backups; the last 10 are kept."))
                options::SetSaveBackups(on);
        }

        void Display()
        {
            bool on = host.isFullscreen();
            if (Check("Fullscreen", &on, "Fills the screen. F11 does the same."))
            {
                host.setFullscreen(on);
                options::SetFullscreen(on);
            }
            static const char* const kNames[] = { "720p (original)", "1440p", "2160p (4K)" };
            int pick = options::ResolutionScale() - 1;
            if (List("Resolution", &pick, kNames, 3, "The game renders at this resolution. Takes effect at the next start."))
                options::SetResolutionScale(pick + 1);
            on = options::Vsync();
            if (Check("V-Sync", &on, "No tearing. Turn off for G-Sync / FreeSync. Takes effect at the next start."))
                options::SetVsync(on);
            if (options::ResolutionScale() != options::RunningResolutionScale())
                Note("Restart the game to change the resolution.");
        }

        void Graphics()
        {
            int aa = options::Antialiasing(), filter = options::Filter(), sharp = options::Sharpness();
            bool changed = false;
            static const char* const kAa[] = { "Off", "FXAA", "FXAA (extreme)", "SMAA (sharper)" };
            if (List("Anti-aliasing", &aa, kAa, 4, "Smooths jagged edges. SMAA keeps the picture sharpest."))
                options::SetAntialiasing(aa), changed = true;
            static const char* const kFilter[] = { "Bilinear", "AMD CAS (sharpen)", "AMD FSR (upscale)", "NVIDIA NIS (upscale)" };
            if (List("Scaling", &filter, kFilter, 4, "How the picture is scaled to the window or screen."))
                options::SetFilter(filter), changed = true;
            if (filter == 3)
            {
                if (Slider("NIS sharpness", &sharp, 0, 100, "%d%%", "How much NVIDIA NIS sharpens the picture."))
                    options::SetSharpness(sharp), changed = true;
                if (host.nisMissing())
                    Note("NIS needs the Direct3D 12 renderer; AMD FSR is used instead.");
            }
            bool aniso = options::AnisotropicFiltering();
            if (Check("16x texture filtering", &aniso, "Sharper floors and walls seen at an angle; costs very little."))
                options::SetAnisotropicFiltering(aniso), changed = true;
            int b = options::Brightness(), c = options::Contrast(), g = options::Gamma(), s = options::Saturation();
            bool colour = Slider("Brightness", &b, -50, 50, "%d", "0 is the game's own.");
            colour |= Slider("Contrast", &c, 50, 150, "%d%%", "100% is the game's own.");
            colour |= Slider("Gamma", &g, 50, 200, "%d%%", "100% is the game's own.");
            colour |= Slider("Colour", &s, 0, 200, "%d%%", "100% is the game's own. 0% is black and white.");
            if (b != 0 || c != 100 || g != 100 || s != 100)
                if (ButtonRow("Reset picture", "Reset", "Brightness, contrast, gamma and colour back to the game's own."))
                    b = 0, c = g = s = 100, colour = true;
            if (colour)
                options::SetColour(b, c, g, s);
            if (changed || colour)
                host.applyPicture();
        }

        void Performance()
        {
            static const int kRates[] = { 30, 40, 60, 120, 144, 165, 240, 360 };
            const int fps = options::ConfiguredFps();
            char monitor[40];
            std::snprintf(monitor, sizeof monitor, "Match monitor (%d Hz)", options::MonitorRefreshRate());
            const char* const names[] = { monitor, "30 (original)", "40 (handheld)", "60", "120", "144", "165", "240", "360", "Custom" };
            int index = fps == 0 ? 0 : 9;
            for (int i = 0; i < 8; i++)
                if (fps == kRates[i])
                    index = i + 1;
            if (customFps_)
                index = 9;
            if (List("Frame rate", &index, names, 10, "The game's own speed is 30 FPS; higher rates keep game time correct."))
            {
                customFps_ = index == 9;
                if (index < 9)
                    options::SetFps(index ? kRates[index - 1] : 0);
            }
            if (index == 9)
            {
                int rate = fps ? fps : options::MonitorRefreshRate();
                if (Slider("Custom rate", &rate, 30, 360, "%d FPS", "Any frame rate from 30 to 360."))
                    options::SetFps(rate);
            }
            const int running = options::Fps(), wanted = fps ? fps : options::MonitorRefreshRate();
            if (running != wanted)
            {
                char text[80];
                std::snprintf(text, sizeof text, "A video or cutscene is playing: %d FPS until it ends.", running);
                Note(text);
            }
            bool on = options::VideoMode();
            if (Check("Videos at 30 FPS", &on, "Avoids flicker in the game's videos."))
                options::SetVideoMode(on);
            on = options::AsyncShaders();
            if (Check("Don't wait for shaders", &on, "Less stutter the first time something is drawn; an object may appear a moment late instead."))
            {
                options::SetAsyncShaders(on);
                host.applyPicture();
            }
            on = options::ShaderCache();
            if (Check("Shader cache", &on, "Keeps shaders between runs: less stutter after the first time. Takes effect at the next start."))
                options::SetShaderCache(on);
            on = options::ShaderPreload();
            if (Check("Build shaders first", &on, "Builds all cached shaders before the game starts. Slower to start, smoother to play. Takes effect at the next start."))
                options::SetShaderPreload(on);
            on = options::Rov();
            if (Check("ROV render path", &on,
                      "Emulates the console's video memory without render target copies. Can be faster or slower: compare FPS. Takes effect at the next start."))
                options::SetRov(on);
        }

        void Controls()
        {
            bool any = false;
            auto pads = ConnectedControllers();
            for (size_t i = 0; i < pads.size(); i++)
                if (!pads[i].empty())
                {
                    Fact(("Controller " + std::to_string(i + 1)).c_str(), pads[i].c_str());
                    any = true;
                }
            if (!any)
                Fact("Controller", "None connected: keyboard and mouse");
            bool on = options::Vibration();
            if (Check("Vibration", &on, "Controller rumble."))
                options::SetVibration(on);
            on = options::MouseAim();
            if (Check("Mouse aim", &on, "The mouse is the right stick: punches and menus. F1 or Alt+Tab frees the cursor."))
                options::SetMouseAim(on);
            int sens = options::MouseSensitivity();
            if (Slider("Mouse sensitivity", &sens, 1, 200, "%d", "How far the stick moves when the mouse does."))
                options::SetMouseSensitivity(sens);
            on = options::MouseInvertY();
            if (Check("Invert mouse Y", &on, "Moving the mouse up pushes the stick down."))
                options::SetMouseInvertY(on);
            if (ButtonRow("Keyboard and mouse bindings", showKeys_ ? "Hide" : "Show", "Which key or mouse button does what."))
                showKeys_ = !showKeys_, capture_ = -1;
            if (showKeys_)
                Bindings();
        }
        void Bindings()
        {
            namespace kb = keybinds;
#ifdef _WIN32
            if (capture_ >= 0)
                // The first key that goes down after the click (keys already held don't count).
                for (int k = 0; k < kb::kKeyCount; k++)
                {
                    const bool down = (GetAsyncKeyState(kb::kKeys[k].vk) & 0x8000) != 0;
                    if (down && !held_[k] && capture_ >= 0)
                    {
                        options::SetKeyBinding(capture_, kb::kKeys[k].name);
                        capture_ = -1;
                    }
                    held_[k] = down;
                }
#endif
            for (int i = 0; i < kb::kActionCount; i++)
            {
                const std::string keys = options::KeyBinding(i);
                if (ButtonRow(kb::kActions[i].label, capture_ == i ? "Press a key..." : keys.empty() ? "NONE" : keys.c_str(),
                              "Click, then press the key. Right click clears it. For two keys, write key_... = Q, F in fightnight.ini."))
                {
                    capture_ = capture_ == i ? -1 : i;
#ifdef _WIN32
                    for (int k = 0; k < kb::kKeyCount; k++)
                        held_[k] = (GetAsyncKeyState(kb::kKeys[k].vk) & 0x8000) != 0;
#endif
                }
                if (rightClicked_)
                {
                    options::SetKeyBinding(i, "NONE");
                    capture_ = -1;
                }
            }
            for (int b = 0; b < 5; b++)
            {
                const std::string bound = options::MouseBinding(b);
                const char* names[kb::kPadChoiceCount];
                int pick = 0;
                for (int c = 0; c < kb::kPadChoiceCount; c++)
                {
                    names[c] = kb::kPadChoices[c].label;
                    if (bound == kb::kPadChoices[c].name)
                        pick = c;
                }
                if (List((std::string("Mouse: ") + kb::kMouseButtons[b].label).c_str(), &pick, names, kb::kPadChoiceCount, "The controller button this mouse button presses."))
                    options::SetMouseBinding(b, kb::kPadChoices[pick].name);
            }
            if (ButtonRow("All bindings", "Back to defaults", "Every key and mouse button back to its default."))
            {
                for (int i = 0; i < kb::kActionCount; i++)
                    options::SetKeyBinding(i, kb::kActions[i].fallback);
                for (int b = 0; b < 5; b++)
                    options::SetMouseBinding(b, kb::kMouseButtons[b].fallback);
                capture_ = -1;
            }
        }

        void Cheats()
        {
            using options::Cheat;
            bool on = options::CheatInfiniteStamina();
            if (Check("Infinite stamina", &on, "Your fighter's stamina stays full."))
                options::SetCheatInfiniteStamina(on);
            auto cheat = [&](const char* label, Cheat c, const char* help) {
                bool v = options::CheatOn(c);
                if (Check(label, &v, help))
                    options::SetCheat(c, v);
            };
            cheat("Infinite health", Cheat::InfiniteHealth, "Your fighter's health stays full: you can't be knocked out.");
            cheat("Super punch (4x damage)", Cheat::SuperPunch, "Every punch you land does 4x damage.");
            on = options::CheatOneHitKo();
            if (Check("One-hit KO", &on, "The opponent goes down to the first punch that lands."))
                options::SetCheatOneHitKo(on);
            cheat("Weak opponent", Cheat::WeakOpponent, "The opponent's stamina stays low: slower, weaker punches.");
            cheat("Opponent gets no health back", Cheat::NoOpponentRecovery, "The opponent gets no health back, not even between rounds.");
            static const char* const kGore[] = { "Normal", "Bloody (2x)", "Brutal (4x)", "Savage (8x)", "Massacre (16x)" };
            static_assert(1 << (std::size(kGore) - 1) == options::kGoreMost);
            int level = 0;
            while (level < int(std::size(kGore)) - 1 && (1 << level) < options::Gore())
                level++;
            const int before = level;
            if (List("Gore", &level, kGore, int(std::size(kGore)),
                     "Extreme content. How much each punch cuts, how much blood sprays, and how much of it ends up on both fighters and the canvas."))
            {
                if (before == 0)
                    goreAsked_ = 1 << level, goreOpen_ = true;   // turning it on: the warning first
                else
                {
                    options::SetGore(1 << level);
                    host.watchTextures();
                }
            }
            cheat("No blood stoppages", Cheat::NoBloodStoppage, "The referee never stops the fight because of cuts and blood. Knockouts still end it.");
            static const char* const kSpeeds[] = { "Normal", "2x faster", "4x faster", "8x faster", "16x faster" };
            int speed = 0;
            while (speed < 4 && (1 << speed) < options::CheatClockSpeed())
                speed++;
            if (List("Round clock", &speed, kSpeeds, 5,
                     "How fast the round clock runs. A 3-minute round takes about 2 minutes normally, 30 seconds at 4x, 15 at 8x, 8 at 16x."))
                options::SetCheatClockSpeed(1 << speed);
        }

        // ---- Fighter Lab: your value, what it is, the opponent's value ----
        struct Cell { ImVec2 lo, hi; bool lit = false; };
        Cell TapeCell(int corner, float y, const char* help)
        {
            // From the corner's bar to the name in the middle.
            const float half = rowW_ / 2, gap = 96 * k_, h = kLabRowH * k_;
            Cell c;
            c.lo = ImVec2(at_.x + (corner ? half + gap : 0), y);
            c.hi = ImVec2(at_.x + (corner ? rowW_ : half - gap), y + h);
            ImGui::PushID(corner);
            c.lit = Lit(ImGui::GetID("##v"), c.lo, c.hi);
            if (c.lit)
            {
                dl_->AddRectFilled(c.lo, c.hi, kWhite);
                help_ = help;
            }
            ImGui::SetCursorScreenPos(c.lo);
            return c;
        }
        // Next to the name in the middle, with arrows when lit. Returns the left arrow's place.
        float TapeValue(const Cell& c, int corner, const char* text, bool own)
        {
            const float mid = (c.lo.y + c.hi.y) / 2, x = corner ? c.lo.x + 42 * k_ : c.hi.x - 42 * k_;
            const float w = TextAt(s_bold, 24, x, mid, c.lit ? IM_COL32(11, 13, 20, 255) : own ? IM_COL32(178, 184, 200, 255) : kTape, text, corner ? 0.0f : 1.0f);
            const float left = corner ? x : x - w;
            if (c.lit)
            {
                Arrow(left - 18 * k_, mid, -1, IM_COL32(11, 13, 20, 255));
                Arrow(left + w + 18 * k_, mid, 1, IM_COL32(11, 13, 20, 255));
            }
            return left - 18 * k_;
        }
        void TapeName(const char* name, bool lit)
        {
            const float mid = at_.y + kLabRowH * k_ / 2;
            TextAt(s_text, 22, at_.x + rowW_ / 2, mid, lit ? kTape : kWhite, name, 0.5f);
            at_.y += kLabRowH * k_;
            dl_->AddLine(ImVec2(at_.x, at_.y), ImVec2(at_.x + rowW_, at_.y), IM_COL32(43, 49, 68, 255), std::max(1.0f, k_));
        }
        void Lab()
        {
            namespace lab = fighterlab;
            // Which fighter: the ready-made ones, then your own.
            bool lit = false;
            ImGui::PushID("fighter");
            for (int c = 0; c < 2; c++)
            {
                const lab::Build now = lab::Current(c);
                std::vector<std::pair<std::string, int>> all;
                for (int i = 0; i < lab::PresetCount(); i++)
                    all.emplace_back(lab::Preset(i).name, i);
                for (int i = 0; i < lab::kSlots; i++)
                    if (const std::string n = lab::Slot(i).name; !n.empty())
                        all.emplace_back(n + "  (yours)", -1 - i);
                int at = -1;
                for (size_t i = 0; i < all.size(); i++)
                    if ((all[i].second >= 0 ? all[i].first : lab::Slot(-1 - all[i].second).name) == now.name)
                        at = int(i);
                bool plain = true;
                for (int i = 0; i < lab::kCount; i++)
                    plain &= now.v[i] == 1.0f;
                if (now.name == "Normal" || at < 0)
                    at = plain ? 0 : -1;   // changed since: neither Normal nor any other
                Cell cell = TapeCell(c, at_.y, "Ready-made fighters, then your own. Normal is the fighter as the game has it. Change anything below afterwards.");
                lit |= cell.lit;
                const bool pressed = ImGui::InvisibleButton("##v", ImVec2(cell.hi.x - cell.lo.x, cell.hi.y - cell.lo.y));
                int pick = at;
                const int count = int(all.size());
                if (const int by = Option(c))
                    pick = at < 0 ? 0 : std::clamp(at + by, 0, count - 1);
                const float left = TapeValue(cell, c, at < 0 ? (now.name.empty() || now.name == "Normal" ? "Custom" : now.name.c_str()) : plain ? "Normal" : now.name.c_str(), plain);
                Row r;
                r.lo = cell.lo, r.hi = cell.hi;
                ChooseFrom(r, pressed, left, pick, count, [&](int i) { return all[size_t(i)].first.c_str(); });
                if (pick != at && pick >= 0)
                {
                    const int which = all[size_t(pick)].second;
                    lab::Use(c, which >= 0 ? lab::Preset(which) : lab::Slot(-1 - which));
                }
                ImGui::PopID();
            }
            ImGui::PopID();
            TapeName("Fighter", lit);

            lit = false;
            ImGui::PushID("save");
            for (int c = 0; c < 2; c++)
            {
                Cell cell = TapeCell(c, at_.y, "Keeps this fighter under a name of your own. There are ten places.");
                lit |= cell.lit;
                if (ImGui::InvisibleButton("##v", ImVec2(cell.hi.x - cell.lo.x, cell.hi.y - cell.lo.y)))
                {
                    saveOpen_ = true;
                    saveCorner_ = c;
                    const std::string n = lab::Current(c).name;
                    std::snprintf(name_, sizeof name_, "%s", n == "Normal" ? "" : n.c_str());
                }
                Option(c);   // left / right does nothing here
                const float mid = (cell.lo.y + cell.hi.y) / 2;
                TextAt(s_bold, 24, c ? cell.lo.x + 42 * k_ : cell.hi.x - 42 * k_, mid, cell.lit ? IM_COL32(11, 13, 20, 255) : kTape, "Save...", c ? 0.0f : 1.0f);
                ImGui::PopID();
            }
            ImGui::PopID();
            TapeName("Save", lit);

            for (int i = 0; i < lab::kCount; i++)
            {
                lit = false;
                ImGui::PushID(i);
                for (int c = 0; c < 2; c++)
                {
                    const int lo = int(std::lround(lab::Lowest(i) * 100)), hi = int(std::lround(lab::Highest(i) * 100));
                    int now = int(std::lround(lab::Get(c, i) * 100)), next = now;
                    Cell cell = TapeCell(c, at_.y, lab::Help(i) ? lab::Help(i) : "100% is the fighter's own.");
                    lit |= cell.lit;
                    const bool pressed = ImGui::InvisibleButton("##v", ImVec2(cell.hi.x - cell.lo.x, cell.hi.y - cell.lo.y));
                    if (const int by = Option(c))
                        next = lab::Step(i, now, by);
                    char text[32];
                    std::snprintf(text, sizeof text, "%d%%", now);
                    // The slider is on the corner's side; the number has arrows to click.
                    const float mid = (cell.lo.y + cell.hi.y) / 2, x0 = c ? cell.lo.x + 128 * k_ : cell.lo.x + 14 * k_, x1 = c ? cell.hi.x - 20 * k_ : cell.hi.x - 128 * k_;
                    const float left = TapeValue(cell, c, text, now == 100);
                    // 100% is the middle, so both directions have the same room.
                    auto place = [&](int v) { return v <= 100 ? 0.5f * float(v - lo) / float(100 - lo) : 0.5f + 0.5f * std::sqrt(float(v - 100) / float(hi - 100)); };
                    auto from = [&](float t) {
                        const float v = t <= 0.5f ? lo + t * 2 * float(100 - lo) : 100 + (t * 2 - 1) * (t * 2 - 1) * float(hi - 100);
                        return std::clamp(int(std::lround(v / 5)) * 5, lo, hi);
                    };
                    const ImGuiIO& io = ImGui::GetIO();
                    const bool onBar = io.MouseClickedPos[0].x > x0 - 10 * k_ && io.MouseClickedPos[0].x < x1 + 10 * k_;
                    if (ImGui::IsItemActive() && io.MouseDown[0] && onBar)
                        next = from(std::clamp((io.MousePos.x - x0) / (x1 - x0), 0.0f, 1.0f));
                    else if (pressed && io.MouseReleased[0] && !onBar)
                        next = lab::Step(i, now, std::abs(io.MousePos.x - left) < 20 * k_ ? -1 : 1);
                    TapeBar(x0, x1, mid, place(now), cell.lit, c);
                    if (next != now)
                        lab::Set(c, i, next / 100.0f);
                    ImGui::PopID();
                }
                ImGui::PopID();
                TapeName(lab::Label(i), lit);
            }
            if (!lab::Seen())
                Note("Bodies change once a fight has loaded.");
        }
        void TapeBar(float x0, float x1, float y, float at, bool lit, int corner)
        {
            const float h = 2.5f * k_, mid = (x0 + x1) / 2, x = x0 + (x1 - x0) * at;
            dl_->AddRectFilled(ImVec2(x0, y - h), ImVec2(x1, y + h), lit ? IM_COL32(176, 180, 190, 255) : IM_COL32(48, 55, 76, 255));
            dl_->AddRectFilled(ImVec2(std::min(mid, x), y - h), ImVec2(std::max(mid, x), y + h), corner ? IM_COL32(58, 116, 236, 255) : IM_COL32(222, 36, 54, 255));
            dl_->AddRectFilled(ImVec2(mid - k_, y - 6 * k_), ImVec2(mid + k_, y + 6 * k_), lit ? IM_COL32(120, 124, 134, 255) : IM_COL32(90, 98, 122, 255));
            dl_->AddRectFilled(ImVec2(x - 3.5f * k_, y - 9 * k_), ImVec2(x + 3.5f * k_, y + 9 * k_), lit ? IM_COL32(11, 13, 20, 255) : kWhite);
        }

        // ---- Achievements ----
        void Achievements()
        {
            const auto list = achievements::List();
            if (list.empty())
            {
                Note("No achievement data found in default.xex");
                return;
            }
            uint32_t unlocked = 0, score = 0, total = 0;
            for (auto& a : list)
            {
                total += a.gamerscore;
                if (a.unlocked)
                    unlocked++, score += a.gamerscore;
            }
            char text[80];
            std::snprintf(text, sizeof text, "%u of %zu,  %u / %u G", unlocked, list.size(), score, total);
            Fact("Unlocked", text);
            const float h = 62 * k_;
            for (auto& a : list)
            {
                const bool hide = !a.unlocked && a.secret;
                const ImVec2 lo = at_, hi(at_.x + rowW_, at_.y + h);
                ImGui::PushID(int(a.id));
                const bool lit = Lit(ImGui::GetID("##v"), lo, hi);
                ImGui::SetCursorScreenPos(lo);
                ImGui::InvisibleButton("##v", ImVec2(rowW_, h));
                Option();
                onValue_ = false;
                if (lit)
                    dl_->AddRectFilled(lo, hi, kGold);
                if (const ImTextureID icon = host.icon(a.imageId))
                    dl_->AddImage(icon, ImVec2(lo.x + 26 * k_, lo.y + 7 * k_), ImVec2(lo.x + 74 * k_, lo.y + 55 * k_), ImVec2(0, 0), ImVec2(1, 1),
                                  a.unlocked ? IM_COL32_WHITE : IM_COL32(100, 100, 100, 255));
                const float x = lo.x + 88 * k_, right = hi.x - 26 * k_;
                TextAt(s_bold, 23, x, lo.y + 20 * k_, lit ? kInk : a.unlocked ? kWhite : kDim, hide ? "Secret achievement" : a.name.c_str());
                std::snprintf(text, sizeof text, "%u G", a.gamerscore);
                TextAt(s_bold, 23, right, lo.y + 20 * k_, lit ? kInk : a.unlocked ? kValue : kDim, text, 1);
                if (a.unlocked && a.unlockTime)
                {
                    const std::time_t t = std::time_t(a.unlockTime);
                    if (const std::tm* tm = std::localtime(&t))
                    {
                        std::strftime(text, sizeof text, "%d %b %Y", tm);
                        TextAt(s_text, 18, right, lo.y + 45 * k_, lit ? kInk : kDim, text, 1);
                    }
                }
                const std::string& what = a.unlocked ? a.description : a.lockedDescription;
                if (!hide && !what.empty())
                {
                    dl_->PushClipRect(ImVec2(x, lo.y), ImVec2(right - 104 * k_, hi.y), true);
                    TextAt(s_text, 19, x, lo.y + 45 * k_, lit ? kInk : IM_COL32(200, 200, 196, 255), what.c_str());
                    dl_->PopClipRect();
                }
                if (lit && !hide && !what.empty())
                    achievementHelp_ = what, help_ = achievementHelp_.c_str();   // in full, below
                ImGui::PopID();
                at_.y = hi.y;
            }
        }

        // FNC_MENU_TRACE=1: log where the cursor is whenever it moves (tests).
        void Trace(const char* section)
        {
            static const bool trace = std::getenv("FNC_MENU_TRACE") != nullptr;
            if (!trace)
                return;
            std::string now = std::string(section) + " / " + (sectionLit_ >= 0 ? "sections" : stopOn_ >= 0 && stopOn_ == stopCount_ - 1 ? "buttons " + std::to_string(colOn_)
                                                              : stopOn_ >= 0 ? "option " + std::to_string(stopOn_) + "." + std::to_string(colOn_)
                                                              : ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) ? std::string("pop-up") : std::string("nowhere"));
            if (now != traced_)
                renderer_host::Log(("F1 cursor: " + now).c_str());
            traced_ = now;
        }

        // ---- State ----
        ImDrawList* dl_ = nullptr;
        float k_ = 1, ox_ = 0, oy_ = 0;
        bool shown_ = false, takeFocus_ = false, lab_ = false;
        int section_ = 0, sectionCount_ = 1, sectionLit_ = -1;
        const char* help_ = nullptr;
        std::string achievementHelp_, traced_;
        // Rows
        ImVec2 at_;
        float rowW_ = 0;
        ImGuiID litBefore_ = 0, litNow_ = 0;
        // The controller's cursor: the stops going down (each option, then the buttons)
        int stopNow_ = -1, stopCount_ = 0, stopOn_ = -1, colOn_ = 0, colsOn_ = 1, wantStop_ = -1, wantCol_ = 0;
        int step_ = 0, toOptions_ = 0, toSections_ = 0, pendingVert_ = 0;
        bool onValue_ = false, seen_ = false, footFromSections_ = false;
        int side_ = 0, vert_ = 0;
        double sideNext_ = 0, vertNext_ = 0;
        uint16_t padBefore_ = 0;
        float scroll_ = 0;
        // Sections' own
        bool customFps_ = false, showKeys_ = false, rightClicked_ = false, saveOpen_ = false, goreOpen_ = false;
        int goreAsked_ = 1;
        int capture_ = -1, saveCorner_ = 0;
        bool held_[keybinds::kKeyCount] = {};
        char name_[32] = "";
    };
}
