// Fighter Lab's sliders, ready-made fighters and file format, shared by the game
// (fnc_fighterlab.cpp), the F1 menu and the launcher. Plain data.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace wet::fighterlab
{
    enum Value
    {
        // Body, 1.0 = the fighter's own.
        Size, Head, Neck, Torso, Arms, ArmLength, Hands, Legs, LegLength, Feet, kBodyCount,
        // Stats, 1.0 = the fighter's own.
        Power = kBodyCount, Toughness, Stamina, Recovery,
        kCount
    };

    struct Build
    {
        std::string name;
        float v[kCount];
        Build() { for (float& x : v) x = 1.0f; }
    };

    constexpr int kSlots = 10;      // places for fighters of your own

    struct Info { const char *key, *label, *help; float lo, hi; };
    inline const Info kInfo[kCount] = {
        { "size", "Overall size", "The whole fighter, from tiny to giant.", 0.3f, 3.0f },
        { "head", "Head", "Bobblehead, or a pinhead.", 0.2f, 4.0f },
        { "neck", "Neck length", nullptr, 0.2f, 5.0f },
        { "torso", "Torso", "Chest, back and stomach.", 0.3f, 3.0f },
        { "arms", "Arm thickness", nullptr, 0.2f, 4.0f },
        { "arm_length", "Arm length", nullptr, 0.3f, 3.0f },
        { "hands", "Gloves", "The size of the hands and gloves.", 0.2f, 5.0f },
        { "legs", "Leg thickness", nullptr, 0.2f, 4.0f },
        { "leg_length", "Leg length", nullptr, 0.4f, 2.5f },
        { "feet", "Feet", nullptr, 0.2f, 4.0f },
        { "power", "Power", "How much damage this fighter's punches do.", 0.0f, 20.0f },
        { "toughness", "Toughness", "How well this fighter takes punches: at 200% they do half the damage.", 0.1f, 20.0f },
        { "stamina", "Stamina", "At 200% punching and moving tire this fighter half as much.", 0.1f, 20.0f },
        { "recovery", "Recovery", "How fast health and stamina come back.", 0.0f, 10.0f },
    };
    inline float Valid(int value, float x)
    {
        return std::isfinite(x) ? std::clamp(x, kInfo[value].lo, kInfo[value].hi) : 1.0f;
    }

    inline void ReadValues(const std::string& text, Build& build)
    {
        size_t at = 0;
        while (at < text.size())
        {
            size_t end = std::min(text.find(' ', at), text.size());
            std::string item = text.substr(at, end - at);
            at = end + 1;
            size_t eq = item.find('=');
            if (eq == std::string::npos)
                continue;
            for (int i = 0; i < kCount; i++)
                if (item.compare(0, eq, kInfo[i].key) == 0)
                    build.v[i] = Valid(i, float(std::atof(item.c_str() + eq + 1)));
        }
    }

    inline std::vector<Build> MakePresets()
    {
        std::vector<Build> all;
        auto add = [&](const char* name, std::initializer_list<std::pair<int, float>> set) {
            Build b;
            b.name = name;
            for (auto& [i, x] : set)
                b.v[i] = x;
            all.push_back(b);
        };
        add("Normal", {});
        add("Bobblehead", { { Head, 2.5f }, { Neck, 1.3f } });
        add("Gorilla", { { Torso, 1.4f }, { Arms, 1.9f }, { ArmLength, 1.35f }, { Hands, 1.8f }, { Legs, 1.1f },
                         { LegLength, 0.8f }, { Head, 0.9f }, { Power, 3.0f }, { Toughness, 2.0f }, { Stamina, 0.6f } });
        add("Giant", { { Size, 1.6f }, { Power, 4.0f }, { Toughness, 4.0f }, { Stamina, 0.7f } });
        add("Pocket rocket", { { Size, 0.6f }, { Hands, 1.6f }, { Power, 1.5f }, { Toughness, 0.7f }, { Stamina, 4.0f },
                               { Recovery, 2.0f } });
        add("Stickman", { { Head, 1.5f }, { Torso, 0.55f }, { Arms, 0.4f }, { ArmLength, 1.3f }, { Hands, 1.3f },
                          { Legs, 0.4f }, { LegLength, 1.2f } });
        add("Giraffe", { { Neck, 4.0f }, { LegLength, 1.5f }, { Head, 0.9f } });
        add("Boulder fists", { { Hands, 3.5f }, { Power, 6.0f }, { Stamina, 0.5f } });
        add("Glass cannon", { { Arms, 1.5f }, { Hands, 1.7f }, { Legs, 0.7f }, { Power, 10.0f }, { Toughness, 0.2f } });
        add("The Wall", { { Torso, 1.7f }, { Neck, 0.4f }, { Arms, 1.4f }, { Legs, 1.6f }, { LegLength, 0.85f },
                          { Power, 0.8f }, { Toughness, 10.0f } });
        return all;
    }

    // How far one press moves a slider, in percent: small near the fighter's own size, larger in the
    // thousands, and always on to a round number.
    inline int Step(int value, int percent, int by)
    {
        const int hi = int(std::lround(kInfo[value].hi * 100)), lo = int(std::lround(kInfo[value].lo * 100));
        const int step = percent + (by < 0 ? -1 : 0) < 300 ? 5 : percent + (by < 0 ? -1 : 0) < 1000 ? 25 : 100;
        const int next = by > 0 ? (percent / step + 1) * step : (percent + step - 1) / step * step - step;
        return std::clamp(next, lo, hi);
    }

    // Everything in fighterlab.ini: the two corners as they are, and the saved fighters.
    struct File
    {
        Build corner[2], slot[kSlots];

        // One line a build: <where>|<name>|size=1.00 head=2.50 ...
        void Load(const std::filesystem::path& path)
        {
            std::ifstream f(path);
            std::string line;
            while (std::getline(f, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
                if (b == std::string::npos || line[0] == '#')
                    continue;
                Build build;
                build.name = line.substr(a + 1, b - a - 1);
                ReadValues(line.substr(b + 1), build);
                int n = 0;
                if (std::sscanf(line.c_str(), "corner%d", &n) == 1 && n >= 1 && n <= 2)
                    corner[n - 1] = build;
                else if (std::sscanf(line.c_str(), "slot%d", &n) == 1 && n >= 1 && n <= kSlots)
                    slot[n - 1] = build;
            }
        }

        bool Save(const std::filesystem::path& path) const
        {
            std::ofstream f(path);
            if (!f)
                return false;
            f << "# Fighter Lab (F1 > Fighter Lab, or the launcher). 1.00 = the fighter's own.\n";
            auto line = [&](const std::string& where, const Build& build) {
                f << where << "|" << build.name << "|";
                for (int i = 0; i < kCount; i++)
                {
                    char t[48];
                    std::snprintf(t, sizeof t, "%s%s=%.2f", i ? " " : "", kInfo[i].key, build.v[i]);
                    f << t;
                }
                f << "\n";
            };
            for (int c = 0; c < 2; c++)
                line("corner" + std::to_string(c + 1), corner[c]);
            for (int i = 0; i < kSlots; i++)
                if (!slot[i].name.empty())
                    line("slot" + std::to_string(i + 1), slot[i]);
            return bool(f);
        }
    };
}
