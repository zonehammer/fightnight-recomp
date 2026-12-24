// See gore_paint.h. What the channels of the game's textures mean:
//   skin masks  red = redness, green = cuts, blue = bruise, alpha = blood
//   relief      red, green = which way the surface leans (flat = the texture's own average)
//   canvas      the stain's colour, alpha = how much of it shows; one texture for each
//               quarter of the ring and level (1-3)
// The body's mask has no cuts at all, so that is where most of the painting goes. Its
// layout: the torso unrolled along the top half (chest in the middle, back at both ends),
// arms bottom left, legs bottom right.
#include "gore_paint.h"
#include "game.h"
#include "log.h"
#include "memory.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace wet::gore_paint
{
namespace
{
    const Target kTargets[] = {
        { 0x5B76EAA80D6406EBull, Kind::BodyMask, 1, "body blood 1" },
        { 0x83FF5E4AD8119A43ull, Kind::BodyMask, 2, "body blood 2" },
        { 0xB3F7E2A2961836A3ull, Kind::BodyMask, 3, "body blood 3" },
        { 0xA0B7758C517F41D1ull, Kind::BodyRelief, 1, "body relief 1" },
        { 0xC27A811FC1D71589ull, Kind::BodyRelief, 2, "body relief 2" },
        { 0xB5DD6DE8FCCDAD48ull, Kind::BodyRelief, 3, "body relief 3" },
        { 0xFCBF0222CDC2CC8Bull, Kind::FaceMask, 1, "face blood 1" },
        { 0x9593FE2BE0EEBAECull, Kind::FaceMask, 2, "face blood 2" },
        { 0x08EC5933F7851180ull, Kind::FaceMask, 3, "face blood 3" },
        { 0xB1BE4F91C97897B3ull, Kind::FaceRelief, 1, "face relief 1" },
        { 0x826F0438450F6545ull, Kind::FaceRelief, 2, "face relief 2" },
        { 0x144DC9A6BE62E209ull, Kind::FaceRelief, 3, "face relief 3" },
        { 0x193E31CA0BEC9AD1ull, Kind::HeadMask, 1, "head blood 1" },
        { 0x351F147F7B6B799Aull, Kind::HeadMask, 2, "head blood 2" },
        { 0x0950B17BD3F5C895ull, Kind::HeadMask, 3, "head blood 3" },
        { 0xE21A3DD3BD9DCB2Cull, Kind::HeadMask, 1, "base head blood" },
        { 0x833B56A488659CE8ull, Kind::HeadRelief, 1, "head relief 1" },
        { 0xC961A45EA47EE72Full, Kind::HeadRelief, 2, "head relief 2" },
        { 0x1E2280DA55CE4A9Eull, Kind::HeadRelief, 3, "head relief 3" },
        { 0x6AB36E308F986D43ull, Kind::HeadRelief, 1, "base head relief" },
        { 0x4B1E381C98A3483Eull, Kind::Canvas, 0 * 4 + 1, "canvas 1, level 1" },
        { 0xD9D8AEA1B231A35Dull, Kind::Canvas, 0 * 4 + 2, "canvas 1, level 2" },
        { 0xE96DEAA35B4DCD5Cull, Kind::Canvas, 0 * 4 + 3, "canvas 1, level 3" },
        { 0x5D2BE84486876366ull, Kind::Canvas, 1 * 4 + 1, "canvas 2, level 1" },
        { 0xFD3930BB779393C7ull, Kind::Canvas, 1 * 4 + 2, "canvas 2, level 2" },
        { 0xDB5F7FFC19066E0Cull, Kind::Canvas, 1 * 4 + 3, "canvas 2, level 3" },
        { 0x8057A61282D82253ull, Kind::Canvas, 2 * 4 + 1, "canvas 3, level 1" },
        { 0x650252597042C647ull, Kind::Canvas, 2 * 4 + 2, "canvas 3, level 2" },
        { 0x4BF75D3F9B2D86CAull, Kind::Canvas, 2 * 4 + 3, "canvas 3, level 3" },
        { 0x786622D8340C4BBFull, Kind::Canvas, 3 * 4 + 1, "canvas 4, level 1" },
        { 0x543F19CF3EE94CE8ull, Kind::Canvas, 3 * 4 + 2, "canvas 4, level 2" },
        { 0x130683D8675F9286ull, Kind::Canvas, 3 * 4 + 3, "canvas 4, level 3" },
    };

    // ---- Guest DXT5 in and out ----
    struct Px { float r, g, b, a; };        // 0-255
    struct Image
    {
        uint32_t w = 0, h = 0;
        std::vector<Px> px;
        Image(uint32_t w_, uint32_t h_) : w(w_), h(h_), px(size_t(w_) * h_) {}
        Px& At(uint32_t x, uint32_t y) { return px[size_t(y) * w + x]; }
    };

    // texture_address::Tiled2D for 16-byte blocks; pitch in blocks.
    uint32_t Tiled(uint32_t x, uint32_t y, uint32_t pitch)
    {
        uint32_t outer = ((y >> 5) * (pitch >> 5) + (x >> 5)) << 6;
        uint32_t inner = (((y >> 1) & 7) << 3) | (x & 7);
        uint32_t oib = (outer | inner) << 4;
        uint32_t bank = (y >> 4) & 1, pipe = ((x >> 3) & 3) ^ (((y >> 3) & 1) << 1);
        return ((y & 1) << 4) | (pipe << 6) | (bank << 11) | (oib & 15) | (((oib >> 4) & 1) << 5) |
               (((oib >> 5) & 7) << 8) | (oib >> 8 << 12);
    }

    void DecodeBlock(const uint8_t* guest, Px out[16])
    {
        uint8_t b[16];
        for (int i = 0; i < 16; i++)
            b[i] = guest[i ^ 1];
        int a[8] = { b[0], b[1] };
        for (int i = 2; i < 8; i++)
            a[i] = a[0] > a[1] ? ((8 - i) * a[0] + (i - 1) * a[1]) / 7 : i < 6 ? ((6 - i) * a[0] + (i - 1) * a[1]) / 5 : i == 6 ? 0 : 255;
        uint64_t bits = 0;
        for (int i = 0; i < 6; i++)
            bits |= uint64_t(b[2 + i]) << (8 * i);
        float c[4][3];
        for (int i = 0; i < 2; i++)
        {
            const uint32_t v = b[8 + i * 2] | b[9 + i * 2] << 8;
            c[i][0] = float(v >> 11) * 255.0f / 31.0f;
            c[i][1] = float((v >> 5) & 63) * 255.0f / 63.0f;
            c[i][2] = float(v & 31) * 255.0f / 31.0f;
        }
        for (int k = 0; k < 3; k++)
        {
            c[2][k] = (2 * c[0][k] + c[1][k]) / 3;
            c[3][k] = (c[0][k] + 2 * c[1][k]) / 3;
        }
        for (int i = 0; i < 16; i++)
        {
            const int s = (b[12 + i / 4] >> (2 * (i & 3))) & 3;
            out[i] = { c[s][0], c[s][1], c[s][2], float(a[(bits >> (3 * i)) & 7]) };
        }
    }

    void EncodeBlock(const Px in[16], uint8_t* guest)
    {
        uint8_t b[16] = {};
        // Alpha: eight steps between the block's lowest and highest.
        float lo = 255, hi = 0;
        for (int i = 0; i < 16; i++)
        {
            lo = std::min(lo, in[i].a);
            hi = std::max(hi, in[i].a);
        }
        const int a0 = std::clamp(int(hi + 0.5f), 0, 255), a1 = std::clamp(int(lo + 0.5f), 0, 255);
        b[0] = uint8_t(a0);
        b[1] = uint8_t(a1);
        if (a0 > a1)
        {
            uint64_t bits = 0;
            for (int i = 0; i < 16; i++)
            {
                const int step = std::clamp(int((float(a0) - in[i].a) * 7.0f / float(a0 - a1) + 0.5f), 0, 7);
                bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << (3 * i);
            }
            for (int i = 0; i < 6; i++)
                b[2 + i] = uint8_t(bits >> (8 * i));
        }
        // Colour: along the line between the two pixels furthest apart.
        int p = 0, q = 0;
        float far = -1;
        auto dist = [&](int i, int j) {
            const float r = in[i].r - in[j].r, g = in[i].g - in[j].g, l = in[i].b - in[j].b;
            return r * r + g * g + l * l;
        };
        for (int i = 0; i < 16; i++)
            for (int j = i + 1; j < 16; j++)
                if (dist(i, j) > far)
                {
                    far = dist(i, j);
                    p = i;
                    q = j;
                }
        auto pack = [](const Px& c) {
            return uint32_t(std::clamp(int(c.r * 31 / 255 + 0.5f), 0, 31)) << 11 | uint32_t(std::clamp(int(c.g * 63 / 255 + 0.5f), 0, 63)) << 5 |
                   uint32_t(std::clamp(int(c.b * 31 / 255 + 0.5f), 0, 31));
        };
        uint32_t c0 = pack(in[p]), c1 = pack(in[q]);
        if (c0 < c1)
        {
            std::swap(c0, c1);
            std::swap(p, q);
        }
        b[8] = uint8_t(c0);
        b[9] = uint8_t(c0 >> 8);
        b[10] = uint8_t(c1);
        b[11] = uint8_t(c1 >> 8);
        if (c0 != c1)
        {
            const float r = in[q].r - in[p].r, g = in[q].g - in[p].g, l = in[q].b - in[p].b, len = r * r + g * g + l * l;
            for (int i = 0; i < 16; i++)
            {
                const float t = ((in[i].r - in[p].r) * r + (in[i].g - in[p].g) * g + (in[i].b - in[p].b) * l) / std::max(len, 1.0f);
                static const uint8_t kIndex[4] = { 0, 2, 3, 1 };
                b[12 + i / 4] |= uint8_t(kIndex[std::clamp(int(t * 3 + 0.5f), 0, 3)] << (2 * (i & 3)));
            }
        }
        for (int i = 0; i < 16; i++)
            guest[i] = b[i ^ 1];
    }

    void Decode(const std::vector<uint8_t>& data, Image& img)
    {
        const uint32_t pitch = std::max(32u, (img.w / 4 + 31) & ~31u);
        for (uint32_t y = 0; y < img.h / 4; y++)
            for (uint32_t x = 0; x < img.w / 4; x++)
            {
                const uint32_t at = Tiled(x, y, pitch);
                Px px[16] = {};
                if (at + 16 <= data.size())
                    DecodeBlock(&data[at], px);
                for (uint32_t i = 0; i < 16; i++)
                    img.At(x * 4 + (i & 3), y * 4 + i / 4) = px[i];
            }
    }

    void Encode(Image& img, uint8_t* data, size_t size)
    {
        const uint32_t pitch = std::max(32u, (img.w / 4 + 31) & ~31u);
        for (uint32_t y = 0; y < img.h / 4; y++)
            for (uint32_t x = 0; x < img.w / 4; x++)
            {
                const uint32_t at = Tiled(x, y, pitch);
                if (at + 16 > size)
                    continue;
                Px px[16];
                for (uint32_t i = 0; i < 16; i++)
                    px[i] = img.At(x * 4 + (i & 3), y * 4 + i / 4);
                EncodeBlock(px, data + at);
            }
    }

    Image Half(Image& img)
    {
        Image out(img.w / 2, img.h / 2);
        for (uint32_t y = 0; y < out.h; y++)
            for (uint32_t x = 0; x < out.w; x++)
            {
                const Px &a = img.At(x * 2, y * 2), &b = img.At(x * 2 + 1, y * 2), &c = img.At(x * 2, y * 2 + 1), &d = img.At(x * 2 + 1, y * 2 + 1);
                out.At(x, y) = { (a.r + b.r + c.r + d.r) / 4, (a.g + b.g + c.g + d.g) / 4, (a.b + b.b + c.b + d.b) / 4, (a.a + b.a + c.a + d.a) / 4 };
            }
        return out;
    }

    // ---- Paint ----
    struct Random
    {
        uint32_t s;
        explicit Random(uint32_t seed) : s(seed * 2654435761u + 12345u) {}
        float operator()(float lo, float hi)
        {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return lo + (hi - lo) * float(s & 0xFFFFFF) / float(0x1000000);
        }
    };

    float Step(float lo, float hi, float v)
    {
        const float t = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
        return t * t * (3 - 2 * t);
    }

    float Lattice(int x, int y, uint32_t seed)
    {
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 1274126177u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return float((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
    }
    float Noise(float x, float y, uint32_t seed)
    {
        const float fx = std::floor(x), fy = std::floor(y);
        const int ix = int(fx), iy = int(fy);
        const float u = Step(0, 1, x - fx), v = Step(0, 1, y - fy);
        return (Lattice(ix, iy, seed) * (1 - u) + Lattice(ix + 1, iy, seed) * u) * (1 - v) +
               (Lattice(ix, iy + 1, seed) * (1 - u) + Lattice(ix + 1, iy + 1, seed) * u) * v;
    }
    // About 0.5 on average, lumpy at every size.
    float Clouds(float x, float y, uint32_t seed)
    {
        return Noise(x, y, seed) * 0.5f + Noise(x * 2.1f, y * 2.1f, seed + 1) * 0.27f + Noise(x * 4.3f, y * 4.3f, seed + 2) * 0.15f +
               Noise(x * 9.0f, y * 9.0f, seed + 3) * 0.08f;
    }

    // Blood, cut depth and how much of a wound's rim is here, 0 to 1 each; drawn first, mixed in after.
    struct Layer
    {
        uint32_t w, h;
        std::vector<float> blood, cut, rim;
        Layer(uint32_t w_, uint32_t h_) : w(w_), h(h_), blood(size_t(w_) * h_), cut(blood), rim(blood) {}
        void Max(std::vector<float>& v, int x, int y, float a)
        {
            if (x >= 0 && y >= 0 && x < int(w) && y < int(h) && a > v[size_t(y) * w + x])
                v[size_t(y) * w + x] = std::min(a, 1.0f);
        }
        void Dot(std::vector<float>& v, float cx, float cy, float r, float a = 1.0f)
        {
            for (int y = int(cy - r - 1); y <= int(cy + r + 1); y++)
                for (int x = int(cx - r - 1); x <= int(cx + r + 1); x++)
                    Max(v, x, y, a * std::clamp(r + 0.5f - std::hypot(float(x) - cx, float(y) - cy), 0.0f, 1.0f));
        }
        // A run of blood downwards, thinning out to a drop at its end.
        void Drip(Random& rnd, float x, float y, float length, float r)
        {
            float lean = rnd(-0.12f, 0.12f);
            for (float t = 0; t < length; t += 0.7f)
            {
                lean = std::clamp(lean + rnd(-0.05f, 0.05f), -0.3f, 0.3f);
                x += lean * 0.7f;
                Dot(blood, x, y + t, r * (1.0f - 0.45f * t / length));
            }
            Dot(blood, x, y + length, r * 1.25f);
        }
        void Splatter(Random& rnd, float x, float y, float spread, int drops, float size)
        {
            for (int i = 0; i < drops; i++)
            {
                const float a = rnd(0, 6.2832f), d = spread * std::pow(rnd(0, 1), 0.7f);
                Dot(blood, x + std::cos(a) * d, y + std::sin(a) * d, size * std::pow(rnd(0.15f, 1), 2.0f));
            }
        }
        // An open cut: a dark slit, wide in the middle, with a raw rim, and blood running out of it.
        void Gash(Random& rnd, float cx, float cy, float angle, float length, float width, float runs)
        {
            float ragged = 0.0f;
            const float widest = rnd(-0.35f, 0.35f), bend = rnd(-0.13f, 0.13f), dx = std::cos(angle), dy = std::sin(angle);
            for (float t = -1; t <= 1; t += 0.8f / length)
            {
                ragged = std::clamp(ragged + rnd(-0.45f, 0.45f), -1.6f, 1.6f);
                const float across = bend * length * (t * t - 0.5f) + ragged;
                const float x = cx + dx * t * length / 2 - dy * across, y = cy + dy * t * length / 2 + dx * across;
                const float along = (t - widest) / (t > widest ? 1 - widest : 1 + widest);
                const float half = width * std::pow(std::max(0.0f, 1 - along * along), 0.8f) * rnd(0.8f, 1.1f);
                Dot(cut, x, y, half);
                Dot(rim, x, y, half + width * 0.9f + 1.0f);
                Dot(blood, x, y, half * 0.7f);
                if (rnd(0, 1) < runs * 0.8f / length)
                    Drip(rnd, x, y + half, rnd(0.5f, 2.2f) * length, rnd(0.8f, 1.7f) * std::max(0.8f, width * 0.45f));
            }
        }
    };

    struct Wound { float x, y, angle, length, width, runs; };

    // Places on the body, in 512ths: chest, belly, sides, back (both ends), arms.
    void BodyWounds(Layer& l, Random& rnd, float amount)
    {
        static const Wound kPlaces[] = {
            { 200, 62, 0.45f, 58, 3.2f, 7 },   { 300, 78, -0.5f, 66, 3.4f, 8 },  { 246, 128, 0.12f, 74, 3.6f, 9 },
            { 178, 150, -0.7f, 52, 3.0f, 6 },  { 322, 158, 0.65f, 56, 3.0f, 6 }, { 262, 188, -0.25f, 60, 3.2f, 5 },
            { 118, 118, 0.9f, 48, 2.8f, 5 },   { 396, 122, -0.9f, 48, 2.8f, 5 }, { 40, 70, 0.6f, 62, 3.0f, 6 },
            { 470, 74, -0.55f, 62, 3.0f, 6 },  { 74, 170, -0.3f, 50, 2.8f, 4 },  { 440, 176, 0.35f, 50, 2.8f, 4 },
            { 48, 330, 0.5f, 40, 2.6f, 5 },    { 104, 300, -0.6f, 36, 2.4f, 5 }, { 80, 430, 0.3f, 42, 2.6f, 4 },
            { 160, 320, 0.5f, 38, 2.6f, 5 },   { 214, 300, -0.5f, 38, 2.4f, 5 }, { 196, 430, -0.35f, 42, 2.6f, 4 },
        };
        const float share = 0.45f + 0.55f * amount;
        for (const Wound& w : kPlaces)
        {
            const bool here = rnd(0, 1) < share;
            const float x = w.x + rnd(-14, 14), y = w.y + rnd(-10, 10), angle = w.angle + rnd(-0.35f, 0.35f), size = rnd(0.75f, 1.2f);
            if (here)
                l.Gash(rnd, x, y, angle, w.length * size, w.width * size, w.runs * (0.5f + 0.7f * amount));
        }
    }

    void PaintSkin(Image& img, Kind kind, int variant, float amount)
    {
        const bool relief = kind == Kind::BodyRelief || kind == Kind::FaceRelief || kind == Kind::HeadRelief;
        const bool body = kind == Kind::BodyMask || kind == Kind::BodyRelief, head = kind == Kind::HeadMask || kind == Kind::HeadRelief;
        // The same wounds in the mask and the relief: drawn at one size, from one seed.
        const uint32_t w = head ? 1024 : 512, h = 512;
        Layer l(w, h);
        Random rnd(uint32_t(variant) * 7 + (body ? 1 : head ? 3 : 2));
        const float cx = head ? 512.0f : 246.0f;
        if (body)
            BodyWounds(l, rnd, amount);
        else
        {
            // Forehead, cheeks, nose and jaw, away from the eyes (at about a third of the way down).
            static const Wound kFace[] = { { -46, 118, 0.35f, 46, 2.8f, 7 }, { 40, 108, -0.45f, 52, 3.0f, 8 }, { 2, 92, 0.1f, 40, 2.6f, 6 },
                                           { -66, 236, 0.8f, 46, 2.8f, 5 },  { 66, 230, -0.75f, 48, 2.8f, 5 }, { -44, 338, 0.3f, 34, 2.4f, 4 },
                                           { 44, 344, -0.3f, 34, 2.4f, 4 },  { 6, 214, 1.1f, 26, 2.4f, 3 } };
            for (const Wound& f : kFace)
            {
                const bool here = rnd(0, 1) < 0.4f + 0.6f * amount;
                const float x = cx + f.x + rnd(-8, 8), y = f.y + rnd(-8, 8), angle = f.angle + rnd(-0.3f, 0.3f);
                if (here)
                    l.Gash(rnd, x, y, angle, f.length, f.width, f.runs * (0.5f + 0.6f * amount));
            }
            for (int i = 0; i < int(18 * amount) + 6; i++)
                l.Drip(rnd, cx + rnd(-100, 100), rnd(90, 330), rnd(40, 190), rnd(0.9f, 2.2f));
        }
        if (body)
            for (int i = 0; i < int(46 * amount) + 14; i++)     // down the chest from the face, and down the arms
            {
                const bool arm = i % 3 == 2;
                l.Drip(rnd, arm ? rnd(10, 246) : rnd(110, 396), arm ? rnd(256, 400) : rnd(0, 70), rnd(40, 170), rnd(0.9f, 2.4f));
            }
        for (int i = 0; i < int(30 * amount) + 10; i++)
            l.Splatter(rnd, rnd(0, float(w)), body ? rnd(0, 480) : rnd(60, 420), rnd(12, 46), 26, rnd(1.6f, 4.0f));

        if (relief)
        {
            const uint32_t sx = w / img.w, sy = h / img.h;
            for (uint32_t y = 0; y < img.h; y++)
                for (uint32_t x = 0; x < img.w; x++)
                {
                    auto depth = [&](int ox, int oy) {
                        const uint32_t px = uint32_t(std::clamp(int(x * sx) + ox, 0, int(w) - 1)), py = uint32_t(std::clamp(int(y * sy) + oy, 0, int(h) - 1));
                        const size_t i = size_t(py) * w + px;
                        return l.blood[i] * 0.25f + l.rim[i] * 0.35f - l.cut[i] * 1.3f;
                    };
                    Px& p = img.At(x, y);
                    p.r = std::clamp(p.r - (depth(1, 0) - depth(-1, 0)) * 60.0f, 0.0f, 255.0f);
                    p.g = std::clamp(p.g + (depth(0, 1) - depth(0, -1)) * 60.0f, 0.0f, 255.0f);
                }
            return;
        }
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++)
            {
                const size_t i = size_t(y) * w + x;
                Px& p = img.At(x, y);
                // Smeared all over, streaky downwards, thickest where the runs start.
                const float n = Clouds(float(x) / 34, float(y) / 62, uint32_t(variant) * 31 + 5);
                float reach = 1.0f;
                if (!body)      // the face and neck, not the back of the head
                    reach = Step(1.25f, 0.75f, std::hypot((float(x) - cx) / 165.0f, (float(y) - 250.0f) / 250.0f));
                const float edge = 0.62f - 0.30f * amount;
                float smear = Step(edge, edge + 0.16f, n) * (0.35f + 0.6f * amount) * reach;
                smear *= 0.75f + 0.5f * Noise(float(x) / 3, float(y) / 14, 77);
                // The raw rim keeps clear of the smear, so a cut still reads as one in all that blood.
                const float rim = l.rim[i], cut = l.cut[i];
                float blood = std::max(l.blood[i], std::min(smear, 1.0f) * (1 - 0.75f * rim));
                p.a = std::max(p.a * (1 - 0.5f * rim), blood * 255.0f);
                p.g = std::max(p.g, cut * 255.0f);
                p.r = std::max(p.r, std::max(rim * 235.0f, smear * 120.0f));
                p.b = std::max(p.b, std::max(0.0f, rim - cut) * 70.0f);
            }
    }

    void PaintCanvas(Image& img, int quarter, int level, float amount)
    {
        // One picture over the whole ring, so the quarters meet: 1 top left, 2 top right, 3 bottom right, 4 bottom left.
        const float ox = quarter == 1 || quarter == 2 ? 512.0f : 0.0f, oy = quarter >= 2 ? 512.0f : 0.0f;
        Layer l(img.w, img.h);
        const float much = std::clamp((float(level) - 0.4f) / 2.6f, 0.0f, 1.0f) * (0.6f + 0.4f * amount);
        Random rnd(99);
        for (int i = 0; i < 420; i++)       // the same spots at every level, more of them each time
        {
            const float x = rnd(60, 964) - ox, y = rnd(60, 964) - oy, spread = rnd(8, 60), size = rnd(2, 8), when = rnd(0, 1);
            Random own(uint32_t(i) + 1000);
            if (when < much && x > -80 && y > -80 && x < float(img.w) + 80 && y < float(img.h) + 80)
            {
                l.Splatter(own, x, y, spread, 34, size);
                // Thrown blood: a line of drops, smaller as it goes.
                const float a = own(0, 6.2832f);
                for (float d = 0; d < spread * 2.2f; d += own(3, 9))
                    l.Dot(l.blood, x + std::cos(a) * d, y + std::sin(a) * d, size * 0.5f * (1 - d / (spread * 2.4f)));
            }
        }
        for (uint32_t y = 0; y < img.h; y++)
            for (uint32_t x = 0; x < img.w; x++)
            {
                const float gx = float(x) + ox, gy = float(y) + oy;
                Px& p = img.At(x, y);
                // Pools, spreading out from the middle and the corners as the level goes up.
                const float n = Clouds(gx / 95, gy / 95, 11);
                const float edge = 0.80f - 0.50f * much;
                const float pool = Step(edge, edge + 0.05f, n);
                const float wipe = Step(0.72f - 0.3f * much, 0.95f - 0.3f * much, Clouds(gx / 150 + gy / 400, gy / 26, 23)) * 0.6f * much;
                const float add = std::max({ l.blood[size_t(y) * img.w + x], pool, wipe });
                const float was = p.a / 255.0f, now = std::max(was, add * 0.96f);
                if (add <= 0.004f)
                    continue;
                // Deep red, near black where it's thick, brighter at a pool's edge.
                const float thick = Step(edge, edge + 0.22f, n);
                const float shade = 0.85f + 0.3f * Noise(gx / 7, gy / 7, 41);
                const float mix = std::clamp(add * 1.4f, 0.0f, 1.0f);
                p.r += ((118.0f - 58.0f * thick) * shade - p.r) * mix;
                p.g += (3.0f - p.g) * mix;
                p.b += (4.0f - p.b) * mix;
                p.a = now * 255.0f;
            }
    }
}

const Target* Find(uint64_t hash)
{
    for (const Target& t : kTargets)
        if (t.hash == hash)
            return &t;
    return nullptr;
}

uint64_t Hash(const uint8_t* p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

void Paint(const Target& target, float amount, uint32_t w, uint32_t h, std::vector<uint8_t>& base, std::vector<uint8_t>& mips)
{
    Image img(w, h);
    Decode(base, img);
    if (target.kind == Kind::Canvas)
        PaintCanvas(img, target.variant / 4, target.variant % 4, amount);
    else
        PaintSkin(img, target.kind, target.variant, amount);
    Encode(img, base.data(), base.size());
    // The smaller levels follow each other, each a whole number of 32x32-block tiles. The
    // last ones (16 pixels and under) share a tile and are left alone: they are never seen.
    size_t at = 0;
    while (std::min(img.w, img.h) > 32)
    {
        img = Half(img);
        const size_t size = size_t((img.w / 4 + 31) & ~31u) * ((img.h / 4 + 31) & ~31u) * 16;
        if (at + size > mips.size())
            break;
        Encode(img, mips.data() + at, size);
        at += size;
    }
}

namespace
{
    struct Entry
    {
        const Target* target;
        std::vector<uint8_t> base, mips;    // as the game loaded them
        uint64_t written;                   // checksum of what is there now
        float amount;
    };
    std::mutex s_lock;
    std::unordered_map<uint32_t, Entry> s_entries;

    void Write(uint32_t phys, uint8_t* dst, const std::vector<uint8_t>& src)
    {
        if (!dst || src.empty())
            return;
        PrepareHostWrite(0xA0000000u + phys, uint32_t(src.size()));
        std::memcpy(dst, src.data(), src.size());
    }
}

void TextureSeen(uint32_t phys, uint8_t* data, uint32_t format, uint32_t w, uint32_t h, bool tiled, uint32_t endian,
                 uint32_t mipPhys, uint8_t* mipData, uint32_t mipSize, uint32_t baseSize, float amount)
{
    // DXT5, 512x512, 1024x512 or 512x256.
    if (format != 20 || !tiled || endian != 1 || !data || (w != 512 && w != 1024) || (h != 512 && h != 256) || baseSize != w * h)
        return;
    std::lock_guard lock(s_lock);
    const uint64_t now = Hash(data, baseSize);
    auto it = s_entries.find(phys);
    if (it == s_entries.end() || it->second.written != now)
    {
        const Target* target = Find(now);
        if (!target || amount <= 0.0f)
        {
            if (it != s_entries.end())
                s_entries.erase(it);
            return;
        }
        Entry e{ target, { data, data + baseSize }, {}, now, 0.0f };
        if (mipData && mipSize)
            e.mips.assign(mipData, mipData + mipSize);
        it = s_entries.insert_or_assign(phys, std::move(e)).first;
    }
    Entry& e = it->second;
    if (e.amount == amount)
        return;
    std::vector<uint8_t> base = e.base, mips = e.mips;
    if (amount > 0.0f)
        Paint(*e.target, amount, w, h, base, mips);
    Write(phys, data, base);
    if (mipData && mips.size() == mipSize)
        Write(mipPhys, mipData, mips);
    e.written = Hash(data, baseSize);
    e.amount = amount;
    Log("Gore: %s %s (%08X)", e.target->what, amount > 0.0f ? "repainted" : "put back", phys);
}
}
