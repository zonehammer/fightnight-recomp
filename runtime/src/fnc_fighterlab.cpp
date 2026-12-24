// Fighter Lab: bodies and stats past the game's own limits.
//
// Bodies. The game sizes a fighter with 12 scales worked out from the weight
// class, weight and body type (sub_8238E8D0), each held to 0.75-1.25, which
// sub_823FA0D8(fighter, scales) turns into joint scales, once, when the fight loads.
// Every one of those goes through sub_823F6040(fighter, joint, size, distance,
// relative joint): "size" multiplies the joint's scale, which its children inherit,
// and "distance" how far it sits from its parent. (0.1.15's first test had the two
// the wrong way round, which tore the bodies apart.) The sliders multiply both, after
// the game's limits; a joint the game leaves alone gets a call of its own afterwards.
// The fighter's own function that starts it (sub_82385730 or sub_823874A8) is run
// again when a slider moves, on the thread that moves the fighter, so it shows live.
//
// Which joint is which: sub_823ECE20(table, slot, name, skeleton) looks a joint up
// by name while the fighter's joint table (at +56 of the fighter) is filled, so
// the names are taken from there. The fighter's corner comes from the object at +8,
// virtual function +44 (the number in the game's "boxerscale_<n>_<i>").
//
// Stats. Health and stamina are the object fnc_game.cpp's cheats use. Each change
// from one frame to the next is made bigger or smaller: damage by the puncher's
// power and the taker's toughness, stamina use by stamina, both rises by recovery.
#include "fnc_fighterlab.h"
#include "game.h"
#include "log.h"
#include "ppc_context.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <vector>

#if GAME_FNC
namespace wet::fighterlab
{
    namespace
    {
        constexpr const char* kFile = "fighterlab.ini";

        std::mutex s_lock;
        bool s_loaded = false;
        std::atomic<float> s_value[2][kCount];
        std::string s_name[2];
        Build s_slot[kSlots];
        std::atomic<int> s_version{ 1 };     // goes up with every change to a slider
        std::atomic<bool> s_seen{ false };

        void LoadLocked()
        {
            if (s_loaded)
                return;
            s_loaded = true;
            File file;
            file.Load(kFile);
            for (int c = 0; c < 2; c++)
            {
                s_name[c] = file.corner[c].name;
                for (int i = 0; i < kCount; i++)
                    s_value[c][i] = file.corner[c].v[i];
            }
            for (int i = 0; i < kSlots; i++)
                s_slot[i] = file.slot[i];
        }

        void SaveLocked()
        {
            File file;
            for (int c = 0; c < 2; c++)
            {
                file.corner[c].name = s_name[c];
                for (int i = 0; i < kCount; i++)
                    file.corner[c].v[i] = s_value[c][i];
            }
            for (int i = 0; i < kSlots; i++)
                file.slot[i] = s_slot[i];
            file.Save(kFile);
        }

        // ---- Joints ----
        enum Part : uint8_t { pNone, pRoot, pTorso, pNeck, pHead, pShoulder, pArm, pForeArm, pHand, pFinger, pThigh, pShin, pFoot, pToe };
        struct Joint { Part part = pNone; bool twist = false, first = false; };
        struct Rig
        {
            std::map<uint32_t, Joint> joints;
            bool logged = false, extra = false;   // extra: joints the game leaves alone were changed
            PPCFunc* start = nullptr;       // what sized this fighter, and with which arguments
            uint32_t arg4 = 0, vtable = 0;
            int corner = -1, version = 0;
        };
        std::mutex s_rigLock;
        std::map<uint32_t, Rig> s_rigs;          // by the fighter object's address
        constexpr uint32_t kTable = 56;          // the joint table within it

        Joint PartOf(const char* name)
        {
            std::string n = name;
            if (n.rfind("secondary_", 0) == 0) n = n.substr(10);
            if (n.rfind("Left", 0) == 0) n = n.substr(4);
            else if (n.rfind("Right", 0) == 0) n = n.substr(5);
            Joint j;
            j.twist = n.find("Twist") != std::string::npos;
            auto starts = [&](const char* s) { return n.rfind(s, 0) == 0; };
            if (n == "Hips") j.part = pRoot;
            else if (starts("Spine") || starts("Stomach")) j.part = pTorso;
            else if (starts("Neck")) j.part = pNeck;
            else if (starts("Head")) j.part = pHead;
            else if (starts("Shoulder")) j.part = pShoulder;
            else if (starts("ForeArm")) j.part = pForeArm;
            else if (starts("Arm")) j.part = pArm;
            else if (n == "Hand" || starts("GloveTwist")) j.part = pHand;
            else if (starts("HandMiddle") || starts("InHandMiddle")) j.part = pFinger;
            else if (starts("UpLeg")) j.part = pThigh;
            else if (starts("Leg")) j.part = pShin;
            else if (n == "Foot" || starts("ShoeTwist")) j.part = pFoot;
            else if (starts("Toe") || starts("FootEnd")) j.part = pToe;
            j.first = n == "Spine" || n == "Neck" || n == "Head";
            return j;
        }

        // What the sliders do to one joint: its size, which everything after it in the
        // arm or leg inherits, and its distance from its parent (in the parent's size).
        void Factors(int corner, const Joint& j, float& size, float& distance)
        {
            auto v = [&](int i) { return s_value[corner][i].load(std::memory_order_relaxed); };
            size = distance = 1.0f;
            if (j.twist)    // sits along the bone of its part
            {
                if (j.part == pArm || j.part == pForeArm) distance = v(ArmLength) / v(Arms);
                else if (j.part == pThigh || j.part == pShin) distance = v(LegLength) / v(Legs);
                return;
            }
            switch (j.part)
            {
            case pRoot: size = v(Size); distance = v(Size) * v(LegLength); break;
            case pTorso: if (j.first) size = v(Torso); break;
            case pNeck: if (j.first) size = 1.0f / v(Torso); else distance = v(Neck); break;
            case pHead: if (j.first) { size = v(Head); distance = v(Neck); } break;
            case pShoulder: size = 1.0f / v(Torso); break;
            case pArm: size = v(Arms); break;
            case pForeArm: distance = v(ArmLength) / v(Arms); break;
            case pHand: distance = v(ArmLength) / v(Arms); size = v(Hands) / v(Arms); break;
            case pThigh: size = v(Legs); break;
            case pShin: distance = v(LegLength) / v(Legs); break;
            case pFoot: distance = v(LegLength) / v(Legs); size = v(Feet) / v(Legs); break;
            default: break;
            }
        }

        bool Changed(int corner)
        {
            for (int i = 0; i < kBodyCount; i++)
                if (s_value[corner][i].load(std::memory_order_relaxed) != 1.0f)
                    return true;
            return false;
        }

        // The fighter being posed on this thread.
        struct Pass { uint32_t rig = 0; int corner = -1; std::map<uint32_t, Joint> joints; std::vector<uint32_t> done; };
        thread_local Pass t_pass;

        int CornerOf(PPCContext& ctx, uint8_t* base, uint32_t rig)
        {
            auto code = [](uint32_t a) { return a >= PPC_CODE_BASE && a < PPC_CODE_BASE + PPC_CODE_SIZE && !(a & 3); };
            uint32_t vtable = PPC_LOAD_U32(rig + 8);
            if (vtable < PPC_IMAGE_BASE || vtable >= PPC_IMAGE_BASE + PPC_IMAGE_SIZE - 48)
                return -1;
            uint32_t fn = PPC_LOAD_U32(vtable + 44);
            PPCFunc* host = code(fn) ? PPC_LOOKUP_FUNC(base, fn) : nullptr;
            if (!host)
                return -1;
            PPCContext saved = ctx;
            ctx.r3.u64 = rig + 8;
            host(ctx, base);
            uint32_t n = ctx.r3.u32;
            ctx = saved;
            return n < 2 ? int(n) : -1;
        }

        float LdF(uint8_t* base, uint32_t a) { uint32_t u = PPC_LOAD_U32(a); float f; std::memcpy(&f, &u, 4); return f; }
        void StF(uint8_t* base, uint32_t a, float f) { uint32_t u; std::memcpy(&u, &f, 4); PPC_STORE_U32(a, u); }
    }

    const char* Label(int i) { return kInfo[i].label; }
    const char* Help(int i) { return kInfo[i].help; }
    float Lowest(int i) { return kInfo[i].lo; }
    float Highest(int i) { return kInfo[i].hi; }

    float Get(int corner, int i)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        return s_value[corner][i];
    }
    void Set(int corner, int i, float x)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        s_value[corner][i] = Valid(i, x);
        s_version++;
        SaveLocked();
    }
    Build Current(int corner)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        Build b;
        b.name = s_name[corner];
        for (int i = 0; i < kCount; i++)
            b.v[i] = s_value[corner][i];
        return b;
    }
    void Use(int corner, const Build& build)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        for (int i = 0; i < kCount; i++)
            s_value[corner][i] = Valid(i, build.v[i]);
        s_name[corner] = build.name;
        s_version++;
        SaveLocked();
        Log("Fighter Lab: fighter %d is now \"%s\"", corner + 1, build.name.c_str());
    }

    static const std::vector<Build>& Presets() { static const std::vector<Build> all = MakePresets(); return all; }
    int PresetCount() { return int(Presets().size()); }
    const Build& Preset(int i) { return Presets()[size_t(i)]; }
    Build Slot(int i)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        return s_slot[i];
    }
    void SaveSlot(int i, const Build& build)
    {
        std::lock_guard lock(s_lock);
        LoadLocked();
        s_slot[i] = build;
        // The file keeps one build a line, its parts between bars.
        for (char& c : s_slot[i].name)
            if (c == '|' || c == '\n' || c == '\r')
                c = ' ';
        SaveLocked();
    }
    bool Seen() { return s_seen; }

    void StatsTick(uint8_t* base, uint32_t obj, uint32_t index)
    {
        if (index > 1)
            return;
        { std::lock_guard lock(s_lock); LoadLocked(); }
        // Health, max health; stamina and the copies the game works with (see CheatTick).
        static const uint32_t kOff[] = { 0x10, 0x18, 0x14, 0x1C, 0x4C, 0x6C, 0x70, 0x74, 0x80 };
        constexpr int kN = int(std::size(kOff));
        struct Last { uint32_t obj = 0; float v[kN] = {}; };
        static Last s_last[2];
        Last& last = s_last[index];
        auto stat = [](uint32_t c, int i) { return s_value[c][i].load(std::memory_order_relaxed); };
        const float damage = stat(1 - index, Power) / stat(index, Toughness);
        const float effort = 1.0f / stat(index, Stamina), rise = stat(index, Recovery);
        const bool fresh = last.obj != obj;
        last.obj = obj;
        for (int i = 0; i < kN; i++)
        {
            float now = LdF(base, obj + kOff[i]);
            const float before = last.v[i];
            const float drop = i < 2 ? damage : effort;
            // A big jump up is a new round or a new fight, not recovery.
            if (!fresh && std::isfinite(now) && now != before && now - before < 0.5f)
            {
                const float times = now < before ? drop : rise;
                if (times != 1.0f)
                {
                    float want = std::clamp(before + (now - before) * times, 0.0f, std::max(1.0f, before));
                    StF(base, obj + kOff[i], want);
                    static std::atomic<int> logged{ 0 };
                    if (i == 0 && logged++ < 20)
                        Log("Fighter Lab: fighter %u health %.3f -> %.3f made %.3f (x%.2f)", index + 1, before, now, want, times);
                    now = want;
                }
            }
            last.v[i] = now;
        }
    }
}

using namespace wet::fighterlab;
using wet::Log;

// Joint lookup by name while a fighter's joint table is filled.
extern "C" void __imp__sub_823ECE20(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823ECE20)
{
    const uint32_t table = ctx.r3.u32, slot = ctx.r4.u32, name = ctx.r5.u32;
    __imp__sub_823ECE20(ctx, base);
    const uint32_t array = PPC_LOAD_U32(table + 4);
    if (!array || !name || slot > 255)
        return;
    const uint32_t joint = PPC_LOAD_U32(array + slot * 4);
    if (joint > 1023)
        return;     // not in this skeleton
    std::lock_guard lock(s_rigLock);
    Rig& rig = s_rigs[table - kTable];
    if (slot == 0)
        rig = {};
    Joint j = PartOf(reinterpret_cast<const char*>(base + name));
    if (j.part != pNone)
        rig.joints[joint] = j;
}

// One joint: f1 = size (its children inherit it), f2 = distance from its parent.
extern "C" void __imp__sub_823F6040(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823F6040)
{
    Pass& pass = t_pass;
    if (pass.corner >= 0 && ctx.r3.u32 == pass.rig)
    {
        auto it = pass.joints.find(ctx.r4.u32);
        if (it != pass.joints.end())
        {
            float size, distance;
            Factors(pass.corner, it->second, size, distance);
            ctx.f1.f64 = float(ctx.f1.f64 * size);
            ctx.f2.f64 = float(ctx.f2.f64 * distance);
            pass.done.push_back(ctx.r4.u32);
        }
    }
    __imp__sub_823F6040(ctx, base);
}

// A fighter's 12 scales put on its joints: (fighter, scales).
extern "C" void __imp__sub_823FA0D8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823FA0D8)
{
    const uint32_t rig = ctx.r3.u32;
    Pass& pass = t_pass;
    pass = {};
    const int corner = CornerOf(ctx, base, rig);
    static std::atomic<int> logged{ 0 };
    if (corner >= 0)
    {
        Get(corner, Size);      // reads fighterlab.ini the first time
        std::lock_guard lock(s_rigLock);
        auto it = s_rigs.find(rig);
        if (it != s_rigs.end())
        {
            Rig& r = it->second;
            s_seen = true;
            r.corner = corner;
            r.vtable = PPC_LOAD_U32(rig + 8);
            r.version = s_version;
            if (!r.logged && logged++ < 12)
            {
                r.logged = true;
                Log("Fighter Lab: fighter %d at %08X sized, %zu joints known, sliders %s", corner + 1, rig,
                    r.joints.size(), Changed(corner) ? "in use" : "at normal");
            }
            if (Changed(corner) || r.extra)
            {
                r.extra = Changed(corner);
                pass.rig = rig;
                pass.corner = corner;
                pass.joints = r.joints;
            }
        }
        else if (logged++ < 12)
            Log("Fighter Lab: fighter %d at %08X sized, but its joints aren't known", corner + 1, rig);
    }
    else if (logged++ < 12)
        Log("Fighter Lab: %08X sized, not one of the two fighters", rig);

    __imp__sub_823FA0D8(ctx, base);

    if (pass.corner < 0)
        return;
    // The joints the game doesn't size itself.
    PPCContext saved = ctx;
    const std::vector<uint32_t> done = pass.done;
    for (auto& [joint, j] : pass.joints)
    {
        if (std::find(done.begin(), done.end(), joint) != done.end())
            continue;
        float size, distance;
        Factors(pass.corner, j, size, distance);
        ctx.r3.u64 = rig;
        ctx.r4.u64 = joint;
        ctx.r7.s64 = -1;
        ctx.f1.f64 = size;
        ctx.f2.f64 = distance;
        __imp__sub_823F6040(ctx, base);
    }
    ctx = saved;
}

// The two functions that size a fighter (one for each kind of fighter object). What
// they were called with is kept, to run them again when a slider moves.
static void Sized(PPCContext& ctx, uint8_t* base, PPCFunc* start)
{
    const uint32_t rig = ctx.r3.u32, arg4 = ctx.r4.u32;
    start(ctx, base);
    t_pass = {};
    std::lock_guard lock(s_rigLock);
    auto it = s_rigs.find(rig);
    if (it != s_rigs.end())
    {
        it->second.start = start;
        it->second.arg4 = arg4;
    }
}
extern "C" void __imp__sub_82385730(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82385730) { Sized(ctx, base, __imp__sub_82385730); }
extern "C" void __imp__sub_823874A8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823874A8) { Sized(ctx, base, __imp__sub_823874A8); }

namespace wet::fighterlab
{
    // From the fighters' own update (fnc_fighterplace.cpp), on its thread.
    void LiveTick(PPCContext& ctx, uint8_t* base)
    {
        static std::atomic<int> done{ 0 };
        const int version = s_version;
        if (done == version)
            return;
        std::vector<std::pair<uint32_t, Rig>> again;
        {
            std::lock_guard lock(s_rigLock);
            for (auto& [rig, r] : s_rigs)
                if (r.start && r.corner >= 0 && r.version != version && PPC_LOAD_U32(rig + 8) == r.vtable)
                    again.emplace_back(rig, r);
        }
        done = version;
        PPCContext saved = ctx;
        for (auto& [rig, r] : again)
        {
            ctx = saved;
            ctx.r3.u64 = rig;
            ctx.r4.u64 = r.arg4;
            Sized(ctx, base, r.start);
        }
        ctx = saved;
        static std::atomic<int> logged{ 0 };
        if (!again.empty() && logged++ < 10)
            Log("Fighter Lab: %zu fighters sized again", again.size());
    }
}
#endif
