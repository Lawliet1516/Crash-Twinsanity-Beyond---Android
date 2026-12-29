#include "ui/menuheads.h"

#include <algorithm>
#include <cstring>

namespace NativeUi
{
namespace
{
constexpr s32 Side = 64;
// An icon in the file: the texture's and the material's IDs, the texture's size, its header (0x60 bytes and 0x20 of the tools')
// and its upload: a page of the GS's memory sent as 32-bit pixels, 64 by 32
constexpr size_t IdsSize = 12;
constexpr size_t HeaderSize = 0x80;
constexpr size_t PageSize = 0x2000;
constexpr u8 Indexed = 0x13;

// Where the GS keeps a 32-bit pixel of a page (words) and an 8-bit one (bytes)
size_t WordOf(s32 x, s32 y)
{
    static constexpr u8 Blocks[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23}, {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
    static constexpr u8 Column[16] = {0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15};
    return Blocks[y / 8][x / 8] * size_t{64} + static_cast<size_t>(y % 8 / 2 * 16 + Column[y % 2 * 8 + x % 8]);
}

size_t ByteOf(s32 x, s32 y)
{
    static constexpr u8 Blocks[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23}, {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
    static constexpr u8 Column[16] = {0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15};
    const s32 by = y % 16;
    const s32 bx = x % 16;
    const s32 row = ((by & ~3) >> 1) + (by & 1);
    const s32 across = (bx + ((by + 2) >> 2 & 1) * 4) & 7;
    const s32 byte = (by >> 1 & 1) + (bx >> 2 & 2);
    return (Blocks[y / 16][x / 16] * size_t{64} + static_cast<size_t>(row / 2 * 16 + Column[row % 2 * 8 + across])) * 4 + static_cast<size_t>(byte);
}

u32 Word(const u8* at)
{
    u32 value;
    std::memcpy(&value, at, sizeof(value));
    return value;
}
}

bool DecodeHeads(const u8* file, size_t size, std::vector<u32>* heads, u32 count)
{
    size_t at = 0;
    for (u32 head = 0; head < count; head++)
    {
        // (The material between two textures is as long as its shader: the next texture is looked for)
        const u8* texture = nullptr;
        for (; at + IdsSize + HeaderSize + PageSize <= size; at++)
        {
            const u8* header = file + at + IdsSize;
            const u32 length = Word(file + at + 8);
            if (length >= HeaderSize + PageSize && length < HeaderSize + PageSize + 0x100 && at + IdsSize + length <= size && header[4] == 6 &&
                header[5] == 0 && header[6] == 6 && header[7] == 0 && header[8] == 1 && header[9] == Indexed && header[10] == 0)
            {
                texture = header;
                at += IdsSize + length;
                break;
            }
        }

        if (texture == nullptr)
        {
            return false;
        }

        // (The upload's packet ends with the page)
        const u8* sent = file + at - PageSize;
        u8 page[PageSize];
        for (s32 y = 0; y < 32; y++)
        {
            for (s32 x = 0; x < 64; x++)
            {
                std::memcpy(page + WordOf(x, y) * 4, sent + (static_cast<size_t>(y) * 64 + static_cast<size_t>(x)) * 4, 4);
            }
        }

        const u32 paletteBlock = Word(texture + 0x48);
        if (paletteBlock > 28)
        {
            return false;
        }

        // The palette's 16 by 16 pixels, its rows of eight in the GS's order; 128 is the whole of the alpha
        u32 palette[256];
        for (u32 i = 0; i < 256; i++)
        {
            const u32 index = (i & ~0x18u) | (i & 8) << 1 | (i & 16) >> 1;
            const s32 x = static_cast<s32>(i % 16);
            const s32 y = static_cast<s32>(i / 16);
            const size_t block = paletteBlock + static_cast<size_t>(y / 8 * 2 + x / 8);
            const u32 colour = Word(page + (block * 64 + WordOf(x % 8, y % 8)) * 4);
            palette[index] = (colour & 0xFFFFFF) | std::min(255u, (colour >> 24) * 2) << 24;
        }

        heads[head].resize(static_cast<size_t>(Side) * Side);
        for (s32 y = 0; y < Side; y++)
        {
            for (s32 x = 0; x < Side; x++)
            {
                // (Kept bottom row first, 128 the whole of a colour)
                const u32 colour = palette[page[ByteOf(x, Side - 1 - y)]];
                u32 whole = colour & 0xFF000000;
                for (u32 shift = 0; shift < 24; shift += 8)
                {
                    whole |= std::min(255u, (colour >> shift & 0xFF) * 2) << shift;
                }

                heads[head][static_cast<size_t>(y) * Side + static_cast<size_t>(x)] = whole;
            }
        }
    }

    return true;
}
}
