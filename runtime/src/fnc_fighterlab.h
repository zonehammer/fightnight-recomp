// Fighter Lab: bodies and stats past the game's own limits (F1 panel, Fighter Lab tab).
#pragma once
#include "fighterlab_data.h"

#include <cstdint>
#include <string>

struct PPCContext;

namespace wet::fighterlab
{
    const char* Label(int value);
    const char* Help(int value);
    float Lowest(int value);
    float Highest(int value);

    // corner: 0 = your fighter, 1 = the opponent. Changes are live and kept in fighterlab.ini.
    float Get(int corner, int value);
    void Set(int corner, int value, float x);
    Build Current(int corner);
    void Use(int corner, const Build& build);

    // The builds that come with it, then your own saved ones.
    int PresetCount();
    const Build& Preset(int i);
    Build Slot(int i);              // name empty: nothing saved there
    void SaveSlot(int i, const Build& build);

    // True once a fighter's joints were scaled by the game (so the sliders do something).
    bool Seen();

    // Every frame for each fighter's health / stamina object (fnc_game.cpp).
    void LiveTick(PPCContext& ctx, uint8_t* base);
    void StatsTick(uint8_t* base, uint32_t obj, uint32_t index);
}
