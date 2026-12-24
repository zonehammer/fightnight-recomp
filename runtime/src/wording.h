// The game's own messages without the console's names: "Xbox LIVE" is "Online", and
// the console, its hard drive and its storage devices are "device".
//
// All of the game's text is in one database per language (eng_us.db, fre_fr.db and
// ger_de.db in boot.big), Huffman coded. Rewrite() changes a loaded one in memory by
// the find-and-replace rules below; nothing of the game's text is kept here, and the
// player's files are not touched. A message is coded again with the database's own
// codes in the place it already has, so a new one can't be longer than the old one.
//
// No game or runtime headers, so it can be tested on its own against the databases.
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace wet::wording
{
    struct Rule { const char* from; const char* to; };   // in order; "=text" is the whole message

    inline constexpr Rule kEnglish[] = {
        { " to Xbox LIVE and the EA", " Online and to the EA" },
        { "your connection to Xbox LIVE", "your Online connection" },
        { "signed in to Xbox LIVE", "signed in Online" },
        { "The Xbox LIVE Vision", "The camera" },
        { "the Xbox LIVE Vision", "the camera" },
        { "using Xbox LIVE Vision", "using a camera" },
        { "Xbox LIVE Vision", "Camera" },
        { " a Xbox LIVE", " an Online" },
        { "Xbox LIVE", "Online" },
        { "An Xbox 360 Hard Drive", "A device" },
        { "an Xbox 360 Hard Drive", "a device" },
        { "Xbox 360 Hard Drive", "Device" },
        { "Xbox 360 Memory Unit", "Device" },
        { "Xbox 360 storage device", "device" },
        { "Storage Device", "Device" },
        { "storage device", "device" },
        { "Xbox 360 console", "device" },
        { "Xbox 360 Console", "device" },
        { "an Xbox 360 ", "a " },
        { "Xbox 360 ", "" },
        { "Xbox ", "" },
    };

    inline constexpr Rule kFrench[] = {
        { "=Xbox LIVE", "En ligne" },
        { "Xbox LIVE Vision n'est", "La caméra n'est" },
        { "onnecter Xbox LIVE Vision", "onnecter la caméra" },
        { "à Xbox LIVE Vision", "à la caméra" },
        { "Xbox LIVE Vision", "Caméra" },
        { " de Xbox LIVE car", " car" },
        { " de Xbox LIVE et donc", " du mode en ligne et donc" },
        { "sur votre Xbox LIVE", "sur votre compte" },
        { "à Xbox LIVE", "en ligne" },
        { "Xbox LIVE", "en ligne" },
        { "votre console Xbox 360", "votre appareil" },
        { "la même console Xbox 360", "le même appareil" },
        { "cette console Xbox 360", "cet appareil" },
        { "la console Xbox 360", "l'appareil" },
        { "un disque dur Xbox 360", "un périphérique" },
        { "Disque dur Xbox 360", "Périphérique" },
        { "disque dur Xbox 360", "Périphérique" },
        { "carte mémoire Xbox 360", "Périphérique" },
        { "ériphérique de stockage", "ériphérique" },
        { "ériphériques de stockage", "ériphériques" },
        { "ériphérique stockage", "ériphérique" },
        { "à Xbox Guide", "au Guide" },
        { " Xbox 360", "" },
        { " Xbox", "" },
    };

    inline constexpr Rule kGerman[] = {   // "Speichereinheit" stays: it isn't the console's word
        { "dem Xbox LIVE Vision Feature", "dem Kamera-Feature" },
        { "Xbox LIVE Vision", "Kamera" },
        { "bei Xbox LIVE und den EA", "online und bei den EA" },
        { "bei Xbox LIVE", "online" },
        { "in den Ligen über Xbox LIVE", "in den Online-Ligen" },
        { "die Funktionen von Xbox LIVE", "die Online-Funktionen" },
        { "Xbox LIVE Party", "Online-Party" },
        { "Xbox LIVE Mitglied", "Online-Mitglied" },
        { "Xbox LIVE Konto", "Online-Konto" },
        { "Xbox LIVE", "Online" },
        { "deine Xbox 360 Konsole", "dein Gerät" },
        { "derselben Xbox 360 Konsole", "desselben Geräts" },
        { "einer Xbox 360 Konsole", "einem Gerät" },
        { "der Xbox 360 Konsole", "dem Gerät" },
        { "die Xbox 360 Konsole", "das Gerät" },
        { "eine Xbox 360 Festplatte", "ein Gerät" },
        { "Xbox 360 Festplatte", "Gerät" },
        { "Xbox 360 Memory Unit", "Gerät" },
        { "Xbox 360 ", "" },
        { "Xbox ", "" },
    };

    // How much of s from "at" is the text; its spaces may be non-breaking ones. 0: it isn't there.
    inline size_t Matches(const std::string& s, size_t at, const char* text)
    {
        size_t p = at;
        for (; *text; text++)
        {
            if (*text == ' ' && s.compare(p, 2, "\xC2\xA0") == 0)
                p += 2;
            else if (p < s.size() && s[p] == *text)
                p++;
            else
                return 0;
        }
        return p - at;
    }

    // One message by the rules of a language ('f'rench, 'g'erman, else English).
    inline std::string Reword(std::string s, char language)
    {
        const Rule* r = kEnglish;
        size_t n = std::size(kEnglish);
        if (language == 'f')
            r = kFrench, n = std::size(kFrench);
        else if (language == 'g')
            r = kGerman, n = std::size(kGerman);
        for (; n--; r++)
        {
            if (r->from[0] == '=')
            {
                if (s == r->from + 1)
                    return r->to;
                continue;
            }
            for (size_t at = 0; at < s.size();)
            {
                if (const size_t from = Matches(s, at, r->from))
                {
                    s.replace(at, from, r->to);
                    at += std::strlen(r->to);
                }
                else
                    at++;
            }
        }
        return s;
    }

    struct Result { int messages = 0, changed = 0, tooLong = 0; const char* problem = nullptr; };

    // Changes a text database in memory. Leaves anything it doesn't know well alone.
    inline Result Rewrite(uint8_t* d, size_t size, char language,
                          const std::function<void(const std::string&, const std::string&, bool)>& each = {})
    {
        Result out;
        auto u16 = [&](size_t o) { return uint32_t(d[o]) << 8 | d[o + 1]; };
        auto u32 = [&](size_t o) { return u16(o) << 16 | u16(o + 2); };
        auto crc = [&](size_t from, size_t to)
        {
            uint32_t c = 0xFFFFFFFF;
            for (size_t i = from; i < to; i++)
            {
                c ^= uint32_t(d[i]) << 24;
                for (int b = 0; b < 8; b++)
                    c = c & 0x80000000 ? c << 1 ^ 0x04C11DB7 : c << 1;
            }
            return c;
        };
        // One table; 16-byte records: key, text (both offsets into the coded data), a number.
        constexpr size_t kTable = 0x20, kFields = 0x48, kRecords = 0x78, kRecord = 16;
        if (size < 0x100 || u32(0) != 0x44420008 || u32(8) != size || u32(0x10) != 1 || u32(kTable + 8) != kRecord ||
            d[kTable + 0x1C] != 3 || u32(kFields) != 13 || u32(kFields + 16) != 14 || u32(kFields + 20) != 32)
            return out.problem = "not laid out as expected", out;
        const size_t end = size - 4, coded = kRecords + u16(kTable + 0x14) * kRecord;
        const uint32_t records = u16(kTable + 0x16);
        if (coded >= end || records > u16(kTable + 0x14))
            return out.problem = "not laid out as expected", out;
        if (crc(kFields, end) != u32(end))
            return out.problem = "its checksum is not the known kind", out;

        // The code tree: 4 bytes a node, two for each bit: a next node, or 0 and a letter.
        std::string code[256];
        bool good = true;
        std::function<void(uint32_t, const std::string&)> walk = [&](uint32_t node, const std::string& bits)
        {
            if (bits.size() > 40 || coded + node * 4 + 4 > end)
            {
                good = false;
                return;
            }
            for (int b = 0; b < 2; b++)
            {
                const uint8_t* q = d + coded + node * 4 + b * 2;
                if (q[0])
                    walk(q[0], bits + char('0' + b));
                else if (code[q[1]].empty())
                    code[q[1]] = bits + char('0' + b);
            }
        };
        walk(0, "");
        if (!good)
            return out.problem = "its code tree is not readable", out;

        for (uint32_t i = 0; i < records; i++)
        {
            const uint32_t at = u32(kRecords + i * kRecord + 4);
            if (at == 0xFFFFFFFF || at >= end - coded - 2)
                continue;
            size_t p = coded + at;
            const uint32_t length = u16(p);
            const size_t first = p + 2;
            p = first;
            std::string text;
            for (uint32_t node = 0; text.size() < length && p < end; p++)
                for (int b = 7; b >= 0 && text.size() < length; b--)
                {
                    const uint8_t* q = d + coded + node * 4 + (d[p] >> b & 1) * 2;
                    node = q[0];
                    if (!node)
                        text.push_back(char(q[1]));
                }
            if (text.size() != length)
                continue;
            out.messages++;
            const std::string now = Reword(text, language);
            if (now == text)
                continue;
            std::string bits;
            bool fits = true;
            for (unsigned char c : now)
            {
                fits = fits && !code[c].empty();
                bits += code[c];
            }
            fits = fits && (bits.size() + 7) / 8 <= p - first;
            if (each)
                each(text, now, fits);
            if (!fits)
            {
                out.tooLong++;
                continue;
            }
            d[first - 2] = uint8_t(now.size() >> 8);
            d[first - 1] = uint8_t(now.size());
            std::memset(d + first, 0, p - first);
            for (size_t b = 0; b < bits.size(); b++)
                if (bits[b] == '1')
                    d[first + b / 8] |= uint8_t(0x80 >> b % 8);
            out.changed++;
        }
        const uint32_t sum = crc(kFields, end);
        for (int b = 0; b < 4; b++)
            d[end + b] = uint8_t(sum >> (24 - 8 * b));
        return out;
    }
}
