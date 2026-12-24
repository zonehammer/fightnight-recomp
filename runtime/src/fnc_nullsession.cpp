// A rare crash a few seconds after the start: the online code (sub_82E3E5A0) handles a
// "session ended" message by asking the session object at +20, which another message
// gives it. If the first comes before the second there is none yet, and it called a
// null object. The caller checks for that in its other cases; here it now takes the
// "session is not running" way (+24 = 1), as for an object in any other state.
#include "game.h"
#include "log.h"
#include "ppc_context.h"

#if GAME_FNC
extern "C" void __imp__sub_82E3E5A0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82E3E5A0)
{
    if (PPC_LOAD_U32(ctx.r3.u32 + 20) == 0)
    {
        PPC_STORE_U8(ctx.r3.u32 + 24, 1);
        wet::Log("FNC: online session message before there is a session - ignored");
        return;
    }
    __imp__sub_82E3E5A0(ctx, base);
}
#endif
