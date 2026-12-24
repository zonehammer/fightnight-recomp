// Which game this runtime is built for. The runtime started as the WET recomp
// and was carried over to Conan, then Fight Night Champion; each game's hooks
// (guest functions overridden by address, its globals) are compiled only for
// that game: an override at another game's address would replace an unrelated
// function.
#pragma once
#define GAME_WET 0
#define GAME_CONAN 0
#define GAME_FNC 1

// The Title Update build (CMake option WET_FNC_TU2, tools/build.py --title-update)
// recompiles the disc's executable with Title Update #2 applied. EA relinked the
// whole program for it, so every function and global is somewhere else. The code
// keeps the disc's addresses: hooked functions are renamed here, and data
// addresses are given as FNC_ADDR(disc, title update).
#ifndef GAME_FNC_TU2
#define GAME_FNC_TU2 0
#endif
#if GAME_FNC_TU2
#define FNC_ADDR(disc, tu2) (tu2)
#define sub_822B69D8 sub_822B6B30
#define __imp__sub_822B69D8 __imp__sub_822B6B30
#define sub_823801A8 sub_82381A00
#define __imp__sub_823801A8 __imp__sub_82381A00
#define sub_823C5A48 sub_823C7350
#define __imp__sub_823C5A48 __imp__sub_823C7350
#define sub_82413DE0 sub_82415A20
#define __imp__sub_82413DE0 __imp__sub_82415A20
#define sub_824358C8 sub_824376B0
#define __imp__sub_824358C8 __imp__sub_824376B0
#define sub_826BED10 sub_826C1828
#define __imp__sub_826BED10 __imp__sub_826C1828
#define sub_827C6380 sub_827C9378
#define __imp__sub_827C6380 __imp__sub_827C9378
#define sub_8283FDD0 sub_82843528
#define __imp__sub_8283FDD0 __imp__sub_82843528
#define sub_82842758 sub_82845EB0
#define __imp__sub_82842758 __imp__sub_82845EB0
#define sub_82C76960 sub_82C7A900
#define __imp__sub_82C76960 __imp__sub_82C7A900
#define sub_82EAB130 sub_82EB14A8
#define __imp__sub_82EAB130 __imp__sub_82EB14A8
#define sub_82EB4B78 sub_82EBAEF0
#define __imp__sub_82EB4B78 __imp__sub_82EBAEF0
#define sub_82EB4F00 sub_82EBB278
#define __imp__sub_82EB4F00 __imp__sub_82EBB278
#define sub_82EB5748 sub_82EBBAC0
#define __imp__sub_82EB5748 __imp__sub_82EBBAC0
#define sub_82EB6238 sub_82EBC5B0
#define __imp__sub_82EB6238 __imp__sub_82EBC5B0
#define sub_82385730 sub_82386EB0
#define __imp__sub_82385730 __imp__sub_82386EB0
#define sub_823874A8 sub_82388CB0
#define __imp__sub_823874A8 __imp__sub_82388CB0
#define sub_822DEF40 sub_822DF170
#define __imp__sub_822DEF40 __imp__sub_822DF170
#define sub_822E11A0 sub_822E1380
#define __imp__sub_822E11A0 __imp__sub_822E1380
#define sub_822E8620 sub_822E8500
#define __imp__sub_822E8620 __imp__sub_822E8500
#define sub_8230A9E8 sub_8230A378
#define __imp__sub_8230A9E8 __imp__sub_8230A378
#define sub_823B64B0 sub_823B7F08
#define __imp__sub_823B64B0 __imp__sub_823B7F08
#define sub_823BC718 sub_823BDDC0
#define __imp__sub_823BC718 __imp__sub_823BDDC0
#define sub_823C45F0 sub_823C5DD0
#define __imp__sub_823C45F0 __imp__sub_823C5DD0
#define sub_823ECE20 sub_823EE9B0
#define __imp__sub_823ECE20 __imp__sub_823EE9B0
#define sub_823F6040 sub_823F80A8
#define __imp__sub_823F6040 __imp__sub_823F80A8
#define sub_823FA0D8 sub_823FBFC8
#define __imp__sub_823FA0D8 __imp__sub_823FBFC8
#define sub_82D7FD88 sub_82D85EE8
#define __imp__sub_82D7FD88 __imp__sub_82D85EE8
#define sub_82E3E5A0 sub_82E44BE8
#define __imp__sub_82E3E5A0 __imp__sub_82E44BE8
#else
#define FNC_ADDR(disc, tu2) (disc)
#endif
