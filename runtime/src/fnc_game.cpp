// Fight Night Champion: game-specific hooks.
#include "game.h"
#include "fnc_fighterlab.h"
#include "kernel/kernel.h"
#include "log.h"
#include "options.h"
#include "gpu/renderer.h"
#include "os.h"
#include "ppc_context.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

#if GAME_FNC
using namespace wet;

// Frame rate. The game runs two loop objects (sub_827C6380: r3 the loop, f1
// its rate in Hz, r5 1 for the render loop): the simulation at a fixed 60 Hz
// and rendering at 30 Hz. Only the render loop's rate follows the fps option
// (the idea of the Xenia Canary "Unlock FPS" patch by illusion), so the game
// itself keeps its speed. The loop keeps its rate at +64 (float) and its
// period at +72 (u64 nanoseconds), updated when the option changes.
static std::atomic<uint32_t> s_renderLoop{0};
static std::atomic<int> s_renderRate{0};   // in mHz

static double WantedRenderRate()
{
    // Paced to the display (V-Sync and a rate that divides its refresh rate):
    // its exact rate, a hair fast (39.968 rather than 40 at 119.88 Hz).
    if (float paced = options::PacedFps(); paced > 0)
        return paced;
    int fps = options::Fps();
    if (fps == 0)
        fps = options::MonitorRefreshRate();
    return fps < 30 ? 30 : fps;
}

static int MilliHz(double rate) { return int(rate * 1000.0 + 0.5); }

static void ApplyRenderRate(uint32_t loop, double rate)
{
    uint8_t* base = g_mem.base;
    float f = float(rate);
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof bits);
    PPC_STORE_U32(loop + 64, bits);
    PPC_STORE_U64(loop + 72, uint64_t(1e9 / rate + 0.5));
}

extern "C" void __imp__sub_827C6380(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_827C6380)
{
    bool render = ctx.r5.u32 == 1 && std::fabs(ctx.f1.f64 - 30.0) < 0.01;
    if (render)
    {
        double rate = WantedRenderRate();
        ctx.f1.f64 = rate;
        s_renderLoop = ctx.r3.u32;
        s_renderRate = MilliHz(rate);
        Log("Frame rate: render loop at %.3f Hz (the game's own: 30), simulation unchanged", rate);
    }
    __imp__sub_827C6380(ctx, base);
}

// Kit recolouring (the "RecolorTex" job, sub_826BED10): the GPU draws the
// recoloured textures and the CPU then reads them, so render-to-texture
// results are copied back into guest memory while it runs and for 10 s
// after (the GPU may still be working through its resolves).
static std::atomic<int> s_recolouring{0};
static std::atomic<uint64_t> s_recolourEndNs{0};

extern "C" void __imp__sub_826BED10(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_826BED10)
{
    if (s_recolouring++ == 0)
        renderer::SetResolveReadback(true);
    static std::atomic<int> logged{0};
    if (logged++ < 3)
        Log("Kit recolouring: copying render-to-texture results back while it runs");
    __imp__sub_826BED10(ctx, base);
    s_recolourEndNs = os::MonotonicNs();
    s_recolouring--;
}


// Cheats (overlay, Cheats tab). Each fighter's health and stamina live in a
// 0x160-byte object (vtable 0x820331D0, constructor sub_823C5A48): +0x0C the
// fighter index (0 = the player, 1 = the opponent), then floats +0x10 health,
// +0x14 stamina, +0x18 max health, +0x1C max stamina (1.0 = full). The
// constructor records each one; every frame the enabled cheats are applied to
// those still alive (the vtable is checked first).
namespace
{
    constexpr uint32_t kFighterVtable = FNC_ADDR(0x820331D0, 0x82034A68);
    std::atomic<uint32_t> s_fighters[8]{};
    std::atomic<uint32_t> s_fighterNext{0};

    float LdF(uint8_t* base, uint32_t a) { uint32_t u = PPC_LOAD_U32(a); float f; std::memcpy(&f, &u, 4); return f; }
    void StF(uint8_t* base, uint32_t a, float f) { uint32_t u; std::memcpy(&u, &f, 4); PPC_STORE_U32(a, u); }
}

extern "C" void __imp__sub_823C5A48(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823C5A48)
{
    uint32_t obj = ctx.r3.u32;
    __imp__sub_823C5A48(ctx, base);
    for (auto& slot : s_fighters)
        if (slot.load() == obj)
            return;
    s_fighters[s_fighterNext++ % 8] = obj;
}

// The round clock: a "Clock" object (0x190 bytes, vtable 0x8202BF60,
// constructor sub_823801A8): +0x0C mCurrentTime (seconds into the round),
// +0x10 mClockLength (180 for 3-minute rounds), +0x14 mClockSpeed (1.5: the
// game's clock already runs faster than real time), +0x18 mClockSpeedBase
// (1.0). Found from two memory dumps 20 clock seconds apart. The clock speed
// cheat multiplies both speeds by 2-16, and puts them back when turned off.
namespace
{
    constexpr uint32_t kClockVtable = FNC_ADDR(0x8202BF60, 0x8202D5EC);
    struct ClockSlot { std::atomic<uint32_t> obj{ 0 }; float speed = 0, speedBase = 0; bool fast = false; };
    ClockSlot s_clocks[8];
    std::atomic<uint32_t> s_clockNext{ 0 };
}

extern "C" void __imp__sub_823801A8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823801A8)
{
    uint32_t obj = ctx.r3.u32;
    __imp__sub_823801A8(ctx, base);
    for (auto& slot : s_clocks)
        if (slot.obj.load() == obj)
            return;
    ClockSlot& slot = s_clocks[s_clockNext++ % 8];
    slot.fast = false;
    slot.obj = obj;
}

static void ClockTick(uint8_t* base, int times)
{
    const bool fast = times > 1;
    const float x = float(times);
    for (auto& slot : s_clocks)
    {
        uint32_t obj = slot.obj.load();
        if (!obj || PPC_LOAD_U32(obj) != kClockVtable)
        {
            slot.fast = false;
            continue;
        }
        float length = LdF(base, obj + 0x10);
        if (!(length >= 30.0f && length <= 600.0f))   // round clocks only
            continue;
        float speed = LdF(base, obj + 0x14), speedBase = LdF(base, obj + 0x18);
        if (fast)
        {
            if (!slot.fast)
            {
                slot.speed = speed;
                slot.speedBase = speedBase;
                slot.fast = true;
            }
            if (speed != slot.speed * x)
                StF(base, obj + 0x14, slot.speed * x);
            if (speedBase != slot.speedBase * x)
                StF(base, obj + 0x18, slot.speedBase * x);
        }
        else if (slot.fast)
        {
            StF(base, obj + 0x14, slot.speed);
            StF(base, obj + 0x18, slot.speedBase);
            slot.fast = false;
        }
    }
}

// The opponent's health (+0x10) and max health (+0x18) as last seen, per
// fighter object, for the cheats that change how much they go down or up.
namespace
{
    struct Seen { uint32_t obj = 0; float health = -1, maxHealth = -1; };
    Seen s_seen[8];

    // Super punch: each drop is made 4x as big. No recovery: no rise at all.
    float Adjust(float now, float before, bool super, bool noRecovery)
    {
        if (before < 0)
            return now;
        if (super && now < before)
            now = std::max(0.0f, now - 3.0f * (before - now));
        if (noRecovery && now > before)
            now = before;
        return now;
    }
}

static void CheatTick()
{
    using options::Cheat;
    const bool stamina = options::CheatInfiniteStamina(), ko = options::CheatOneHitKo(),
               health = options::CheatOn(Cheat::InfiniteHealth), super = options::CheatOn(Cheat::SuperPunch),
               weak = options::CheatOn(Cheat::WeakOpponent), noRecovery = options::CheatOn(Cheat::NoOpponentRecovery);
    ClockTick(g_mem.base, options::CheatClockSpeed());
    for (auto& slot : s_fighters)   // Fighter Lab's stats, before the cheats
    {
        uint8_t* base = g_mem.base;
        uint32_t obj = slot.load();
        if (obj && PPC_LOAD_U32(obj) == kFighterVtable)
            fighterlab::StatsTick(base, obj, PPC_LOAD_U32(obj + 0x0C));
    }
    if (!stamina && !ko && !health && !super && !weak && !noRecovery)
    {
        for (auto& seen : s_seen)
            seen = {};
        return;
    }
    // +0x14 (stamina) is recomputed from the copies the game actually works
    // with (+0x4C, +0x6C..+0x74, +0x80 in the memory dumps), so all of them
    // are set, with max stamina (+0x1C).
    static const uint32_t kStamina[] = { 0x14u, 0x1Cu, 0x4Cu, 0x6Cu, 0x70u, 0x74u, 0x80u };
    uint8_t* base = g_mem.base;
    for (int i = 0; i < 8; i++)
    {
        uint32_t obj = s_fighters[i].load();
        Seen& seen = s_seen[i];
        if (!obj || PPC_LOAD_U32(obj) != kFighterVtable)
        {
            seen = {};
            continue;
        }
        if (seen.obj != obj)
            seen = { obj };
        uint32_t index = PPC_LOAD_U32(obj + 0x0C);
        if (index == 0)
        {
            if (stamina)
                for (uint32_t off : kStamina)
                    StF(base, obj + off, 1.0f);
            if (health)
            {
                StF(base, obj + 0x18, 1.0f);
                StF(base, obj + 0x10, 1.0f);
            }
        }
        else if (index == 1)
        {
            if (weak)
                for (uint32_t off : kStamina)
                    if (LdF(base, obj + off) > 0.25f)
                        StF(base, obj + off, 0.25f);
            float h = Adjust(LdF(base, obj + 0x10), seen.health, super, noRecovery);
            float m = Adjust(LdF(base, obj + 0x18), seen.maxHealth, super, noRecovery);
            if (ko)
            {
                // Almost no health left: the next punch that lands knocks them out.
                h = std::min(h, 0.05f);
                m = std::min(m, 0.05f);
            }
            if (h != LdF(base, obj + 0x10)) StF(base, obj + 0x10, h);
            if (m != LdF(base, obj + 0x18)) StF(base, obj + 0x18, m);
            seen.health = h;
            seen.maxHealth = m;
        }
    }
}

namespace wet::fnc
{
    void CamTraceTick();   // fnc_camtrace.cpp (test build)

    // Every frame (VdSwap): follows changes of the fps option (F6, overlay).
    void FrameTick()
    {
        CamTraceTick();
        CheatTick();
        // Render-to-texture results are copied back into guest memory all the
        // time: besides kit recolouring, custom boxers' skin is drawn on the
        // GPU and read by the CPU when a fight loads; without the copy it read
        // blank memory and custom fighters were black. Costs little at 30 FPS.
        static bool readback = false;
        bool want = true;
        if (want != readback)
        {
            readback = want;
            renderer::SetResolveReadback(want);
        }
        uint32_t loop = s_renderLoop.load(std::memory_order_relaxed);
        if (!loop)
            return;
        double rate = WantedRenderRate();
        if (MilliHz(rate) != s_renderRate.load(std::memory_order_relaxed))
        {
            s_renderRate = MilliHz(rate);
            ApplyRenderRate(loop, rate);
            Log("Frame rate: render loop now %.3f Hz", rate);
        }
    }
}
#endif
