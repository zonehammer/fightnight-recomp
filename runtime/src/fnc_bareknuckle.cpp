// Unlocking installed DLC, Bare Knuckle mode among it (Title Update build only).
//
// The game's database has a table of licences (dlc_license_map): which licence
// unlocks which boxer, venue, accessory or feature. A row's Unlocked is only set by
// sub_82D6BD70(licence), for the offers the Xbox Live store's list says were bought
// (sub_82D405B0). That store is gone, so the Fight Night Legends Pack loaded, but its
// boxers and Bare Knuckle mode (feature 2, licence 0x20000000) stayed locked.
//
// Each package names its own licences in dlc/dimecontentinfo.xml: uniquePulcId
// 20000000 is licence 0x20000000. (The table's file holds them 0x80000000 higher: the
// field's range starts at -2147483648, and the database takes that off.) The ones of the packages in the player's own
// content folder are unlocked the way the store's list did it, after that list is
// gone through and again when a feature is asked for and found locked (the database
// is loaded again with the DLC). Consumables (0x11......: experience points) are
// left to the game, which hands them out itself.
//
// The menus offer the mode when sub_82DAC548(this, 0) says so: DLC is mounted, and
// sub_82D66AB0(2) finds an unlocked row for the feature. The answers go to
// fightnight.log ("DLC unlock", "Bare Knuckle").
#include "game.h"
#include "log.h"
#include "ppc_context.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#if GAME_FNC && GAME_FNC_TU2
extern "C" void __imp__sub_82DAC548(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82D66AB0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82D6BD70(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82D405B0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82DF32A8(PPCContext& ctx, uint8_t* base);

namespace wet { std::vector<std::filesystem::path> InstalledContent(uint32_t type); }

namespace
{
    // The licences of every installed package.
    const std::vector<uint32_t>& Licences()
    {
        static const std::vector<uint32_t> all = [] {
            std::vector<uint32_t> ids;
            for (auto& dir : wet::InstalledContent(2))
            {
                std::ifstream f(dir / "dlc" / "dimecontentinfo.xml", std::ios::binary);
                std::string xml((std::istreambuf_iterator<char>(f)), {});
                static const std::string kTag = "<uniquePulcId>";
                int found = 0;
                for (size_t at = xml.find(kTag); at != std::string::npos; at = xml.find(kTag, at + 1))
                {
                    uint32_t id = uint32_t(std::strtoul(xml.c_str() + at + kTag.size(), nullptr, 16));
                    if (!id || (id >> 24) == 0x11)
                        continue;
                    ids.push_back(id);
                    found++;
                }
                wet::Log("DLC unlock: %s has %d licences", dir.filename().string().c_str(), found);
            }
            return ids;
        }();
        return all;
    }

    void UnlockInstalled(PPCContext& ctx, uint8_t* base, const char* when)
    {
        PPCContext saved = ctx;
        for (uint32_t id : Licences())
        {
            ctx.r3.u64 = id;
            __imp__sub_82D6BD70(ctx, base);
        }
        ctx = saved;
        static std::atomic<int> logged{ 0 };
        if (logged++ < 10)
            wet::Log("DLC unlock: %zu licences unlocked (%s)", Licences().size(), when);
    }

    bool FeatureUnlocked(PPCContext& ctx, uint8_t* base, uint32_t feature)
    {
        PPCContext saved = ctx;
        ctx.r3.u64 = feature;
        __imp__sub_82D66AB0(ctx, base);
        bool unlocked = ctx.r3.u32 != 0;
        ctx = saved;
        return unlocked;
    }
}

// The store's list of offers gone through (with or without an answer from it).
PPC_FUNC(sub_82D405B0)
{
    __imp__sub_82D405B0(ctx, base);
    UnlockInstalled(ctx, base, "the store's list");
}

// Is a feature unlocked?
PPC_FUNC(sub_82D66AB0)
{
    const uint32_t feature = ctx.r3.u32;
    if (feature == 2 && !Licences().empty() && !FeatureUnlocked(ctx, base, feature))
        UnlockInstalled(ctx, base, "Bare Knuckle asked for");
    __imp__sub_82D66AB0(ctx, base);
}

// ION_GameState.EnterBareKnucklesMode, when it is picked in Game Modes.
PPC_FUNC(sub_82DF32A8)
{
    wet::Log("Bare Knuckle: mode entered from the menu");
    __imp__sub_82DF32A8(ctx, base);
}

PPC_FUNC(sub_82DAC548)
{
    static std::atomic<int> last{ -1 };
    const uint32_t feature = ctx.r4.u32;
    __imp__sub_82DAC548(ctx, base);
    if (feature != 0)
        return;
    const int available = ctx.r3.u32 != 0;
    if (last.exchange(available) != available)
        wet::Log("Bare Knuckle: the game says it is %s (licence %s)", available ? "available" : "NOT available",
                 FeatureUnlocked(ctx, base, 2) ? "unlocked" : "locked");
}
#endif
