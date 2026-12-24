#pragma once
#include <cstdint>
#include <vector>

// Extra blood and wounds painted over the game's own blood textures as the GPU emulation
// first reads them (F1 panel, Gore, top two levels). Everything drawn is made up here;
// nothing from the game is kept in the repo but the textures' checksums.
namespace wet::gore_paint
{
    enum class Kind { BodyMask, BodyRelief, FaceMask, FaceRelief, HeadMask, HeadRelief, Canvas };

    // The texture with this checksum (FNV-64 of the largest level, guest byte order), or null.
    struct Target { uint64_t hash; Kind kind; int variant; const char* what; };   // canvas: quarter * 4 + level
    const Target* Find(uint64_t hash);
    uint64_t Hash(const uint8_t* p, size_t n);

    // Paints over a guest DXT5 texture (tiled, 8-in-16) and its smaller levels. amount: 0 to 1.
    void Paint(const Target& target, float amount, uint32_t w, uint32_t h, std::vector<uint8_t>& base, std::vector<uint8_t>& mips);

    // Called for each texture a draw reads, when it is new or has changed.
    void TextureSeen(uint32_t phys, uint8_t* data, uint32_t format, uint32_t w, uint32_t h, bool tiled, uint32_t endian,
                     uint32_t mipPhys, uint8_t* mipData, uint32_t mipSize, uint32_t baseSize, float amount);
}
