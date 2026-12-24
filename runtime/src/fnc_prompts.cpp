// Fight Night Champion's button prompts, matched to the controller (or the keyboard).
//
// The menus, tutorials and overlays all take their buttons from one folder on the disc
// (fe.big, external/ion_sports07/platform/proxy/art: a, lb, ras_ud, dpad_lr ...), and so
// does text: "Press ^RT^ to block" shows the picture for RT. Each is a small DXT5 texture
// of its own. They are known by their checksums (fnc_prompt_art.h) and redrawn in guest
// memory as a draw first reads them (Xenia's WetCheckTextures). The game's own picture is
// kept, so they change over at once when a controller is plugged in or out or the option
// is changed.
//
// The controls screens show a big Xbox 360 controller; with PlayStation prompts its four
// buttons get their symbols. EA left the PlayStation 3 version of that screen and of the
// manual on the disc too, but the PS3 game had the shoulder buttons the other way round
// (lean on L1, push on L2), so they would name the wrong buttons here.
#include "game.h"
#include "fnc_prompt_art.h"
#include "log.h"
#include "memory.h"
#include "options.h"

#include <mutex>
#include <unordered_map>

namespace wet::prompts
{
    int WantedArtIndex();
    bool KeyboardLabelFor(prompt_art::Symbol sym, prompt_art::Label& label);
    std::string KeyFor(const char* action);
}

#if GAME_FNC
namespace wet::fnc_prompts
{
namespace
{
    using prompt_art::Rgba;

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

    uint64_t Fnv(const uint8_t* p, size_t n)
    {
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t i = 0; i < n; i++)
            h = (h ^ p[i]) * 0x100000001b3ull;
        return h;
    }

    struct Entry
    {
        const fnc_prompt_art::Icon* icon = nullptr;
        const fnc_prompt_art::Diagram* diagram = nullptr;
        std::vector<uint8_t> original;      // as the game loaded it
        uint64_t written = 0;               // checksum of what is there now
        int art = 0;
    };
    std::mutex s_lock;
    std::unordered_map<uint32_t, Entry> s_entries;  // physical address

    std::vector<Rgba> Decode(const std::vector<uint8_t>& data, uint32_t w, uint32_t h, uint32_t pitch)
    {
        const uint32_t bw = w / 4, bh = h / 4;
        std::vector<uint8_t> linear(size_t(bw) * bh * 16);
        for (uint32_t y = 0; y < bh; y++)
            for (uint32_t x = 0; x < bw; x++)
                if (const uint32_t at = Tiled(x, y, pitch); at + 16 <= data.size())
                    for (uint32_t i = 0; i < 16; i++)
                        linear[(size_t(y) * bw + x) * 16 + i] = data[at + (i ^ 1)];
        std::vector<Rgba> px(size_t(w) * h);
        prompt_art::DecodeDxt5(linear.data(), int(w), int(h), px.data());
        return px;
    }

    void Encode(const std::vector<Rgba>& px, uint32_t w, uint32_t h, uint32_t pitch, std::vector<uint8_t>& data)
    {
        const uint32_t bw = w / 4, bh = h / 4;
        std::vector<uint8_t> linear(size_t(bw) * bh * 16);
        prompt_art::EncodeDxt5(px.data(), int(w), int(h), linear.data());
        for (uint32_t y = 0; y < bh; y++)
            for (uint32_t x = 0; x < bw; x++)
                if (const uint32_t at = Tiled(x, y, pitch); at + 16 <= data.size())
                    for (uint32_t i = 0; i < 16; i++)
                        data[at + (i ^ 1)] = linear[(size_t(y) * bw + x) * 16 + i];
    }

    // art: 1 = PlayStation, 2 = keyboard / mouse. False: leave the game's own.
    bool Draw(const Entry& e, int art, uint32_t w, uint32_t h, uint32_t pitch, std::vector<uint8_t>& data)
    {
        std::vector<Rgba> px;
        if (e.diagram)
        {
            if (art != 1)
                return false;
            px = Decode(e.original, w, h, pitch);
            fnc_prompt_art::PlayStationDiagram(*e.diagram, px);
        }
        else if (art == 1)
        {
            if (!fnc_prompt_art::PlayStation(*e.icon, px))
                return false;
        }
        else
        {
            const std::array<std::string, 4> move = { prompts::KeyFor("move_up"), prompts::KeyFor("move_left"), prompts::KeyFor("move_down"),
                                                      prompts::KeyFor("move_right") };
            if (!fnc_prompt_art::Keyboard(*e.icon, prompts::KeyboardLabelFor, move, options::MouseAim(), px))
                return false;
        }
        Encode(px, w, h, pitch, data);
        return true;
    }
}

// 0 = the game's own, 1 = PlayStation, 2 = keyboard / mouse with a mark for the keys
// they are bound to in the higher bits, so the icons follow those too.
int Wanted()
{
    const int art = prompts::WantedArtIndex();
    if (art != 2)
        return art;
    std::string all = options::MouseAim() ? "mouse" : "keys";
    for (const char* action : { "move_up", "move_left", "move_down", "move_right", "a", "b", "x", "y", "lb", "rb", "lt", "rt", "lthumb", "rthumb",
                                "start", "back", "dpad_up", "dpad_left", "dpad_down", "dpad_right" })
        all += "," + prompts::KeyFor(action);
    for (int i = 0; i < 5; i++)
        all += "," + options::MouseBinding(i);
    return 2 | int(Fnv(reinterpret_cast<const uint8_t*>(all.data()), all.size()) & 0x3FFFFFF) << 2;
}

void TextureSeen(uint32_t phys, uint8_t* data, uint32_t format, uint32_t w, uint32_t h, bool tiled, uint32_t endian,
                 uint32_t pitch, uint32_t baseSize, int wanted)
{
    // DXT5; the icons are 32 to 64 pixels, the controller 448 or 464 wide.
    const bool small = w <= 64 && h <= 52;
    if (format != 20 || !tiled || endian != 1 || !data || (!small && w != 464 && w != 448) || baseSize < 0x4000 || baseSize > 0x40000)
        return;
    std::lock_guard lock(s_lock);
    const uint64_t now = Fnv(data, baseSize);
    auto it = s_entries.find(phys);
    if (it == s_entries.end() || it->second.written != now)
    {
        Entry e;
        if (small)
        {
            for (auto& icon : fnc_prompt_art::Icons())
                if (icon.hash == now && icon.w == int(w) && icon.h == int(h))
                    e.icon = &icon;
        }
        else
            for (auto& d : fnc_prompt_art::kDiagrams)
                if (d.hash == now && d.w == int(w) && d.h == int(h))
                    e.diagram = &d;
        if (!e.icon && !e.diagram)
        {
            if (it != s_entries.end())
                s_entries.erase(it);    // something else is there now
            return;
        }
        e.original.assign(data, data + baseSize);
        e.written = now;
        it = s_entries.insert_or_assign(phys, std::move(e)).first;
    }
    Entry& e = it->second;
    if (e.art == wanted)
        return;
    const int art = wanted & 3;
    std::vector<uint8_t> out = e.original;
    const bool drawn = art != 0 && Draw(e, art, w, h, pitch, out);
    PrepareHostWrite(0xA0000000u + phys, baseSize);
    std::memcpy(data, out.data(), out.size());
    e.written = Fnv(data, baseSize);
    e.art = wanted;
    static int s_logged = 0;
    if (s_logged++ < 60)
        Log("Prompts: %s at %08X now %s", e.icon ? e.icon->name : "the controller picture", phys,
            !drawn ? "as the game has it" : art == 1 ? "PlayStation" : "keyboard / mouse");
}
}
#endif
