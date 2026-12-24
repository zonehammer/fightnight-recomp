// The console's names taken out of the game's messages (wording.h has the rules).
//
// sub_82D7FD88(path, file*, data**, size*, meta file*, meta data**, meta size*) reads a
// language's text database and its description, for the game to open and copy. It is
// changed in between.
#include "game.h"
#include "log.h"
#include "ppc_context.h"
#include "wording.h"

#if GAME_FNC
extern "C" void __imp__sub_82D7FD88(PPCContext& ctx, uint8_t* base);

PPC_FUNC(sub_82D7FD88)
{
    const uint32_t path = ctx.r3.u32, data = ctx.r5.u32, size = ctx.r6.u32;
    std::string name;
    for (uint32_t i = 0; path && i < 200 && PPC_LOAD_U8(path + i); i++)
        name.push_back(char(PPC_LOAD_U8(path + i)));
    name.erase(0, name.find_last_of("\\/") + 1);
    __imp__sub_82D7FD88(ctx, base);
    if (!(ctx.r3.u32 & 0xFF) || !data || !size || (name != "eng_us" && name != "fre_fr" && name != "ger_de"))
        return;
    const uint32_t at = PPC_LOAD_U32(data), bytes = PPC_LOAD_U32(size);
    if (!at || bytes > 0x1000000)
        return;
    const auto done = wet::wording::Rewrite(base + at, bytes, name[0]);
    if (done.problem)
        wet::Log("Wording: %s.db left as it is (%s)", name.c_str(), done.problem);
    else
        wet::Log("Wording: %s.db: %d of %d messages without the console's names (%d too long)", name.c_str(),
                 done.changed, done.messages, done.tooLong);
}
#endif
