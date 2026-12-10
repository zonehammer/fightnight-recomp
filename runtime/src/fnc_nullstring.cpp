// Saving a custom fighter in Legacy Mode crashed: the save writes the
// fighter's fields one by one, and one string field (the char* at +1348 of
// its data, read at 82D8477C) can be null; std::string's constructor from a
// char* (sub_822B69D8) then counts characters from address 0. A null source
// now makes an empty string: the constructor zeroes the string object's first
// word before counting, so the object itself is a valid empty source.
#include "game.h"
#include "log.h"
#include "ppc_context.h"

#include <atomic>
#include <cstdint>

#if GAME_FNC
namespace
{
    std::atomic<int> s_nulls{ 0 };
}

// std::string::string(const char* s, const allocator& a): r3 this, r4 s, r5 a.
extern "C" void __imp__sub_822B69D8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_822B69D8)
{
    if (ctx.r4.u32 == 0)
    {
        if (s_nulls.fetch_add(1, std::memory_order_relaxed) < 4)
            wet::Log("FNC: string from a null pointer (lr %08X) - empty string instead", uint32_t(ctx.lr));
        ctx.r4.u64 = ctx.r3.u32;
    }
    __imp__sub_822B69D8(ctx, base);
}
#endif
