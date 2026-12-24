// Gore: more cuts, swelling and blood from every punch, and a referee who lets it go on
// (F1 panel, Cheats).
//
// Each fighter has a DamageManager (at +16, 7 kinds x 10 places of 44 bytes, the value
// at +4 of each: kinds 0-2 swelling and bruising, 3 cuts, 5 blood, 6 how badly a place
// is hurt; places 0-5 are the face, 7-9 the body).
//
// sub_823BC718(manager, place, amount) adds a punch's damage to a place. Places 1-5 of
// the face can also split open: a roll of the dice each time, and never more than two
// cuts (count at +3380, a flag for each place at +3384). With gore up, the punch is
// added that many times over, so everything builds up faster and every one gets its own
// roll, and the two-cut limit is lifted. Health is counted elsewhere and stays as it is.
//
// sub_823C45F0(managers, boxer, kind, place) is what everything drawn asks for those
// values: the skin (blood on the face, and from the cheeks and brows down to the chest
// and arms) and the effects thrown up by a punch. Blood only ever runs slowly out of an
// open cut, so with gore up the answer is raised by how beaten up the fighter is. The
// stored values, which the fight itself goes by, are left alone.
//
// Three more places turn those answers into something to see:
//   sub_822E8620  fills the skin's shader values from them, never more than 1. The top
//                 levels go past that, which makes the edges of the blood solid too.
//   sub_8230A9E8  runs once a frame before the effects. Each effect event (4-17: a punch
//                 landing, by where and on whom) has a flag and a position; raising the
//                 flag again for the next frames makes the same wound spray on.
//   sub_822DEF40  picks the canvas texture of each quarter of the ring, clean to soaked,
//                 from four values the game only works out at the end of a round. Here they
//                 follow the punches as they land.
//
// The top two levels also paint over the blood textures themselves (gore_paint.h).
//
// sub_823B64B0(manager, place) is the referee: with a face hurt past a limit, each punch
// uses up one of his warnings, and after the last he stops the fight. Nothing else asks
// for a stoppage over blood, so skipping it is all "No blood stoppages" has to do.
#include "game.h"
#include "log.h"
#include "options.h"
#include "ppc_context.h"

#include <algorithm>
#include <atomic>

#if GAME_FNC
namespace
{
    enum Kind : uint32_t { Swelling, Bruise, Bruise2, Cut, Blood = 5, Hurt };

    float Value(uint8_t* base, uint32_t manager, uint32_t kind, uint32_t place)
    {
        PPCRegister r;
        r.u32 = PPC_LOAD_U32(manager + 16 + (kind * 10 + place) * 44 + 4);
        return r.f32;
    }

    // What each gore level does on top of adding the punch several times over.
    struct Level
    {
        float skin;     // how much of a beating shows as blood
        float solid;    // the skin's blood and cuts, times this
        int spray;      // frames a punch's effects run on for
        float canvas;   // how fast the canvas fills up, per punch
    };
    Level Now()
    {
        const int gore = wet::options::Gore();
        if (gore >= 64) return { 1.0f, 4.0f, 30, 0.2f };
        if (gore >= 32) return { 1.0f, 3.0f, 14, 0.09f };
        if (gore >= 16) return { 1.0f, 1.6f, 6, 0.04f };
        if (gore >= 8) return { 0.8f, 1.0f, 3, 0.02f };
        if (gore >= 4) return { 0.55f, 1.0f, 2, 0.01f };
        if (gore >= 2) return { 0.3f, 1.0f, 1, 0.005f };
        return { 0.0f, 1.0f, 0, 0.0f };
    }

    std::atomic<float> s_spilt{ 0.0f };     // blood on the canvas this fight

    // How beaten up one place of the face is, 0 to 1.
    float Beaten(uint8_t* base, uint32_t manager, uint32_t place)
    {
        float worst = 0.0f;
        for (uint32_t kind = Swelling; kind <= Cut; kind++)
            worst = std::max(worst, Value(base, manager, kind, place));
        return worst;
    }
}

extern "C" void __imp__sub_823BC718(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823BC718)
{
    const int times = std::min(wet::options::Gore(), 16);
    if (times <= 1)
        return __imp__sub_823BC718(ctx, base);
    s_spilt = std::min(1.0f, s_spilt + Now().canvas);
    const uint32_t manager = ctx.r3.u32, place = ctx.r4.u32;
    const PPCContext call = ctx;
    for (int i = 0; i < times; i++)
    {
        ctx = call;
        PPC_STORE_U32(manager + 3380, 0);
        __imp__sub_823BC718(ctx, base);
    }
    uint32_t cuts = 0;
    for (uint32_t p = 0; p < 6; p++)
        cuts += PPC_LOAD_U8(manager + 3384 + p) != 0;
    PPC_STORE_U32(manager + 3380, cuts);
    static std::atomic<int> logged{ 0 };
    if (place < 10 && logged++ < 30)
        wet::Log("Gore: x%d, place %u hit for %.3f: swelling %.3f, cut %.3f, blood %.3f, %u cuts", times, place, call.f1.f64,
                 Value(base, manager, Swelling, place), Value(base, manager, Cut, place), Value(base, manager, Blood, place), cuts);
}

extern "C" void __imp__sub_823C45F0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823C45F0)
{
    const int gore = wet::options::Gore();
    const uint32_t kind = ctx.r5.u32, place = ctx.r6.u32;
    const uint32_t manager = PPC_LOAD_U32(PPC_LOAD_U32(ctx.r3.u32 + 32) + ctx.r4.u32 * 4);
    __imp__sub_823C45F0(ctx, base);
    if (gore <= 1 || !manager || place >= 10 || (kind != Blood && kind != Bruise2 && kind != Cut))
        return;
    float face = 0.0f;
    for (uint32_t p = 0; p < 6; p++)
        face = std::max(face, Beaten(base, manager, p));
    const float level = Now().skin;
    if (gore >= 32)     // body shots bleed too
        face = std::max(face, Beaten(base, manager, 6));
    const float here = place < 6 ? Beaten(base, manager, place) : face;
    const float before = float(ctx.f1.f64);
    // A cut shows where a punch landed; blood gets everywhere.
    const float raised = kind == Cut ? here * level : std::max(here, face * 0.85f) * level;
    const float now = std::min(1.0f, std::max(before * float(gore), raised));
    if (now <= before)
        return;
    ctx.f1.f64 = now;
    static std::atomic<int> logged{ 0 };
    if (kind == Blood && now > 0.5f && logged.exchange(1) == 0)
        wet::Log("Gore: blood shown at place %u raised from %.3f to %.3f", place, before, now);
}

extern "C" void __imp__sub_822E8620(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_822E8620)
{
    const uint32_t skin = ctx.r3.u32;
    __imp__sub_822E8620(ctx, base);
    const float solid = Now().solid;
    if (solid <= 1.0f)
        return;
    // Sixteen places (26-41) a fighter, each cut, blood, bruise, swelling.
    const uint32_t first = PPC_LOAD_U32(skin + 2196) * 16 + 12;
    for (uint32_t place = 26; place <= 41; place++)
        for (uint32_t i = 0; i < 2; i++)
        {
            const uint32_t at = skin + (first + place) * 16 + i * 4;
            PPCRegister r;
            r.u32 = PPC_LOAD_U32(at);
            r.f32 *= solid;
            PPC_STORE_U32(at, r.u32);
        }
    // The chest's and arms' cuts (gore_paint.h) open up as the blood comes.
    if (wet::options::Gore() >= 32)
        for (uint32_t place = 32; place <= 35; place++)
        {
            const uint32_t at = skin + (first + place) * 16;
            PPCRegister cut, blood;
            cut.u32 = PPC_LOAD_U32(at);
            blood.u32 = PPC_LOAD_U32(at + 4);
            PPC_STORE_U32(at, cut.f32 > blood.f32 ? cut.u32 : blood.u32);
        }
}

extern "C" void __imp__sub_8230A9E8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8230A9E8)
{
    constexpr uint32_t kFirst = 4, kLast = 17, kStrength = 7120;
    struct Spray { int left = 0; bool ours = false; uint32_t strength = 0, at[8] = {}; };
    static Spray s_spray[kLast + 1];
    static uint32_t s_owner = 0;
    const uint32_t effects = ctx.r3.u32;
    if (s_owner != effects)
    {
        s_owner = effects;
        for (Spray& s : s_spray)
            s.left = 0;
    }
    const int frames = Now().spray;
    for (uint32_t event = kFirst; event <= kLast; event++)
    {
        Spray& s = s_spray[event];
        const uint32_t slot = effects + event * 48;
        bool raised = PPC_LOAD_U8(slot + 16) != 0;
        if (raised && s.ours)   // still the one from here, not a new punch?
        {
            raised = false;
            for (uint32_t i = 0; i < 8; i++)
                raised |= PPC_LOAD_U32(slot + 32 + i * 4) != s.at[i];
        }
        s.ours = false;
        if (frames && raised)
        {
            s.left = frames;
            s.strength = PPC_LOAD_U32(effects + kStrength);
            for (uint32_t i = 0; i < 8; i++)
                s.at[i] = PPC_LOAD_U32(slot + 32 + i * 4);
            // A body shot only throws up sweat: have it spray blood like one to the head.
            static const uint8_t kHead[6] = { 6, 7, 10, 8, 11, 9 };
            if (event >= 12 && frames >= 14)
            {
                Spray& head = s_spray[kHead[event - 12]];
                const bool ours = head.ours;
                head = s;
                head.ours = ours;
            }
            static std::atomic<int> logged{ 0 };
            if (logged++ < 3)
                wet::Log("Gore: punch effect %u sprays on for %d frames", event, frames);
        }
        else if (s.left > 0)
        {
            s.left--;
            for (uint32_t i = 0; i < 8; i++)
                PPC_STORE_U32(slot + 32 + i * 4, s.at[i]);
            PPC_STORE_U32(effects + kStrength, s.strength);
            PPC_STORE_U8(slot + 16, 1);
            s.ours = true;
        }
    }
    __imp__sub_8230A9E8(ctx, base);
}

extern "C" void __imp__sub_822DEF40(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_822DEF40)
{
    const uint32_t canvas = ctx.r3.u32;
    const float spilt = s_spilt;
    if (Now().canvas > 0.0f && spilt > 0.0f)
        for (uint32_t quarter = 0; quarter < 4; quarter++)
        {
            // Not all four quarters at once.
            const float want = std::clamp(spilt * 1.3f - 0.1f * float(quarter), 0.0f, 1.0f);
            const uint32_t at = canvas + 104 + quarter * 4;
            PPCRegister r;
            r.u32 = PPC_LOAD_U32(at);
            if (r.f32 >= want)
                continue;
            r.f32 = want;
            PPC_STORE_U32(at, r.u32);
            PPC_STORE_U8(canvas + 100, 1);
            static std::atomic<int> logged{ 0 };
            if (want > 0.5f && logged.exchange(1) == 0)
                wet::Log("Gore: the canvas is half soaked");
        }
    __imp__sub_822DEF40(ctx, base);
}

// The canvas's own events: a new fight wipes it clean.
extern "C" void __imp__sub_822E11A0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_822E11A0)
{
    if (ctx.r4.u32 == FNC_ADDR(0x82EF2C20, 0x82F09170))
        s_spilt = 0.0f;
    __imp__sub_822E11A0(ctx, base);
}

extern "C" void __imp__sub_823B64B0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823B64B0)
{
    if (!wet::options::CheatOn(wet::options::Cheat::NoBloodStoppage))
        return __imp__sub_823B64B0(ctx, base);
    static std::atomic<int> logged{ 0 };
    if (logged.exchange(1) == 0)
        wet::Log("Gore: the referee's blood check is off");
}
#endif
