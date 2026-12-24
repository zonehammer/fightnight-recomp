// The player's own Title Update and DLC files, for Setup and the launcher: telling
// them apart, and unpacking DLC to where the game looks for it.
//
// DLC goes in <hdd>\content\45410915\00000002, one folder per package (named as the
// package file), with its name for the game's menus beside it (<folder>.name, UTF-16).
// The game lists that folder when it starts. <hdd> is game\hdd, or game\hdd_tu2 for
// the Title Update build (main.cpp). A title update is taken apart by
// tools\title_update.py and built into the game.
#pragma once
#include "stfs.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace wet::extras
{
    namespace fs = std::filesystem;

    enum class Kind { Unusable, TitleUpdate, Dlc };

    struct File
    {
        fs::path path;
        Kind kind = Kind::Unusable;
        std::wstring name;   // for people: the package's own name, else the file's
        std::wstring why;    // why it's unusable
    };

    inline std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

    inline File Identify(const fs::path& path)
    {
        File f;
        f.path = path;
        f.name = path.filename().wstring();
        char head[4] = {};
        std::ifstream(path, std::ios::binary).read(head, 4);
        if (!std::memcmp(head, "PK\3\4", 4))
        {
            f.kind = Kind::TitleUpdate;   // a zip can only be that; title_update.py looks inside
            return f;
        }
        wet::stfs::Reader package(path);
        const auto& info = package.Info();
        char text[96];
        if (!package.Ok())
            f.why = Wide(info.error);
        else if (info.titleId != 0x45410915)
        {
            std::snprintf(text, sizeof text, "it's for another game (title ID %08X)", info.titleId);
            f.why = Wide(text);
        }
        else if (info.contentType == 0x000B0000)
        {
            f.kind = Kind::TitleUpdate;
            f.name = L"Title Update";
        }
        else if (info.contentType == 0x00000002)
        {
            f.kind = Kind::Dlc;
            if (!info.displayName.empty())
                f.name.assign(info.displayName.begin(), info.displayName.end());
        }
        else
        {
            std::snprintf(text, sizeof text, "it isn't DLC or a title update (content type %08X)", info.contentType);
            f.why = Wide(text);
        }
        return f;
    }

    inline fs::path DlcFolder(const fs::path& hdd) { return hdd / L"content" / L"45410915" / L"00000002"; }

    // Unpacks a DLC package. False with f.why set if it can't.
    inline bool AddDlc(File& f, const fs::path& hdd)
    {
        std::error_code ec;
        const fs::path to = DlcFolder(hdd) / f.path.filename();
        wet::stfs::Reader package(f.path);
        fs::remove_all(to, ec);
        if (!package.Ok() || !package.ExtractTo(to))
        {
            f.why = Wide(package.Info().error);
            fs::remove_all(to, ec);
            return false;
        }
        std::ofstream name(DlcFolder(hdd) / (f.path.filename().wstring() + L".name"), std::ios::binary);
        for (char16_t c : package.Info().displayName)
            name.put(char(c & 0xFF)).put(char(c >> 8));
        return true;
    }
}
