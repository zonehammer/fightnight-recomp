// Fight Night Launcher: a settings window that edits fightnight.ini (the same file the
// in-game F1 menu uses) and starts FightNightRecomp.exe. Drawn by menu_ui.h, like the F1
// menu; the smaller windows are plain Win32. Keys it doesn't know are kept as they are.
#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include "wet_version.h"
#include "keybinds.h"
#include "gpu_info.h"
#include "look.h"
#include "maintenance.h"
#include "menu_ui.h"
#include "pad.h"
#include "extras.h"
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#include <xinput.h>
#include <mmsystem.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    // ---- fightnight.ini: the lines as they are, values updated in place ----
    struct Ini
    {
        std::vector<std::string> lines;
        std::map<std::string, std::string> values;

        static std::string Trim(const std::string& s)
        {
            size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        }

        void Load(const fs::path& path)
        {
            std::ifstream in(path);
            std::string line;
            while (std::getline(in, line))
            {
                lines.push_back(line);
                std::string t = Trim(line);
                size_t eq = t.find('=');
                if (t.empty() || t[0] == '#' || eq == std::string::npos)
                    continue;
                values[Trim(t.substr(0, eq))] = Trim(t.substr(eq + 1));
            }
        }

        std::string GetString(const std::string& key, const std::string& fallback) const
        {
            auto it = values.find(key);
            return it == values.end() || it->second.empty() ? fallback : it->second;
        }

        int Get(const std::string& key, int fallback) const
        {
            auto it = values.find(key);
            return it == values.end() || it->second.empty() ? fallback : std::atoi(it->second.c_str());
        }

        void Set(const std::string& key, int value) { SetString(key, std::to_string(value)); }

        void SetString(const std::string& key, const std::string& v)
        {
            values[key] = v;
            for (auto& line : lines)
            {
                std::string t = Trim(line);
                size_t eq = t.find('=');
                if (!t.empty() && t[0] != '#' && eq != std::string::npos && Trim(t.substr(0, eq)) == key)
                {
                    line = key + " = " + v;
                    return;
                }
            }
            lines.push_back(key + " = " + v);
        }

        bool Save(const fs::path& path) const
        {
            std::ofstream out(path, std::ios::trunc);
            if (!out)
                return false;
            if (lines.empty())
                out << "# Fight Night Recomp options (F1, or Back + Start on a controller, opens the settings overlay in game)\n";
            for (auto& line : lines)
                out << line << "\n";
            return bool(out);
        }
    };

    // ---- Controls ----
    enum : int
    {
        kFps = 100, kResolution, kFullscreen, kShowFps,
        kFilter, kSharpness, kSharpnessValue, kAntialiasing,
        kMouseAim, kSensitivity, kSensitivityValue, kInvertY, kVibration,
        kShaderCache, kVideoMode, kPopups, kSkipIntro, kAniso, kSaveBackups, kBrightness, kBrightnessValue, kContrast, kContrastValue, kGamma, kGammaValue, kSaturation, kSaturationValue, kAsyncShaders, kShaderPreload, kLanguage,
        kStatus, kPlay, kSaves, kClearShaders, kKeyboard,
        kVsync, kCheckUpdates, kReportBug, kUpdateText, kPrompts,
        kMonitor, kPadTest, kAchievements, kAddDlc, kHandheld, kRov, kReset, kHelp, kFooter,
        kGore, kNoStoppage, kLabName, kLabPlace, kLabOk, kLabCancel,
        kCheatStamina, kCheatHealth, kCheatSuperPunch, kCheatKo, kCheatWeak, kCheatNoRecovery, kClockSpeed,
        kMenuOpenSaves = 500, kMenuBackup, kMenuImportZip, kMenuImportFolder, kMenuClearShaders, kMenuFreeSpace,
        kKeyFirst = 300,                       // one combo per keybinds action
        kKeysOk = kKeyFirst + wet::keybinds::kActionCount, kKeysReset, kKeysCancel,
        kTabFirst = 600,                       // one per section
        kMouseFirst = 400,                     // one combo per mouse button
    };

    HWND s_window = nullptr, s_keysWindow = nullptr;
    HFONT s_font = nullptr, s_headingFont = nullptr, s_boldFont = nullptr;
    double s_scale = 1.0;
    fs::path s_dir, s_iniPath, s_gameDir, s_hddDir;
    Ini s_ini;

    // 0 = match the monitor; a rate from fightnight.ini that isn't listed gets its own item.
    std::vector<int> s_fpsValues = { 30, 40, 60, 120, 144, 165, 240, 360, 0 };

    int S(int v) { return int(v * s_scale + 0.5); }

    HWND s_parent = nullptr;   // where Make() puts controls (one of the smaller windows)

    HWND Make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id)
    {
        bool button = !lstrcmpiW(cls, L"BUTTON");
        if (button)
            style = fnlook::OwnerDrawn(style);
        HWND h_ = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), s_parent,
                                  reinterpret_cast<HMENU>(intptr_t(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(h_, WM_SETFONT, WPARAM(s_font), TRUE);
        DWORD type = style & BS_TYPEMASK;
        if (button && (type == BS_AUTOCHECKBOX || type == BS_CHECKBOX || type == BS_AUTORADIOBUTTON))
            fnlook::Unthemed(h_);   // so the check box text takes our colour
        else if (!lstrcmpiW(cls, L"COMBOBOX"))
            fnlook::Theme(h_, L"DarkMode_CFD");
        return h_;
    }

    HWND Item(int id) { return GetDlgItem(s_window, id); }
    LRESULT Colours(UINT msg, WPARAM wp, LPARAM lp);
    HWND KeyItem(int id) { return GetDlgItem(s_keysWindow, id); }

    std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

    // ---- Keyboard bindings window ----
    // Each action gets a list of the key names; a binding the list doesn't have
    // (two keys, "Q, F") is shown as an extra item so it survives unchanged.
    void SelectKey(int action, const std::string& value)
    {
        HWND c = KeyItem(kKeyFirst + action);
        SendMessageW(c, CB_RESETCONTENT, 0, 0);
        SendMessageW(c, CB_ADDSTRING, 0, LPARAM(L"NONE"));
        int sel = 0;
        for (int k = 0; k < wet::keybinds::kKeyCount; k++)
        {
            SendMessageW(c, CB_ADDSTRING, 0, LPARAM(Wide(wet::keybinds::kKeys[k].name).c_str()));
            if (value == wet::keybinds::kKeys[k].name)
                sel = k + 1;
        }
        if (sel == 0 && value != "NONE" && !value.empty())
        {
            SendMessageW(c, CB_ADDSTRING, 0, LPARAM(Wide(value).c_str()));
            sel = wet::keybinds::kKeyCount + 1;
        }
        SendMessageW(c, CB_SETCURSEL, WPARAM(sel), 0);
    }

    std::string SelectedKey(int action)
    {
        HWND c = KeyItem(kKeyFirst + action);
        int sel = int(SendMessageW(c, CB_GETCURSEL, 0, 0));
        wchar_t text[64] = {};
        if (sel >= 0)
            SendMessageW(c, CB_GETLBTEXT, WPARAM(sel), LPARAM(text));
        std::string out;
        for (wchar_t* p = text; *p; p++)
            out += char(*p);
        return out.empty() ? "NONE" : out;
    }

    // Mouse button combos: the controller button each one presses.
    void SelectMouse(int button, const std::string& value)
    {
        HWND c = KeyItem(kMouseFirst + button);
        SendMessageW(c, CB_RESETCONTENT, 0, 0);
        int sel = 0;
        for (int i = 0; i < wet::keybinds::kPadChoiceCount; i++)
        {
            SendMessageW(c, CB_ADDSTRING, 0, LPARAM(Wide(wet::keybinds::kPadChoices[i].label).c_str()));
            if (value == wet::keybinds::kPadChoices[i].name)
                sel = i;
        }
        SendMessageW(c, CB_SETCURSEL, WPARAM(sel), 0);
    }

    std::string SelectedMouse(int button)
    {
        int sel = int(SendMessageW(KeyItem(kMouseFirst + button), CB_GETCURSEL, 0, 0));
        return sel >= 0 && sel < wet::keybinds::kPadChoiceCount ? wet::keybinds::kPadChoices[sel].name : "NONE";
    }

    void CloseKeys()
    {
        if (!s_keysWindow)
            return;
        EnableWindow(s_window, TRUE);
        DestroyWindow(s_keysWindow);
        s_keysWindow = nullptr;
        SetForegroundWindow(s_window);
    }

    LRESULT CALLBACK KeysProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_COMMAND:
            switch (LOWORD(wp))
            {
            case kKeysOk:
                for (int i = 0; i < wet::keybinds::kActionCount; i++)
                    s_ini.SetString(std::string("key_") + wet::keybinds::kActions[i].id, SelectedKey(i));
                for (int b = 0; b < 5; b++)
                    s_ini.SetString(wet::keybinds::kMouseButtons[b].id, SelectedMouse(b));
                CloseKeys();
                return 0;
            case kKeysReset:
                for (int i = 0; i < wet::keybinds::kActionCount; i++)
                    SelectKey(i, wet::keybinds::kActions[i].fallback);
                for (int b = 0; b < 5; b++)
                    SelectMouse(b, wet::keybinds::kMouseButtons[b].fallback);
                return 0;
            case kKeysCancel:
            case IDCANCEL:
                CloseKeys();
                return 0;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            return Colours(msg, wp, lp);
        case WM_DRAWITEM:
        {
            const auto& d = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            bool primary = d.CtlID == kKeysOk || d.CtlID == kLabOk;
            fnlook::DrawButton(d, primary, false, s_font, s_boldFont);
            return TRUE;
        }
        case WM_CLOSE:
            CloseKeys();
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void OpenKeys()
    {
        if (s_keysWindow)
            return;
        constexpr int kRows = (wet::keybinds::kActionCount + 1) / 2;
        constexpr int kMouseRows = 3;   // five mouse buttons, two per row, under a heading
        RECT rc{ 0, 0, S(560), S(kRows * 30 + 64 + 28 + kMouseRows * 30) };
        DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
        AdjustWindowRect(&rc, style, FALSE);
        RECT owner;
        GetWindowRect(s_window, &owner);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        s_keysWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, L"FightNightLauncherKeys", L"Keyboard and mouse bindings", style,
                                       (owner.left + owner.right - w) / 2, (owner.top + owner.bottom - h) / 2, w, h,
                                       s_window, nullptr, GetModuleHandleW(nullptr), nullptr);
        fnlook::DarkTitleBar(s_keysWindow);
        s_parent = s_keysWindow;
        for (int i = 0; i < wet::keybinds::kActionCount; i++)
        {
            int x = (i % 2) * 280 + 12, y = (i / 2) * 30 + 12;
            Make(L"STATIC", Wide(wet::keybinds::kActions[i].label).c_str(), SS_LEFT, x, y + 3, 120, 18, 0);
            Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x + 124, y, 136, 300, kKeyFirst + i);
            std::string key = std::string("key_") + wet::keybinds::kActions[i].id;
            SelectKey(i, s_ini.GetString(key, wet::keybinds::kActions[i].fallback));
        }
        int my = kRows * 30 + 18;
        Make(L"STATIC", L"Mouse buttons (each presses a controller button)", SS_LEFT, 12, my, 400, 18, 0);
        for (int b = 0; b < 5; b++)
        {
            int x = (b % 2) * 280 + 12, y = my + 24 + (b / 2) * 30;
            Make(L"STATIC", Wide(wet::keybinds::kMouseButtons[b].label).c_str(), SS_LEFT, x, y + 3, 120, 18, 0);
            Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x + 124, y, 136, 300, kMouseFirst + b);
            SelectMouse(b, s_ini.GetString(wet::keybinds::kMouseButtons[b].id, wet::keybinds::kMouseButtons[b].fallback));
        }
        int by = my + 24 + kMouseRows * 30 + 4;
        Make(L"BUTTON", L"Reset to defaults", BS_PUSHBUTTON | WS_TABSTOP, 12, by, 140, 28, kKeysReset);
        Make(L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP, 338, by, 100, 28, kKeysOk);
        Make(L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, 448, by, 100, 28, kKeysCancel);
        EnableWindow(s_window, FALSE);
        ShowWindow(s_keysWindow, SW_SHOW);
    }

    // ---- The options, a section at a time (menu_ui.h draws them) ----
    using fnc::ui::Kind;
    void AddSection(const wchar_t* name, const wchar_t* note, const wchar_t* help, bool lab = false)
    {
        auto& all = fnc::ui::s_sections;
        const int i = int(all.size());
        fnc::ui::Section section;
        section.name = name, section.note = note, section.help = help, section.lab = lab;
        section.tab = fnc::ui::Make(s_window, Kind::Tab, kTabFirst + i, name, 0, 0, 10, 10, help, i);
        all.push_back(std::move(section));
    }
    HWND AddRow(Kind kind, int id, const wchar_t* label, const wchar_t* help, int index = 0)
    {
        auto& rows = fnc::ui::s_sections.back().rows;
        rows.push_back(fnc::ui::Make(s_window, kind, id, label, 0, 0, 10, 10, help, index));
        return rows.back();
    }
    HWND Combo(int id, const wchar_t* label, std::initializer_list<const wchar_t*> items, int selected, const wchar_t* help)
    {
        HWND c = AddRow(Kind::List, id, label, help);
        for (auto* item : items)
            SendMessageW(c, CB_ADDSTRING, 0, LPARAM(item));
        SendMessageW(c, CB_SETCURSEL, WPARAM(selected), 0);
        return c;
    }
    void Check(int id, const wchar_t* label, bool on, const wchar_t* help)
    {
        SendMessageW(AddRow(Kind::Check, id, label, help), BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    void Slider(int id, const wchar_t* label, int lo, int hi, int value, const wchar_t* suffix, const wchar_t* help)
    {
        HWND t = AddRow(Kind::Slider, id, label, help);
        fnc::ui::Data(t)->suffix = suffix;
        SendMessageW(t, TBM_SETRANGE, TRUE, MAKELPARAM(lo, hi));
        SendMessageW(t, TBM_SETPOS, TRUE, value);
    }
    void Button(int id, const wchar_t* label, const wchar_t* button, const wchar_t* help)
    {
        fnc::ui::Data(AddRow(Kind::Button, id, label, help))->button = button;
    }

    // WM_CTLCOLOR* for the smaller windows: light text on the dark panels,
    // input fields a shade lighter.
    LRESULT Colours(UINT msg, WPARAM wp, LPARAM lp)
    {
        HDC dc = HDC(wp);
        HWND c = HWND(lp);
        if (msg != WM_CTLCOLORSTATIC)
            return fnlook::Colour(dc, fnlook::kText, true);
        return fnlook::Colour(dc, IsWindowEnabled(c) ? fnlook::kText : fnlook::kOff, false);
    }

    // game/extracted above the launcher's folder (as FightNightRecomp.exe looks for it).
    fs::path FindGame()
    {
        std::error_code ec;
        for (fs::path dir = s_dir; !dir.empty(); dir = dir.parent_path())
        {
            if (fs::exists(dir / "game" / "extracted" / "default.xex", ec))
                return dir / "game" / "extracted";
            if (dir == dir.parent_path())
                break;
        }
        return {};
    }

    // ---- The pictures ----
    // The project's own (docs/banner.jpg), built into the launcher; the boxer on the right can be
    // one of yours instead: launcher_banner.png / .jpg next to the launcher.
    std::unique_ptr<Gdiplus::Bitmap> Decode(const void* data, size_t size)
    {
        HGLOBAL memory = size ? GlobalAlloc(GMEM_MOVEABLE, size) : nullptr;
        if (!memory)
            return nullptr;
        std::memcpy(GlobalLock(memory), data, size);
        GlobalUnlock(memory);
        IStream* stream = nullptr;
        if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream)))
            return nullptr;
        auto picture = std::make_unique<Gdiplus::Bitmap>(stream);   // keeps the stream
        stream->Release();
        if (picture->GetLastStatus() != Gdiplus::Ok || !picture->GetWidth())
            return nullptr;
        return picture;
    }
    void LoadPictures()
    {
        if (HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(100), MAKEINTRESOURCEW(10)))   // RCDATA
            fnc::ui::s_art = Decode(LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
        for (const char* name : { "launcher_banner.png", "launcher_banner.jpg", "launcher_banner.jpeg" })
            if (!fnc::ui::s_own && fs::exists(s_dir / name))
            {
                std::ifstream f(s_dir / name, std::ios::binary);
                const std::vector<char> data{ std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
                fnc::ui::s_own = Decode(data.data(), data.size());
            }
    }

    // The line under the footer: the version, or what's missing.
    void UpdateStatus()
    {
        std::wstring text;
        const bool ready = fs::exists(s_dir / "FightNightRecomp.exe") && !s_gameDir.empty();
        if (!fs::exists(s_dir / "FightNightRecomp.exe"))
            text = L"FightNightRecomp.exe is missing: the launcher must be next to it.";
        else if (s_gameDir.empty())
            text = L"Game files not found: put your extracted disc in game\\extracted (with default.xex).";
        else
        {
            text = L"Version " + std::wstring(WET_VERSION, WET_VERSION + std::strlen(WET_VERSION));
#if WET_FNC_TU2
            text += L"     Title Update #2";
#endif
            std::error_code ec;
            int packs = 0;
            for (fs::directory_iterator it(wet::extras::DlcFolder(s_hddDir), ec), end; !ec && it != end; it.increment(ec))
                packs += it->is_directory(ec);
            if (packs)
                text += L"     " + std::to_wstring(packs) + (packs == 1 ? L" DLC pack installed" : L" DLC packs installed");
        }
        fnc::ui::Data(Item(kStatus))->value = !ready;   // gold: needs attention
        SetWindowTextW(Item(kStatus), text.c_str());
        EnableWindow(Item(kPlay), ready);
    }

    bool Checked(int id) { return SendMessageW(Item(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
    int Selected(int id) { return int(SendMessageW(Item(id), CB_GETCURSEL, 0, 0)); }
    int Pos(int id) { return int(SendMessageW(Item(id), TBM_GETPOS, 0, 0)); }

    std::string ChosenMonitor(int sel);

    void SaveSettings()
    {
        int fps = Selected(kFps);
        s_ini.Set("fps", s_fpsValues[fps < 0 ? 0 : size_t(fps)]);
        s_ini.Set("resolution_scale", Selected(kResolution) + 1);
        s_ini.Set("fullscreen", Checked(kFullscreen));
        s_ini.Set("show_fps", Checked(kShowFps));
        s_ini.Set("filter", Selected(kFilter));
        s_ini.Set("sharpness", Pos(kSharpness));
        s_ini.Set("antialiasing", Selected(kAntialiasing));
        s_ini.Set("vsync", Checked(kVsync));
        s_ini.Set("mouse_aim", Checked(kMouseAim));
        s_ini.Set("mouse_sensitivity", Pos(kSensitivity));
        s_ini.Set("brightness", Pos(kBrightness));
        s_ini.Set("contrast", Pos(kContrast));
        s_ini.Set("gamma", Pos(kGamma));
        s_ini.Set("saturation", Pos(kSaturation));
        s_ini.Set("mouse_invert_y", Checked(kInvertY));
        s_ini.Set("vibration", Checked(kVibration));
        s_ini.Set("rov", Checked(kRov));
        s_ini.Set("button_prompts", Selected(kPrompts));
        // Cheats: the same keys as F1 > Cheats
        s_ini.Set("cheat_infinite_stamina", Checked(kCheatStamina));
        s_ini.Set("cheat_infinite_health", Checked(kCheatHealth));
        s_ini.Set("cheat_super_punch", Checked(kCheatSuperPunch));
        s_ini.Set("cheat_one_hit_ko", Checked(kCheatKo));
        s_ini.Set("cheat_weak_opponent", Checked(kCheatWeak));
        s_ini.Set("cheat_no_opponent_recovery", Checked(kCheatNoRecovery));
        s_ini.Set("cheat_clock_speed", 1 << std::max(0, Selected(kClockSpeed)));
        s_ini.Set("gore", 1 << std::max(0, Selected(kGore)));
        s_ini.Set("no_blood_stoppage", Checked(kNoStoppage));
        s_ini.Set("shader_cache", Checked(kShaderCache));
        s_ini.Set("video_mode", Checked(kVideoMode));
        s_ini.Set("achievement_popups", Checked(kPopups));
        s_ini.Set("skip_intro", Checked(kSkipIntro));
        s_ini.Set("anisotropic_filtering", Checked(kAniso));
        s_ini.Set("save_backups", Checked(kSaveBackups));
        s_ini.Set("async_shaders", Checked(kAsyncShaders));
        s_ini.Set("shader_preload", Checked(kShaderPreload));
        {
            static const int kLanguageIds[] = { 0, 1, 3, 4, 5, 6 };
            int pick = Selected(kLanguage);
            s_ini.Set("language", kLanguageIds[pick >= 0 && pick < 6 ? pick : 0]);
        }
        s_ini.SetString("monitor", ChosenMonitor(Selected(kMonitor)));
        if (fnc::ui::s_labChanged && fnc::ui::s_lab.Save(s_dir / "fighterlab.ini"))
            fnc::ui::s_labChanged = false;
        if (!s_ini.Save(s_iniPath))
            MessageBoxW(s_window, L"Could not save fightnight.ini.", L"Fight Night Launcher", MB_ICONERROR);
    }

    void Play()
    {
        SaveSettings();
        std::wstring exe = (s_dir / "FightNightRecomp.exe").wstring();
        std::wstring cmd = L"\"" + exe + L"\"";
        STARTUPINFOW si{ sizeof(si) };
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, s_dir.c_str(), &si, &pi))
        {
            MessageBoxW(s_window, L"Could not start FightNightRecomp.exe.", L"Fight Night Launcher", MB_ICONERROR);
            return;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        DestroyWindow(s_window);
    }

    // ---- Saves: back up and import ----
    // The saves are game\hdd\content\45410915\00000001 (one folder per save,
    // save1 ..., holding header.hdr and the game's .nsg files, plus save1.name),
    // the achievements game\hdd\achievements.ini.
    fs::path SaveFolder() { return s_hddDir / L"content" / L"45410915" / L"00000001"; }

    // A save folder: holds the game's .nsg files.
    bool IsSaveDir(const fs::path& dir)
    {
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; it != end; it.increment(ec))
        {
            std::wstring ext = it->path().extension().wstring();
            for (auto& c : ext)
                c = wchar_t(towlower(c));
            if (ext == L".nsg")
                return true;
        }
        return false;
    }

    // PowerShell's Compress-Archive / Expand-Archive, hidden; true when it worked.
    bool PowerShell(const std::wstring& script)
    {
        std::wstring cmd = L"powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + script + L"\"";
        STARTUPINFOW si{ sizeof(si) };
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, s_dir.c_str(), &si,
                            &pi))
            return false;
        WaitForSingleObject(pi.hProcess, 120000);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return code == 0;
    }

    std::wstring Stamp()
    {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t text[32];
        std::swprintf(text, 32, L"%04d-%02d-%02d_%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
        return text;
    }

    // Zips the saves (content folder) and achievements.ini to `zip`.
    bool BackupTo(const fs::path& zip)
    {
        std::error_code ec;
        std::vector<std::wstring> parts;
        if (fs::exists(s_hddDir / L"content", ec))
            parts.push_back(L"'" + (s_hddDir / L"content").wstring() + L"'");
        if (fs::exists(s_hddDir / L"achievements.ini", ec))
            parts.push_back(L"'" + (s_hddDir / L"achievements.ini").wstring() + L"'");
        if (parts.empty())
            return false;
        std::wstring list;
        for (auto& p : parts)
            list += (list.empty() ? L"" : L",") + p;
        fs::create_directories(zip.parent_path(), ec);
        return PowerShell(L"Compress-Archive -Force -Path " + list + L" -DestinationPath '" + zip.wstring() + L"'") &&
               fs::exists(zip, ec);
    }

    bool HaveSaves()
    {
        std::error_code ec;
        return fs::exists(SaveFolder(), ec) && !fs::is_empty(SaveFolder(), ec);
    }

    void BackupSaves()
    {
        if (!HaveSaves())
        {
            MessageBoxW(s_window, L"There are no saves yet.", L"Fight Night Launcher", MB_ICONINFORMATION);
            return;
        }
        wchar_t file[MAX_PATH] = {};
        std::wstring name = L"FightNight-saves-" + Stamp() + L".zip";
        wcsncpy(file, name.c_str(), MAX_PATH - 1);
        wchar_t docs[MAX_PATH] = {};
        SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs);
        OPENFILENAMEW ofn{ sizeof(ofn) };
        ofn.hwndOwner = s_window;
        ofn.lpstrFilter = L"Zip files (*.zip)\0*.zip\0";
        ofn.lpstrFile = file;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrInitialDir = docs;
        ofn.lpstrDefExt = L"zip";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&ofn))
            return;
        if (BackupTo(file))
        {
            std::wstring select = L"/select,\"" + std::wstring(file) + L"\"";
            ShellExecuteW(s_window, L"open", L"explorer.exe", select.c_str(), nullptr, SW_SHOWNORMAL);
            MessageBoxW(s_window, (L"Saves and achievements backed up to\n" + std::wstring(file)).c_str(), L"Fight Night Launcher",
                        MB_ICONINFORMATION);
        }
        else
            MessageBoxW(s_window, L"Couldn't make the backup.", L"Fight Night Launcher", MB_ICONWARNING);
    }

    // The folder holding the saves in `dir`: the parent of the first save folder
    // found (our backups, Xenia's content folder), searched up to 8 levels down.
    fs::path FindSaveFiles(const fs::path& dir)
    {
        std::error_code ec;
        if (IsSaveDir(dir))
            return dir.parent_path();
        for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
             it != end; it.increment(ec))
        {
            if (it.depth() > 8)
            {
                it.disable_recursion_pending();
                continue;
            }
            if (it->is_directory(ec) && IsSaveDir(it->path()))
                return it->path().parent_path();
        }
        return {};
    }

    void ImportSaves(bool fromZip)
    {
        fs::path source;
        if (fromZip)
        {
            wchar_t file[MAX_PATH] = {};
            OPENFILENAMEW ofn{ sizeof(ofn) };
            ofn.hwndOwner = s_window;
            ofn.lpstrFilter = L"Save backups (*.zip)\0*.zip\0";
            ofn.lpstrFile = file;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (!GetOpenFileNameW(&ofn))
                return;
            source = file;
        }
        else
        {
            IFileOpenDialog* dlg = nullptr;
            if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog,
                                        reinterpret_cast<void**>(&dlg))))
                return;
            DWORD opts = 0;
            dlg->GetOptions(&opts);
            dlg->SetOptions(opts | FOS_PICKFOLDERS);
            dlg->SetTitle(L"The folder with your Fight Night saves (a save folder, or one above it, e.g. Xenia's content folder)");
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->Show(s_window)) && SUCCEEDED(dlg->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    source = path;
                    CoTaskMemFree(path);
                }
                item->Release();
            }
            dlg->Release();
            if (source.empty())
                return;
        }

        std::error_code ec;
        fs::path temp;
        fs::path from = source;
        if (fromZip)
        {
            wchar_t tmp[MAX_PATH];
            GetTempPathW(MAX_PATH, tmp);
            temp = fs::path(tmp) / (L"fightnight-save-import-" + Stamp());
            fs::remove_all(temp, ec);
            if (!PowerShell(L"Expand-Archive -Force -Path '" + source.wstring() + L"' -DestinationPath '" + temp.wstring() + L"'"))
            {
                MessageBoxW(s_window, L"Couldn't open that zip.", L"Fight Night Launcher", MB_ICONWARNING);
                return;
            }
            from = temp;
        }
        fs::path saves = FindSaveFiles(from);
        if (saves.empty())
        {
            fs::remove_all(temp, ec);
            MessageBoxW(s_window,
                        L"No Fight Night saves found there (a save folder with .nsg files).",
                        L"Fight Night Launcher", MB_ICONWARNING);
            return;
        }
        // Our own backup also has achievements.ini at its top.
        fs::path achievements = from / L"achievements.ini";
        bool withAchievements = fromZip && fs::exists(achievements, ec);
        if (MessageBoxW(s_window,
                        (L"Import the saves from\n" + saves.wstring() + L"?\n\nYour current saves" +
                         std::wstring(withAchievements ? L" and achievements" : L"") +
                         L" are replaced. They're backed up first to game\\hdd\\save-backups. Close the game before "
                         L"importing.")
                            .c_str(),
                        L"Fight Night Launcher", MB_YESNO | MB_ICONQUESTION) != IDYES)
        {
            fs::remove_all(temp, ec);
            return;
        }
        if (HaveSaves() && !BackupTo(s_hddDir / L"save-backups" / (L"before-import-" + Stamp() + L".zip")))
        {
            fs::remove_all(temp, ec);
            MessageBoxW(s_window, L"Couldn't back up the current saves, so nothing was imported.", L"Fight Night Launcher",
                        MB_ICONWARNING);
            return;
        }
        fs::path target = SaveFolder();
        fs::remove_all(target, ec);
        fs::create_directories(target, ec);
        fs::copy(saves, target, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        bool ok = !ec;
        if (ok && withAchievements)
            fs::copy_file(achievements, s_hddDir / L"achievements.ini", fs::copy_options::overwrite_existing, ec);
        fs::remove_all(temp, ec);
        MessageBoxW(s_window, ok ? L"Saves imported." : L"Some files couldn't be copied (is the game running?).",
                    L"Fight Night Launcher", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
    }

    // ---- Free up space: what only building needed (launcher/maintenance.h) ----
    void FreeSpace()
    {
        fs::path repo = s_dir.parent_path().parent_path();   // <repo>\build\runtime
        std::error_code ec;
        std::vector<wet::maintenance::Part> parts;
        if (fs::exists(repo / L".git", ec) || fs::exists(repo / L"CMakeLists.txt", ec))
        {
            parts.push_back(wet::maintenance::Leftovers(repo));
            parts.push_back(wet::maintenance::Tools(repo));
        }
        parts.push_back(wet::maintenance::Captures(s_dir));
        uint64_t total = 0;
        std::wstring list;
        for (auto& p : parts)
            if (p.bytes)
            {
                total += p.bytes;
                list += L"  \u2022 " + p.what + L": " + wet::maintenance::Size(p.bytes) + L"\n";
            }
        if (!total)
        {
            MessageBoxW(s_window, L"Nothing to clean up.", L"Fight Night Launcher", MB_ICONINFORMATION);
            return;
        }
        if (MessageBoxW(s_window,
                        (L"Delete these?\n\n" + list + L"\nThat frees " + wet::maintenance::Size(total) +
                         L". The game keeps working, and your saves and settings stay. The next update downloads the "
                         L"tools again and rebuilds from scratch, so it takes as long as the first install.")
                            .c_str(),
                        L"Fight Night Launcher - free up space", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        bool ok = true;
        for (auto& p : parts)
            ok &= wet::maintenance::Delete(p);
        MessageBoxW(s_window, ok ? (L"Freed " + wet::maintenance::Size(total) + L".").c_str()
                                 : L"Some files couldn't be deleted (is something using them?).",
                    L"Fight Night Launcher", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
    }

    // A small menu under a row's button.
    int ButtonMenu(int row, std::initializer_list<std::pair<int, const wchar_t*>> items)
    {
        std::vector<fnc::ui::MenuItem> list;
        for (auto& [id, text] : items)
            list.push_back({ id, text ? text : L"", false });
        return fnc::ui::PickFrom(s_window, list, fnc::ui::Below(Item(row), fnc::ui::kPanelW - 8), TPM_RIGHTALIGN);
    }

    // ---- DLC and the Title Update (extras.h) ----
    void RunSetup(const std::wstring& arguments);

    // DLC packages are unpacked for the game to find when it starts. Title Update #2
    // is built into the game, so Setup rebuilds it with that.
    void AddDlc()
    {
        std::vector<wchar_t> buffer(32768, L'\0');
        OPENFILENAMEW ofn{ sizeof(ofn) };
        ofn.hwndOwner = s_window;
        ofn.lpstrFilter = L"Title Update and DLC packages (all files)\0*.*\0";
        ofn.lpstrFile = buffer.data();
        ofn.nMaxFile = DWORD(buffer.size());
        ofn.lpstrTitle = L"Your Fight Night Champion Title Update and DLC package files";
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
        if (!GetOpenFileNameW(&ofn))
            return;
        // One file: its full path. Several: the folder, then each name.
        std::vector<fs::path> files;
        fs::path first = buffer.data();
        for (const wchar_t* p = buffer.data() + wcslen(buffer.data()) + 1; *p; p += wcslen(p) + 1)
            files.push_back(first / p);
        if (files.empty())
            files.push_back(first);

        SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        std::wstring added, problems;
        fs::path titleUpdate;
        for (const fs::path& path : files)
        {
            wet::extras::File file = wet::extras::Identify(path);
            if (file.kind == wet::extras::Kind::Dlc && wet::extras::AddDlc(file, s_hddDir))
            {
                added += L"  \u2022 " + file.name + L"\n";
                continue;
            }
            if (file.kind == wet::extras::Kind::TitleUpdate)
            {
#if WET_FNC_TU2
                file.why = L"Title Update #2 is already built into this game";
#else
                titleUpdate = path;
                continue;
#endif
            }
            problems += L"  \u2022 " + file.name + L": " + file.why + L"\n";
        }
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        std::wstring text;
        if (!added.empty())
            text += L"Added:\n" + added + L"\nStart the game (or restart it) to use it.";
        if (!problems.empty())
            text += std::wstring(text.empty() ? L"" : L"\n\n") + L"Not added:\n" + problems;
        if (!text.empty())
            MessageBoxW(s_window, text.c_str(), L"Fight Night Launcher - DLC", added.empty() ? MB_ICONWARNING : MB_ICONINFORMATION);
        if (!titleUpdate.empty() &&
            MessageBoxW(s_window,
                        L"Rebuild the game with this Title Update?\n\nIt adds Bare Knuckle mode (with the DLC it comes in). The "
                        L"launcher closes, Setup checks the file, gets the latest version and builds it (10-30 minutes), then "
                        L"the launcher opens again. Your saves, DLC and settings are copied over. Close the game first.",
                        L"Fight Night Launcher - Title Update", MB_YESNO | MB_ICONQUESTION) == IDYES)
            RunSetup(L" --extra \"" + titleUpdate.wstring() + L"\"");
    }

    void OpenSaves()
    {
        std::error_code ec;
        fs::create_directories(s_hddDir, ec);
        ShellExecuteW(s_window, L"open", s_hddDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    void ClearShaders()
    {
        fs::path dir = s_hddDir / "shaders";
        std::error_code ec;
        if (!fs::exists(dir, ec))
        {
            MessageBoxW(s_window, L"The shader cache is already empty.", L"Fight Night Launcher", MB_ICONINFORMATION);
            return;
        }
        if (MessageBoxW(s_window,
                        L"Delete the shader cache?\n\nIt is rebuilt as you play; effects stutter once more the "
                        L"first time they appear.",
                        L"Fight Night Launcher", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        fs::remove_all(dir, ec);
        MessageBoxW(s_window, ec ? L"Some files could not be deleted (is the game running?)." : L"Shader cache cleared.",
                    L"Fight Night Launcher", ec ? MB_ICONWARNING : MB_ICONINFORMATION);
    }

    // ---- Update check: the latest release on GitHub vs. this build ----
    constexpr UINT kUpdateResult = WM_APP + 1;   // lParam: new std::wstring*
    constexpr UINT kGoreAsk = WM_APP + 40;

    std::string HttpsGet(const wchar_t* host, const wchar_t* path)
    {
        std::string body;
        HINTERNET session = WinHttpOpen(L"FightNight-Launcher", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session)
            return body;
        WinHttpSetTimeouts(session, 5000, 5000, 5000, 5000);
        HINTERNET connect = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
        HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                                    : nullptr;
        if (request && WinHttpSendRequest(request, L"Accept: application/vnd.github+json\r\n", DWORD(-1), nullptr, 0,
                                          0, 0) &&
            WinHttpReceiveResponse(request, nullptr))
        {
            DWORD size = 0;
            while (WinHttpQueryDataAvailable(request, &size) && size)
            {
                std::string chunk(size, '\0');
                DWORD read = 0;
                if (!WinHttpReadData(request, chunk.data(), size, &read) || !read)
                    break;
                body.append(chunk.data(), read);
            }
        }
        if (request)
            WinHttpCloseHandle(request);
        if (connect)
            WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return body;
    }

    // "0.1.0" -> {0, 1, 0}
    std::vector<int> VersionNumbers(const std::string& v)
    {
        std::vector<int> out;
        int n = -1;
        for (char c : v)
        {
            if (c >= '0' && c <= '9')
                n = (n < 0 ? 0 : n * 10) + (c - '0');
            else if (c == '.' && n >= 0)
            {
                out.push_back(n);
                n = -1;
            }
            else if (n >= 0 || !out.empty())
                break;
        }
        if (n >= 0)
            out.push_back(n);
        return out;
    }

    std::atomic<bool> s_updateAvailable{ false };

    bool CanRunSetup()
    {
        fs::path repo = s_dir.parent_path().parent_path();   // <repo>\build\runtime
        fs::path setup = s_dir / L"FightNightSetup.exe";
        std::error_code ec;
        if (!fs::exists(repo / L".git", ec) || !fs::exists(setup, ec))
        {
            MessageBoxW(s_window,
                        L"This copy can't update itself (it isn't a built source folder with FightNightSetup.exe). Download "
                        L"FightNightSetup.exe from the GitHub releases page and run it.",
                        L"Fight Night Launcher", MB_ICONINFORMATION);
            ShellExecuteW(s_window, L"open", L"https://github.com/zonehammer/fightnight-recomp/releases/latest", nullptr,
                          nullptr, SW_SHOWNORMAL);
            return false;
        }
        return true;
    }

    void UpdateNow()
    {
        if (!CanRunSetup())
            return;
        if (MessageBoxW(s_window,
                        L"Update to the latest version?\n\nThe launcher closes, Setup downloads the new code and "
                        L"rebuilds (a few minutes, longer if the tools have to be downloaded again), then the launcher "
                        L"opens again. Your saves and settings stay. Close the game first.",
                        L"Fight Night Launcher", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        RunSetup(L"");
    }

    // Setup (built with the launcher) updates the source to the latest release and
    // rebuilds. It runs from a copy, since the build replaces the programs in this
    // folder, and the launcher closes so its exe can be replaced.
    void RunSetup(const std::wstring& arguments)
    {
        if (!CanRunSetup())
            return;
        std::error_code ec;
        fs::path repo = s_dir.parent_path().parent_path();
        fs::path setup = s_dir / L"FightNightSetup.exe";
        SaveSettings();
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        fs::path copy = fs::path(tmp) / L"FightNightSetup-update.exe";
        fs::copy_file(setup, copy, fs::copy_options::overwrite_existing, ec);
        std::wstring cmd = L"\"" + copy.wstring() + L"\" --update \"" + repo.parent_path().wstring() + L"\"" + arguments;
        STARTUPINFOW si{ sizeof(si) };
        PROCESS_INFORMATION pi{};
        if (ec || !CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, tmp, &si, &pi))
        {
            MessageBoxW(s_window, L"Couldn't start Setup for the update.", L"Fight Night Launcher", MB_ICONWARNING);
            return;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        DestroyWindow(s_window);
    }

    void CheckForUpdates()
    {
        if (s_updateAvailable)
        {
            UpdateNow();
            return;
        }
        SetWindowTextW(Item(kUpdateText), L"Checking...");
        EnableWindow(Item(kCheckUpdates), FALSE);
        std::thread([] {
            std::string json = HttpsGet(L"api.github.com", L"/repos/zonehammer/fightnight-recomp/releases/latest");
            std::wstring* text = new std::wstring;
            size_t at = json.find("\"tag_name\"");
            size_t q1 = at == std::string::npos ? at : json.find('"', json.find(':', at) + 1);
            size_t q2 = q1 == std::string::npos ? q1 : json.find('"', q1 + 1);
            if (q2 == std::string::npos)
                *text = L"Couldn't reach GitHub (offline?).";
            else
            {
                std::string tag = json.substr(q1 + 1, q2 - q1 - 1);
                std::vector<int> latest = VersionNumbers(tag), mine = VersionNumbers(WET_VERSION);
                std::wstring wtag(tag.begin(), tag.end());
                if (latest > mine)
                {
                    *text = L"Version " + wtag + L" is out: press Update now to get it (it rebuilds; 2-30 minutes).";
                    s_updateAvailable = true;
                }
                else
                    *text = L"Up to date (latest release " + wtag + L").";
            }
            PostMessageW(s_window, kUpdateResult, 0, LPARAM(text));
        }).detach();
    }

    // ---- Bug report: fightnight.log, fightnight.ini, xenia_gpu.log and system info in a zip ----
    std::wstring RegString(const wchar_t* key, const wchar_t* value)
    {
        wchar_t buf[256] = {};
        DWORD size = sizeof(buf);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS)
            return buf;
        return L"?";
    }

    void ReportBug()
    {
        std::error_code ec;
        fs::path dir = s_dir / L"bug-report";
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        for (const wchar_t* name : { L"fightnight.log", L"fightnight.ini", L"xenia_gpu.log", L"profile.txt" })
            if (fs::exists(s_dir / name, ec))
                fs::copy_file(s_dir / name, dir / name, fs::copy_options::overwrite_existing, ec);
        {
            std::wofstream info(dir / L"system.txt");
            info << L"Fight Night Recomp " << std::wstring(WET_VERSION, WET_VERSION + std::strlen(WET_VERSION)) << L"\n";
            const wchar_t* nt = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
            info << L"Windows: " << RegString(nt, L"ProductName") << L" " << RegString(nt, L"DisplayVersion")
                 << L" build " << RegString(nt, L"CurrentBuild") << L"\n";
            info << L"CPU: " << RegString(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString")
                 << L"\n";
            DISPLAY_DEVICEW dev{ sizeof(dev) };
            for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dev, 0); i++)
                if (dev.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)
                    info << L"GPU: " << dev.DeviceString << L"\n";
            MEMORYSTATUSEX mem{ sizeof(mem) };
            GlobalMemoryStatusEx(&mem);
            info << L"RAM: " << (mem.ullTotalPhys >> 20) << L" MB\n";
            info << L"Screen: " << GetSystemMetrics(SM_CXSCREEN) << L"x" << GetSystemMetrics(SM_CYSCREEN) << L"\n";
        }
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t name[64];
        std::swprintf(name, 64, L"FightNight-bug-report-%04d%02d%02d-%02d%02d.zip", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
        fs::path zip = s_dir / name;
        std::wstring cmd = L"powershell -NoProfile -NonInteractive -Command \"Compress-Archive -Force -Path '" +
                           (dir / L"*").wstring() + L"' -DestinationPath '" + zip.wstring() + L"'\"";
        STARTUPINFOW si{ sizeof(si) };
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        bool ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                                 s_dir.c_str(), &si, &pi);
        if (ok)
        {
            WaitForSingleObject(pi.hProcess, 30000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        if (!ok || !fs::exists(zip, ec))
        {
            MessageBoxW(s_window, (L"Couldn't make the zip. The files are in:\n" + dir.wstring()).c_str(),
                        L"Fight Night Launcher", MB_ICONWARNING);
            ShellExecuteW(s_window, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        fs::remove_all(dir, ec);
        std::wstring select = L"/select,\"" + zip.wstring() + L"\"";
        ShellExecuteW(s_window, L"open", L"explorer.exe", select.c_str(), nullptr, SW_SHOWNORMAL);
        if (MessageBoxW(s_window,
                        (std::wstring(L"Saved ") + name +
                         L" (logs, settings and system info - nothing else).\n\nOpen the GitHub issue page to "
                         L"report the bug? Attach the zip and describe what happened.")
                            .c_str(),
                        L"Fight Night Launcher", MB_YESNO | MB_ICONINFORMATION) == IDYES)
            ShellExecuteW(s_window, L"open", L"https://github.com/zonehammer/fightnight-recomp/issues/new", nullptr, nullptr,
                          SW_SHOWNORMAL);
    }

    // ---- Monitor choice (fightnight.ini monitor = \\.\DISPLAYn; empty = the main display) ----
    std::vector<std::wstring> s_monitors;   // device names, in the combo's order after "Main display"

    void FillMonitors(HWND combo, const std::string& chosen)
    {
        struct Ctx { HWND combo; const std::string* chosen; int sel; };
        Ctx c{ combo, &chosen, 0 };
        SendMessageW(combo, CB_ADDSTRING, 0, LPARAM(L"Main display"));
        s_monitors.clear();
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(p);
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(m, &info)) return TRUE;
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode);
            std::wstring name = info.szDevice;
            std::wstring shortName = name.substr(name.find_last_of(L'\\') + 1);   // DISPLAY2
            wchar_t text[160];
            std::swprintf(text, 160, L"%ls: %ldx%ld, %lu Hz%ls", shortName.c_str(), info.rcMonitor.right - info.rcMonitor.left,
                          info.rcMonitor.bottom - info.rcMonitor.top, mode.dmDisplayFrequency,
                          (info.dwFlags & MONITORINFOF_PRIMARY) ? L" (main)" : L"");
            SendMessageW(c->combo, CB_ADDSTRING, 0, LPARAM(text));
            s_monitors.push_back(name);
            std::wstring want(c->chosen->begin(), c->chosen->end());
            if (!want.empty() && _wcsicmp(want.c_str(), name.c_str()) == 0)
                c->sel = int(s_monitors.size());
            return TRUE;
        }, reinterpret_cast<LPARAM>(&c));
        SendMessageW(combo, CB_SETCURSEL, WPARAM(c.sel), 0);
    }

    std::string ChosenMonitor(int sel)
    {
        if (sel <= 0 || size_t(sel) > s_monitors.size()) return {};
        const std::wstring& w = s_monitors[size_t(sel) - 1];
        return std::string(w.begin(), w.end());   // \\.\DISPLAYn: ASCII
    }

    // ---- Small tool windows: achievements, controller test, saving a fighter ----
    HWND s_toolWindow = nullptr;
    int s_labCorner = 0;
    int s_gore = 0;   // the level in use: 0 is the game's own

    HWND OpenTool(const wchar_t* cls, const wchar_t* title, int w, int h)
    {
        if (s_toolWindow)
            DestroyWindow(s_toolWindow);
        RECT rc{ 0, 0, S(w), S(h) };
        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
        AdjustWindowRect(&rc, style, FALSE);
        RECT owner;
        GetWindowRect(s_window, &owner);
        int ww = rc.right - rc.left, hh = rc.bottom - rc.top;
        s_toolWindow = CreateWindowExW(0, cls, title, style, (owner.left + owner.right - ww) / 2,
                                       (owner.top + owner.bottom - hh) / 2, ww, hh, s_window, nullptr,
                                       GetModuleHandleW(nullptr), nullptr);
        fnlook::DarkTitleBar(s_toolWindow);
        return s_toolWindow;
    }

    std::wstring FromUtf8(const std::string& s)
    {
        if (s.empty()) return {};
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
        std::wstring w(size_t(std::max(n, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
        return w;
    }

    // The game writes <hdd>/achievements_list.txt (tab-separated: id, gamerscore,
    // unlocked, unlock time, secret, name, description).
    void OpenAchievements()
    {
        std::ifstream in(s_hddDir / "achievements_list.txt");
        if (!in)
        {
            MessageBoxW(s_window, L"No achievements list yet: start the game once and it is written.", L"Fight Night Launcher",
                        MB_ICONINFORMATION);
            return;
        }
        struct Row { std::wstring name, desc, when; int points; bool unlocked; };
        std::vector<Row> rows;
        int got = 0, total = 0, pts = 0, totalPts = 0;
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty() || line[0] == '#') continue;
            std::vector<std::string> f;
            size_t a = 0;
            for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1)
                f.push_back(line.substr(a, b - a));
            f.push_back(line.substr(a));
            if (f.size() < 7) continue;
            Row r;
            r.points = std::atoi(f[1].c_str());
            r.unlocked = f[2] == "1";
            r.name = FromUtf8(f[5]);
            r.desc = FromUtf8(f[6]);
            if (!f[6].empty() && f[6].back() == '\r') r.desc.pop_back();
            unsigned long long t = std::strtoull(f[3].c_str(), nullptr, 10);
            if (r.unlocked && t)
            {
                // A FILETIME (100 ns since 1601) or a Unix time.
                FILETIME ft;
                ULARGE_INTEGER u;
                u.QuadPart = t > 100000000000ull ? t : t * 10000000ull + 116444736000000000ull;
                ft.dwLowDateTime = u.LowPart;
                ft.dwHighDateTime = u.HighPart;
                SYSTEMTIME st, local;
                FileTimeToSystemTime(&ft, &st);
                SystemTimeToTzSpecificLocalTime(nullptr, &st, &local);
                wchar_t d[64];
                std::swprintf(d, 64, L"%04d-%02d-%02d", local.wYear, local.wMonth, local.wDay);
                r.when = d;
            }
            else if (r.unlocked)
                r.when = L"yes";
            total++;
            totalPts += r.points;
            if (r.unlocked) { got++; pts += r.points; }
            rows.push_back(std::move(r));
        }
        std::stable_sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) { return x.unlocked > y.unlocked; });
        wchar_t title[128];
        std::swprintf(title, 128, L"Achievements: %d of %d, %d of %d G", got, total, pts, totalPts);
        HWND w = OpenTool(L"FightNightLauncherTool", title, 640, 420);
        HWND list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOSORTHEADER,
                                    S(8), S(8), S(624), S(404), w, nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(list, WM_SETFONT, WPARAM(s_font), TRUE);
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT);
        fnlook::Theme(list, L"DarkMode_Explorer");
        ListView_SetBkColor(list, fnlook::kField);
        ListView_SetTextBkColor(list, fnlook::kField);
        ListView_SetTextColor(list, fnlook::kText);
        const struct { const wchar_t* name; int width; } cols[] = {
            { L"Achievement", 170 }, { L"Description", 300 }, { L"G", 40 }, { L"Unlocked", 90 },
        };
        for (int i = 0; i < 4; i++)
        {
            LVCOLUMNW c{};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.pszText = const_cast<wchar_t*>(cols[i].name);
            c.cx = S(cols[i].width);
            ListView_InsertColumn(list, i, &c);
        }
        for (size_t i = 0; i < rows.size(); i++)
        {
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = int(i);
            item.pszText = rows[i].name.data();
            ListView_InsertItem(list, &item);
            ListView_SetItemText(list, int(i), 1, rows[i].desc.data());
            std::wstring p = std::to_wstring(rows[i].points);
            ListView_SetItemText(list, int(i), 2, p.data());
            ListView_SetItemText(list, int(i), 3, rows[i].when.data());
        }
        ShowWindow(w, SW_SHOW);
    }

    // Controller test: XInput pads (Xbox and compatible) and other game
    // controllers (DirectInput / WinMM: PlayStation pads and the like), live.
    typedef DWORD(WINAPI* XInputGetStateFn)(DWORD, XINPUT_STATE*);
    XInputGetStateFn s_xinput = nullptr;
    constexpr UINT_PTR kPadTimer = 1;
    constexpr int kPadText = 900;

    std::wstring PadReport()
    {
        std::wstring out;
        bool any = false;
        if (s_xinput)
            for (DWORD i = 0; i < 4; i++)
            {
                XINPUT_STATE st{};
                if (s_xinput(i, &st) != ERROR_SUCCESS) continue;
                any = true;
                const XINPUT_GAMEPAD& g = st.Gamepad;
                static const struct { WORD bit; const wchar_t* name; } buttons[] = {
                    { XINPUT_GAMEPAD_A, L"A" }, { XINPUT_GAMEPAD_B, L"B" }, { XINPUT_GAMEPAD_X, L"X" },
                    { XINPUT_GAMEPAD_Y, L"Y" }, { XINPUT_GAMEPAD_LEFT_SHOULDER, L"LB" },
                    { XINPUT_GAMEPAD_RIGHT_SHOULDER, L"RB" }, { XINPUT_GAMEPAD_BACK, L"Back" },
                    { XINPUT_GAMEPAD_START, L"Start" }, { XINPUT_GAMEPAD_LEFT_THUMB, L"L-stick" },
                    { XINPUT_GAMEPAD_RIGHT_THUMB, L"R-stick" }, { XINPUT_GAMEPAD_DPAD_UP, L"Up" },
                    { XINPUT_GAMEPAD_DPAD_DOWN, L"Down" }, { XINPUT_GAMEPAD_DPAD_LEFT, L"Left" },
                    { XINPUT_GAMEPAD_DPAD_RIGHT, L"Right" },
                };
                std::wstring pressed;
                for (auto& b : buttons)
                    if (g.wButtons & b.bit) pressed += std::wstring(pressed.empty() ? L"" : L" ") + b.name;
                wchar_t line[400];
                std::swprintf(line, 400,
                              L"Xbox controller %lu\r\n   Left stick %+5.2f %+5.2f    Right stick %+5.2f %+5.2f\r\n"
                              L"   Triggers  LT %3d%%  RT %3d%%\r\n   Buttons: %ls\r\n\r\n",
                              i + 1, g.sThumbLX / 32767.0, g.sThumbLY / 32767.0, g.sThumbRX / 32767.0,
                              g.sThumbRY / 32767.0, g.bLeftTrigger * 100 / 255, g.bRightTrigger * 100 / 255,
                              pressed.empty() ? L"-" : pressed.c_str());
                out += line;
            }
        // Other controllers (WinMM also lists XInput pads: skip ones with the XInput name).
        UINT n = joyGetNumDevs();
        for (UINT i = 0; i < n && i < 16; i++)
        {
            JOYINFOEX ji{ sizeof(ji) };
            ji.dwFlags = JOY_RETURNALL;
            if (joyGetPosEx(i, &ji) != JOYERR_NOERROR) continue;
            JOYCAPSW caps{};
            joyGetDevCapsW(i, &caps, sizeof(caps));
            std::wstring name = caps.szPname;
            if (name.find(L"XINPUT") != std::wstring::npos || name.find(L"Xbox") != std::wstring::npos) continue;
            any = true;
            std::wstring pressed;
            for (int b = 0; b < 32; b++)
                if (ji.dwButtons & (1u << b)) pressed += (pressed.empty() ? L"" : L" ") + std::to_wstring(b + 1);
            auto axis = [](DWORD v, UINT lo, UINT hi) { return hi > lo ? (int(v) - int(lo)) * 2.0 / (hi - lo) - 1.0 : 0.0; };
            wchar_t line[400];
            std::swprintf(line, 400,
                          L"%ls (game controller %u)\r\n   Axes X %+5.2f  Y %+5.2f  Z %+5.2f  R %+5.2f\r\n"
                          L"   Buttons: %ls\r\n\r\n",
                          name.empty() ? L"Controller" : name.c_str(), i + 1, axis(ji.dwXpos, caps.wXmin, caps.wXmax),
                          axis(ji.dwYpos, caps.wYmin, caps.wYmax), axis(ji.dwZpos, caps.wZmin, caps.wZmax),
                          axis(ji.dwRpos, caps.wRmin, caps.wRmax), pressed.empty() ? L"-" : pressed.c_str());
            out += line;
        }
        if (!any)
            out = L"No controller found. Connect one (USB or Bluetooth) - it shows up here within a second.";
        else
            out += L"The game reads PlayStation and other controllers through SDL, with the Xbox layout.";
        return out;
    }

    // Fighter Lab: a name and one of the ten places.
    void OpenLabSave(int corner)
    {
        using namespace fnc::ui;
        s_labCorner = corner;
        HWND w = OpenTool(L"FightNightLauncherTool", corner ? L"Save the opponent" : L"Save your fighter", 380, 126);
        s_parent = w;
        Make(L"STATIC", L"Name", SS_LEFT, 14, 17, 60, 18, 0);
        const std::string now = s_lab.corner[corner].name;
        HWND edit = Make(L"EDIT", now == "Normal" ? L"" : fnc::ui::Wide(now).c_str(), WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 80, 14, 284, 24, kLabName);
        SendMessageW(edit, EM_LIMITTEXT, 31, 0);
        Make(L"STATIC", L"Place", SS_LEFT, 14, 51, 60, 18, 0);
        HWND place = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 80, 48, 284, 300, kLabPlace);
        int first = 0;
        for (int i = wet::fighterlab::kSlots; i-- > 0;)
            if (s_lab.slot[i].name.empty())
                first = i;
        for (int i = 0; i < wet::fighterlab::kSlots; i++)
            SendMessageW(place, CB_ADDSTRING, 0,
                         LPARAM((std::to_wstring(i + 1) + L".  " + (s_lab.slot[i].name.empty() ? L"(empty)" : fnc::ui::Wide(s_lab.slot[i].name))).c_str()));
        SendMessageW(place, CB_SETCURSEL, WPARAM(first), 0);
        Make(L"BUTTON", L"Save", BS_DEFPUSHBUTTON | WS_TABSTOP, 160, 86, 98, 28, kLabOk);
        Make(L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, 266, 86, 98, 28, kLabCancel);
        ShowWindow(w, SW_SHOW);
        SetFocus(edit);
        SendMessageW(edit, EM_SETSEL, 0, -1);
    }
    void SaveFighter(HWND w)
    {
        wchar_t text[64] = {};
        GetDlgItemTextW(w, kLabName, text, 64);
        const int place = std::max(0, int(SendMessageW(GetDlgItem(w, kLabPlace), CB_GETCURSEL, 0, 0)));
        char name[200] = {};
        WideCharToMultiByte(CP_UTF8, 0, text, -1, name, int(sizeof name) - 1, nullptr, nullptr);
        std::string clean;
        for (const char* p = name; *p; p++)   // | parts the fields of fighterlab.ini
            clean += *p == '|' ? '/' : *p;
        auto fighter = fnc::ui::s_lab.corner[s_labCorner];
        fighter.name = Ini::Trim(clean).empty() ? "Fighter " + std::to_string(place + 1) : Ini::Trim(clean);
        fnc::ui::s_lab.slot[place] = fighter;
        fnc::ui::LabUse(s_labCorner, fighter);
        DestroyWindow(w);
    }

    LRESULT CALLBACK ToolProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_COMMAND:
            if (LOWORD(wp) == kLabOk || (LOWORD(wp) == IDOK && GetDlgItem(hwnd, kLabName)))
                SaveFighter(hwnd);
            else if (LOWORD(wp) == kLabCancel || LOWORD(wp) == IDCANCEL)
                DestroyWindow(hwnd);
            return 0;
        case WM_TIMER:
            if (wp == kPadTimer)
            {
                std::wstring text = PadReport();
                wchar_t old[2048] = {};
                GetDlgItemTextW(hwnd, kPadText, old, 2048);
                if (text != old)
                    SetDlgItemTextW(hwnd, kPadText, text.c_str());
            }
            return 0;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            return Colours(msg, wp, lp);
        case WM_DRAWITEM:
        {
            const auto& d = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            bool primary = d.CtlID == kKeysOk || d.CtlID == kLabOk;
            fnlook::DrawButton(d, primary, false, s_font, s_boldFont);
            return TRUE;
        }
        case WM_DESTROY:
            KillTimer(hwnd, kPadTimer);
            if (hwnd == s_toolWindow) s_toolWindow = nullptr;
            SetForegroundWindow(s_window);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void OpenPadTest()
    {
        if (!s_xinput)
            if (HMODULE x = LoadLibraryW(L"xinput1_4.dll"); x || (x = LoadLibraryW(L"xinput9_1_0.dll")))
                s_xinput = reinterpret_cast<XInputGetStateFn>(reinterpret_cast<void*>(GetProcAddress(x, "XInputGetState")));
        HWND w = OpenTool(L"FightNightLauncherTool", L"Controller test", 460, 300);
        HWND t = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT, S(12), S(10), S(436), S(280), w,
                                 reinterpret_cast<HMENU>(intptr_t(kPadText)), GetModuleHandleW(nullptr), nullptr);
        HFONT mono = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                                 FIXED_PITCH, L"Consolas");
        SendMessageW(t, WM_SETFONT, WPARAM(mono), TRUE);
        SetWindowTextW(t, PadReport().c_str());
        SetTimer(w, kPadTimer, 50, nullptr);
        ShowWindow(w, SW_SHOW);
    }

    void BuildControls()
    {
        const Ini& ini = s_ini;
        auto clampIni = [&](const char* key, int def, int lo, int hi) {
            return std::min(std::max(ini.Get(key, def), lo), hi);
        };
        auto on = [&](const char* key, int def) { return ini.Get(key, def) != 0; };
        auto power = [&](const char* key, int most) {   // 1, 2, 4, 8 ...: which one
            int v = ini.Get(key, 1), pick = 0;
            while (pick < most && (1 << pick) < v)
                pick++;
            return pick;
        };

        AddSection(L"General", L"Saved when you fight or close", L"Language, button prompts, saves and DLC.");
        {
            static const int kLanguageIds[] = { 0, 1, 3, 4, 5, 6 };
            int lang = ini.Get("language", 0), pick = 0;
            for (int i = 0; i < 6; i++)
                if (kLanguageIds[i] == lang)
                    pick = i;
            Combo(kLanguage, L"Language", { L"Automatic (Windows)", L"English", L"Deutsch", L"Français", L"Español", L"Italiano" }, pick, L"Text and speech.");
        }
        Combo(kPrompts, L"Button prompts", { L"Automatic", L"Xbox", L"PlayStation", L"Keyboard / mouse" }, clampIni("button_prompts", 0, 0, 3),
              L"Automatic: keyboard and mouse with no controller connected, PlayStation symbols with a PlayStation controller, Xbox otherwise.");
        Check(kShowFps, L"FPS counter", on("show_fps", 0), L"Shows the frame rate at the top left while you play.");
        Check(kSkipIntro, L"Skip intro movies", on("skip_intro", 1), L"Straight to the title screen at startup (no logo and legal movies).");
        Check(kPopups, L"Achievement pop-ups", on("achievement_popups", 1), L"Shows a pop-up when you unlock an achievement.");
        Check(kSaveBackups, L"Back up saves at start", on("save_backups", 1),
              L"Each start copies the saves and achievements to save-backups, next to the saves; the last 10 are kept.");
        Button(kSaves, L"Saves", L"Manage", L"Open the saves folder, back your saves up, or import them from a backup, Xenia or another PC.");
        Button(kAddDlc, L"DLC and Title Update", L"Add", L"Adds your own Fight Night Champion DLC packages, or Title Update #2 (Bare Knuckle mode).");
        Button(kClearShaders, L"Clean up", L"Choose", L"Free up disk space, or clear the shader cache.");

        AddSection(L"Display", L"Saved when you fight or close", L"Monitor, window, resolution and V-Sync.");
        FillMonitors(AddRow(Kind::List, kMonitor, L"Monitor", L"The screen the game opens on."), ini.GetString("monitor", ""));
        Check(kFullscreen, L"Fullscreen", on("fullscreen", 0), L"Fills the screen. F11 does the same in the game.");
        Combo(kResolution, L"Resolution", { L"720p (original)", L"1440p", L"2160p (4K)" }, clampIni("resolution_scale", 1, 1, 3) - 1,
              L"The game renders at this resolution.");
        Check(kVsync, L"V-Sync", on("vsync", 0), L"No tearing. Turn off for G-Sync / FreeSync.");

        AddSection(L"Graphics", L"What the picture looks like", L"Anti-aliasing, scaling and the look of the picture.");
        Combo(kAntialiasing, L"Anti-aliasing", { L"Off", L"FXAA", L"FXAA (extreme)", L"SMAA (sharper)" }, clampIni("antialiasing", 0, 0, 3),
              L"Smooths jagged edges. SMAA keeps the picture sharpest.");
        Combo(kFilter, L"Scaling", { L"Bilinear", L"AMD CAS (sharpen)", L"AMD FSR (upscale)", L"NVIDIA NIS (upscale)" }, clampIni("filter", 0, 0, 3),
              L"How the picture is scaled to the window or screen.");
        Slider(kSharpness, L"NIS sharpness", 0, 100, clampIni("sharpness", 50, 0, 100), L"%", L"How much NVIDIA NIS sharpens the picture. Only used with that scaling.");
        Check(kAniso, L"16x texture filtering", on("anisotropic_filtering", 1), L"Sharper floors and walls seen at an angle; costs very little.");
        Slider(kBrightness, L"Brightness", -50, 50, clampIni("brightness", 0, -50, 50), L"", L"0 is the game's own.");
        Slider(kContrast, L"Contrast", 50, 150, clampIni("contrast", 100, 50, 150), L"%", L"100% is the game's own.");
        Slider(kGamma, L"Gamma", 50, 200, clampIni("gamma", 100, 50, 200), L"%", L"100% is the game's own.");
        Slider(kSaturation, L"Colour", 0, 200, clampIni("saturation", 100, 0, 200), L"%", L"100% is the game's own. 0% is black and white.");

        AddSection(L"Performance", L"Saved when you fight or close", L"Frame rate and shader loading.");
        int fps = ini.Get("fps", 30), fpsIndex = -1;
        for (size_t i = 0; i < s_fpsValues.size(); i++)
            if (s_fpsValues[i] == fps)
                fpsIndex = int(i);
        HWND fpsCombo = Combo(kFps, L"Frame rate",
                              { L"30 (original)", L"40 (handheld)", L"60", L"120", L"144", L"165", L"240", L"360", L"Match monitor" }, 0,
                              L"The game's own speed is 30 FPS; higher rates keep game time correct.");
        if (fpsIndex < 0)
        {
            // A custom rate from fightnight.ini: keep it as its own choice.
            std::wstring text = std::to_wstring(fps) + L" (custom)";
            SendMessageW(fpsCombo, CB_ADDSTRING, 0, LPARAM(text.c_str()));
            s_fpsValues.push_back(fps);
            fpsIndex = int(s_fpsValues.size()) - 1;
        }
        SendMessageW(fpsCombo, CB_SETCURSEL, WPARAM(fpsIndex), 0);
        Check(kVideoMode, L"Videos at 30 FPS", on("video_mode", 1), L"Avoids flicker in the game's videos.");
        Check(kAsyncShaders, L"Don't wait for shaders", on("async_shaders", 1),
              L"Less stutter the first time something is drawn; an object may appear a moment late instead.");
        Check(kShaderCache, L"Shader cache", on("shader_cache", 1), L"Keeps shaders between runs: less stutter after the first time.");
        Check(kShaderPreload, L"Build shaders first", on("shader_preload", 0), L"Builds all cached shaders before the game starts. Slower to start, smoother to play.");
        Check(kRov, L"ROV render path", on("rov", 0), L"Emulates the console's video memory without render target copies. Can be faster or slower: compare FPS.");

        AddSection(L"Controls", L"Saved when you fight or close", L"Controller, mouse and keyboard.");
        Check(kVibration, L"Vibration", on("vibration", 1), L"Controller rumble.");
        Check(kMouseAim, L"Mouse aim", on("mouse_aim", 1), L"The mouse is the right stick: punches and menus.");
        Slider(kSensitivity, L"Mouse sensitivity", 1, 200, clampIni("mouse_sensitivity", 50, 1, 200), L"", L"How far the stick moves when the mouse does.");
        Check(kInvertY, L"Invert mouse Y", on("mouse_invert_y", 0), L"Moving the mouse up pushes the stick down.");
        Button(kKeyboard, L"Keyboard and mouse bindings", L"Change", L"Which key or mouse button does what.");
        Button(kPadTest, L"Controller test", L"Open", L"Shows what the game sees from your controllers.");

        AddSection(L"Cheats", L"Also in the game: F1", L"Health, stamina, gore and the round clock.");
        Check(kCheatStamina, L"Infinite stamina", on("cheat_infinite_stamina", 0), L"Your fighter's stamina stays full.");
        Check(kCheatHealth, L"Infinite health", on("cheat_infinite_health", 0), L"Your fighter's health stays full: you can't be knocked out.");
        Check(kCheatSuperPunch, L"Super punch (4x damage)", on("cheat_super_punch", 0), L"Every punch you land does 4x damage.");
        Check(kCheatKo, L"One-hit KO", on("cheat_one_hit_ko", 0), L"The opponent goes down to the first punch that lands.");
        Check(kCheatWeak, L"Weak opponent", on("cheat_weak_opponent", 0), L"The opponent's stamina stays low: slower, weaker punches.");
        Check(kCheatNoRecovery, L"Opponent gets no health back", on("cheat_no_opponent_recovery", 0), L"The opponent gets no health back, not even between rounds.");
        Combo(kGore, L"Gore", { L"Normal", L"Bloody (2x)", L"Brutal (4x)", L"Savage (8x)", L"Massacre (16x)" }, s_gore = power("gore", 4),
              L"Extreme content. How much every punch cuts, and how much blood there is.");
        Check(kNoStoppage, L"No blood stoppages", on("no_blood_stoppage", 0), L"The referee never stops the fight because of cuts and blood. Knockouts still end it.");
        Combo(kClockSpeed, L"Round clock", { L"Normal", L"2x faster", L"4x faster", L"8x faster", L"16x faster" }, power("cheat_clock_speed", 4),
              L"How fast the round clock runs. A 3-minute round takes about 2 minutes normally, 30 seconds at 4x, 15 at 8x, 8 at 16x.");

        AddSection(L"Fighter Lab", L"Also in the game: F1", L"Bodies and stats past the game's limits, for both corners.", true);
        AddRow(Kind::Lab, 0, L"Fighter", L"Ready-made fighters, then your own. Normal is the fighter as the game has it. Change anything below afterwards.", fnc::ui::kLabFighter);
        AddRow(Kind::Lab, 0, L"Save", L"Keeps this fighter under a name of your own. There are ten places.", fnc::ui::kLabSave);
        for (int i = 0; i < wet::fighterlab::kCount; i++)
        {
            const auto& info = wet::fighterlab::kInfo[i];
            AddRow(Kind::Lab, 0, Wide(info.label).c_str(), info.help ? Wide(info.help).c_str() : L"100% is the fighter's own.", i);
        }
        fnc::ui::s_labSave = OpenLabSave;

        AddSection(L"Help", L"", L"Updates, bug reports and your achievements.");
        Button(kCheckUpdates, L"Updates", L"Check", L"Looks for a new release on GitHub.");
        Button(kReportBug, L"Report a bug", L"Open", L"Gathers the logs and opens the bug report page.");
        Button(kAchievements, L"Achievements", L"Show", L"What you have unlocked so far.");

        fnc::ui::Make(s_window, Kind::Help, kHelp, L"", 390, 537, 480, 46);
        fnc::ui::Make(s_window, Kind::Foot, kReset, L"Reset to defaults", 390, 588, 170, 30,
                      L"Every option back to its default, cheats included. Key bindings, monitor, fullscreen, resolution, anti-aliasing, scaling and Fighter Lab stay.");
        fnc::ui::Make(s_window, Kind::Foot, kHandheld, L"Handheld preset", 566, 588, 160, 30,
                      L"For handheld PCs (Ryzen Z1 Extreme and similar): 720p upscaled with AMD FSR, FXAA, 40 FPS, V-Sync on, shaders built before play.");
        fnc::ui::Make(s_window, Kind::Play, kPlay, L"FIGHT NOW", 962, 536, 262, 76, L"Saves your settings and starts Fight Night Champion.");
        fnc::ui::Make(s_window, Kind::Prompts, kFooter, L"", 40, 620, 1200, 52);
        fnc::ui::Make(s_window, Kind::Note, kStatus, L"", 60, 680, 560, 28);
        fnc::ui::Make(s_window, Kind::Note, kUpdateText, L"", 630, 680, 588, 28, L"", 1);
        fnc::ui::Show(s_window, 0);
        UpdateStatus();
    }

    // Turning gore on: the warning first, as in the F1 menu.
    void GoreChosen()
    {
        static bool asking = false;
        const int now = Selected(kGore);
        if (asking)
            return;
        if (s_gore == 0 && now > 0)
        {
            asking = true;
            const bool yes = MessageBoxW(s_window,
                                         L"Gore mode shows graphic blood and injuries, far beyond the original game. It isn't suitable for children, "
                                         L"and some players may find it upsetting.\n\nYou can turn it off again at any time.\n\nTurn on gore?",
                                         L"Extreme content warning", MB_YESNO | MB_ICONWARNING) == IDYES;
            asking = false;
            if (!yes)
            {
                SendMessageW(Item(kGore), CB_SETCURSEL, 0, 0);
                return;
            }
        }
        s_gore = Selected(kGore);
    }

    // As the F1 menu's (options.cpp, ResetDefaults).
    void ResetDefaults()
    {
        if (MessageBoxW(s_window,
                        L"Put every option back to its default, cheats included?\n\nKey bindings, monitor, fullscreen, resolution, anti-aliasing, "
                        L"scaling and Fighter Lab stay as they are.",
                        L"Fight Night Launcher", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        for (auto [id, value] : std::initializer_list<std::pair<int, int>>{
                 { kLanguage, 0 }, { kPrompts, 0 }, { kShowFps, 0 }, { kSkipIntro, 1 }, { kPopups, 1 }, { kSaveBackups, 1 }, { kVsync, 0 }, { kAniso, 1 },
                 { kFps, 0 }, { kVideoMode, 1 }, { kAsyncShaders, 1 }, { kShaderCache, 1 }, { kShaderPreload, 0 }, { kRov, 0 }, { kVibration, 1 },
                 { kMouseAim, 1 }, { kInvertY, 0 }, { kCheatStamina, 0 }, { kCheatHealth, 0 }, { kCheatSuperPunch, 0 }, { kCheatKo, 0 }, { kCheatWeak, 0 },
                 { kCheatNoRecovery, 0 }, { kGore, 0 }, { kNoStoppage, 0 }, { kClockSpeed, 0 } })
            SendMessageW(Item(id), CB_SETCURSEL, WPARAM(value), 0);
        for (auto [id, value] : std::initializer_list<std::pair<int, int>>{
                 { kSharpness, 50 }, { kBrightness, 0 }, { kContrast, 100 }, { kGamma, 100 }, { kSaturation, 100 }, { kSensitivity, 50 } })
            SendMessageW(Item(id), TBM_SETPOS, TRUE, value);
        s_gore = 0;
        SaveSettings();
        SetWindowTextW(Item(kUpdateText), L"Every option is back to its default.");
    }

    // The footer's prompts: what is connected, or the set chosen in General.
    bool s_padOn = false, s_padPlayStation = false;
    void UpdatePrompts()
    {
        const int chosen = Selected(kPrompts);
        fnc::ui::s_padKind = chosen == 1 ? 0 : chosen == 2 ? 1 : chosen == 3 || !s_padOn ? 2 : s_padPlayStation ? 1 : 0;
        InvalidateRect(Item(kFooter), nullptr, FALSE);
    }

    // The controller (pad.h): what this window does with the buttons.
    void StartPad()
    {
        launcher_pad::Host pad;
        pad.window = s_window;
        pad.testText = kPadText;
        pad.tabEnter = VK_RIGHT;
        pad.lit = [] { return fnc::ui::s_lit; };
        pad.tab = [] { return Item(kTabFirst + fnc::ui::s_section); };
        pad.section = [](int by) {
            const int count = int(fnc::ui::s_sections.size());
            fnc::ui::Show(s_window, (fnc::ui::s_section + by + count) % count);
            SetFocus(Item(kTabFirst + fnc::ui::s_section));
        };
        pad.play = [] {
            if (IsWindowEnabled(Item(kPlay)))
                PostMessageW(s_window, WM_COMMAND, kPlay, 0);
        };
        pad.changed = [](bool connected, bool playstation) {
            s_padOn = connected, s_padPlayStation = playstation;
            UpdatePrompts();
        };
        launcher_pad::Start(std::move(pad));
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_COMMAND:
            if (LOWORD(wp) >= kTabFirst && LOWORD(wp) < kTabFirst + int(fnc::ui::s_sections.size()))
            {
                fnc::ui::Show(hwnd, LOWORD(wp) - kTabFirst);
                return 0;
            }
            switch (LOWORD(wp))
            {
            case kPlay: Play(); return 0;
            case kPrompts: UpdatePrompts(); return 0;
            case kGore: PostMessageW(hwnd, kGoreAsk, 0, 0); return 0;   // once the click is over
            case kReset: ResetDefaults(); UpdatePrompts(); return 0;
            case kHandheld:
                // Handheld PCs (Ryzen Z1 Extreme class): 720p + FSR, FXAA, 40 FPS, shaders built first.
                SendMessageW(Item(kResolution), CB_SETCURSEL, 0, 0);
                SendMessageW(Item(kFilter), CB_SETCURSEL, 2, 0);
                SendMessageW(Item(kAntialiasing), CB_SETCURSEL, 1, 0);
                for (size_t i = 0; i < s_fpsValues.size(); i++)
                    if (s_fpsValues[i] == 40)
                        SendMessageW(Item(kFps), CB_SETCURSEL, WPARAM(i), 0);
                SendMessageW(Item(kAsyncShaders), BM_SETCHECK, BST_CHECKED, 0);
                SendMessageW(Item(kShaderPreload), BM_SETCHECK, BST_CHECKED, 0);
                SendMessageW(Item(kShaderCache), BM_SETCHECK, BST_CHECKED, 0);
                SendMessageW(Item(kVsync), BM_SETCHECK, BST_CHECKED, 0);   // even frame pacing on 120 Hz screens
                SaveSettings();
                MessageBoxW(s_window, L"Handheld settings applied: 720p upscaled with AMD FSR, FXAA, 40 FPS, V-Sync on "
                            L"(even frame pacing on 120 Hz screens), shaders built before play.",
                            L"Handheld preset", MB_OK | MB_ICONINFORMATION);
                return 0;
            case kSaves:
                switch (ButtonMenu(kSaves, { { kMenuOpenSaves, L"Open the saves folder" },
                                             { 0, nullptr },
                                             { kMenuBackup, L"Back up saves and achievements..." },
                                             { kMenuImportZip, L"Import saves from a backup (.zip)..." },
                                             { kMenuImportFolder, L"Import saves from a folder (Xenia, another PC)..." } }))
                {
                case kMenuOpenSaves: OpenSaves(); break;
                case kMenuBackup: BackupSaves(); break;
                case kMenuImportZip: ImportSaves(true); break;
                case kMenuImportFolder: ImportSaves(false); break;
                }
                return 0;
            case kClearShaders:
                switch (ButtonMenu(kClearShaders, { { kMenuFreeSpace, L"Free up disk space..." },
                                                    { kMenuClearShaders, L"Clear the shader cache..." } }))
                {
                case kMenuFreeSpace: FreeSpace(); break;
                case kMenuClearShaders: ClearShaders(); break;
                }
                return 0;
            case kKeyboard: OpenKeys(); return 0;
            case kCheckUpdates: CheckForUpdates(); return 0;
            case kReportBug: ReportBug(); return 0;
            case kPadTest: OpenPadTest(); return 0;
            case kAchievements: OpenAchievements(); return 0;
            case kAddDlc: AddDlc(); UpdateStatus(); return 0;
            case IDCANCEL: SendMessageW(hwnd, WM_CLOSE, 0, 0); return 0;
            }
            break;
        case WM_ACTIVATE:
        {
            // Back from another window: to the row it was on.
            static HWND last = nullptr;
            if (LOWORD(wp) == WA_INACTIVE)
            {
                if (HWND now = GetFocus(); now && IsChild(hwnd, now))
                    last = now;
            }
            else if (last && IsWindowVisible(last))
            {
                SetFocus(last);
                return 0;
            }
            break;
        }
        case WM_MOUSEWHEEL:
            fnc::ui::Scroll(hwnd, GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -2 : 2);
            return 0;
        case WM_MEASUREITEM:
        case WM_DRAWITEM:
            if (fnc::ui::MenuMessage(msg, lp))
                return TRUE;
            break;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            if (fnc::ui::s_wall)
                BitBlt(dc, 0, 0, fnc::ui::s_wall->w, fnc::ui::s_wall->h, fnc::ui::s_wall->dc, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case kGoreAsk: GoreChosen(); return 0;
        case kUpdateResult:
        {
            std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lp));
            SetWindowTextW(Item(kUpdateText), text->c_str());
            EnableWindow(Item(kCheckUpdates), TRUE);
            if (s_updateAvailable)
            {
                fnc::ui::Data(Item(kCheckUpdates))->button = L"Update now";
                InvalidateRect(Item(kCheckUpdates), nullptr, FALSE);
            }
            return 0;
        }
        case WM_CLOSE:
            SaveSettings();   // keep changes even without playing
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    s_dir = fs::path(self).parent_path();
    s_iniPath = s_dir / "fightnight.ini";
    s_gameDir = FindGame();
    // The folder the game built with this launcher keeps its saves and DLC in (main.cpp).
#if WET_FNC_TU2
    const char* hdd = "hdd_tu2";
#else
    const char* hdd = "hdd";
#endif
    s_hddDir = s_gameDir.empty() ? s_dir / "game" / hdd : s_gameDir.parent_path() / hdd;
    // First start (no fightnight.ini yet): resolution and anti-aliasing to suit the
    // graphics card, rather than the same for every PC.
    std::wstring firstStartNote;
    if (!fs::exists(s_iniPath))
    {
        wet::gpu_info::Info gpu = wet::gpu_info::Query();
        wet::gpu_info::Recommended r = wet::gpu_info::Recommend(gpu);
        s_ini.Set("resolution_scale", r.scale);
        s_ini.Set("antialiasing", r.aa);
        s_ini.Set("filter", r.filter);
        if (gpu.found)
            firstStartNote = L"Settings picked for " + Wide(gpu.name) + L" (" + Wide(r.tier) +
                             L"); change them here any time.";
    }
    s_ini.Load(s_iniPath);
    fnc::ui::s_lab.Load(s_dir / "fighterlab.ini");

    HDC screen = GetDC(nullptr);
    s_scale = GetDeviceCaps(screen, LOGPIXELSY) / 96.0;
    ReleaseDC(nullptr, screen);
    NONCLIENTMETRICSW ncm{ sizeof(ncm) };
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    s_font = CreateFontIndirectW(&ncm.lfMessageFont);
    s_boldFont = fnlook::HeadingFont(S(16));

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = fnlook::BgBrush();
    wc.lpszClassName = L"FightNightLauncher";
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    WNDCLASSEXW kc = wc;
    kc.lpfnWndProc = KeysProc;
    kc.lpszClassName = L"FightNightLauncherKeys";
    RegisterClassExW(&kc);
    WNDCLASSEXW tc = wc;
    tc.lpfnWndProc = ToolProc;
    tc.lpszClassName = L"FightNightLauncherTool";
    RegisterClassExW(&tc);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    fnc::ui::Register(instance);
    LoadPictures();
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    {
        // 1280 x 720 at 100%, with Windows' scaling; smaller where that doesn't fit.
        RECT work{}, frame{ 0, 0, 0, 0 };
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        AdjustWindowRect(&frame, style, FALSE);
        int w = (work.right - work.left) - (frame.right - frame.left), h = (work.bottom - work.top) - (frame.bottom - frame.top);
        double scale = s_scale;
        wchar_t test[64] = {};   // LAUNCHER_TEST_SCREEN=1280x672@150: as if this were the screen
        int tw = 0, th = 0, percent = 0;
        if (GetEnvironmentVariableW(L"LAUNCHER_TEST_SCREEN", test, 64) && std::swscanf(test, L"%dx%d@%d", &tw, &th, &percent) == 3 && percent > 0)
            w = tw, h = th, scale = percent / 100.0;
        fnc::ui::s_k = float(std::min({ scale, h / 720.0, w / 1280.0 }));
    }
    fnc::ui::PaintPage();
    RECT rc{ 0, 0, fnc::ui::K(1280), fnc::ui::K(720) };
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    std::wstring title = L"Fight Night Champion Recompiled " + std::wstring(WET_VERSION, WET_VERSION + std::strlen(WET_VERSION));
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    s_window = CreateWindowExW(0, wc.lpszClassName, title.c_str(), style, std::max<int>(work.left, (work.left + work.right - w) / 2),
                               std::max<int>(work.top, (work.top + work.bottom - h) / 2), w, h, nullptr, nullptr, instance, nullptr);
    fnlook::DarkTitleBar(s_window);
    BuildControls();
    UpdatePrompts();
    if (!firstStartNote.empty())
        SetWindowTextW(Item(kUpdateText), firstStartNote.c_str());
    ShowWindow(s_window, show);
    SetFocus(Item(kPlay));

    // --snapshot <file.png> [section] [row] [pad]: a picture of the window, then exit (to check the look).
    int argc = 0;
    if (wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc))
    {
        for (int i = 1; i + 1 < argc; i++)
            if (!wcscmp(argv[i], L"--snapshot"))
            {
                auto arg = [&](int n, int def) { return i + n < argc ? _wtoi(argv[i + n]) : def; };
                fnc::ui::Show(s_window, arg(2, 0));
                fnc::ui::s_padKind = arg(4, 2);
                if (const int row = arg(3, -1); row >= 0)
                    fnc::ui::FocusRow(s_window, row);
                else if (row == -2)
                    SetFocus(Item(kTabFirst + fnc::ui::s_section));
                return fnc::ui::Snapshot(s_window, argv[i + 1]) ? 0 : 1;
            }
        LocalFree(argv);
    }

    StartPad();
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        if (!(s_keysWindow && IsDialogMessageW(s_keysWindow, &msg)) && !(s_toolWindow && IsDialogMessageW(s_toolWindow, &msg)) &&
            !IsDialogMessageW(s_window, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    launcher_pad::Stop();
    return 0;
}
