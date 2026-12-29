#include "water.h"

#include "ui/nativeui.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace NativeWater
{
namespace
{
// The sea's models: the island's, the totem's and its river's, the battleship's, the lab's and the iceberg's
constexpr u32 SeaModels[] = {0xAC6A6C5C, 0x35DAA413, 0x24710943, 0x47F14711, 0x981E3BF0, 0x66DDE911, 0x4A9BA7C4, 0x3B4A677B,
                             0x6E4F5599, 0xFE694E94, 0x83248216, 0xF2FC8B5B, 0x8839252E, 0xA0257F62, 0x8A4836B9, 0x846D2F79, 0xF5906D4C};

// The blues their water's vertexes have (what else those models are, sand and rock, has others)
struct Blue
{
    u8 red;
    u8 green;
    u8 blue;
};
constexpr Blue SeaBlues[] = {{0, 107, 255}, {128, 216, 255}, {127, 217, 255}, {0, 86, 204}, {127, 181, 255}, {128, 180, 255}, {94, 225, 255}};

// The unpack of the vertexes' texture coordinates: four words each, their colours the words' lowest bytes
constexpr u32 UnpackFourWords = 0x6C;
constexpr u32 CoordinatesPlace = 4;

bool NewLook()
{
    static const bool there = std::getenv("TWIN_WATER") != nullptr;
    return there && NativeUi::IsOn(NativeUi::OptionTexturePack);
}

void Whiten(u8* vertexes, u32 count)
{
    for (u32 i = 0; i < count; i++)
    {
        u8* vertex = vertexes + i * size_t{16};
        const bool sea = std::any_of(std::begin(SeaBlues), std::end(SeaBlues), [vertex](const Blue& blue) {
            return vertex[0] == blue.red && vertex[4] == blue.green && vertex[8] == blue.blue;
        });
        if (sea)
        {
            vertex[0] = vertex[8];
            vertex[4] = vertex[8];
        }
    }
}
}

void ModelRead(u32 model, u8* packet, u32 size)
{
    if (std::find(std::begin(SeaModels), std::end(SeaModels), model) == std::end(SeaModels) || !NewLook())
    {
        return;
    }

    for (u32 at = 0; at + 4 <= size;)
    {
        u32 code;
        std::memcpy(&code, packet + at, sizeof(code));
        at += 4;
        const u32 command = code >> 24 & 0x7F;
        const u32 number = code >> 16 & 0xFF;
        const u32 immediate = code & 0xFFFF;
        if (command >= 0x60)
        {
            // An unpack: its data, whole words
            const u32 fields = (command >> 2 & 3) + 1;
            const u32 half = command & 3;
            const u32 bits = fields == 4 && half == 3 ? 16 : (32u >> half) * fields;
            const u32 bytes = (number * bits + 31) / 32 * 4;
            if (command == UnpackFourWords && (immediate & 0x3FF) == CoordinatesPlace && at + bytes <= size)
            {
                Whiten(packet + at, number);
            }

            at += bytes;
        }
        else if (command == 0x50 || command == 0x51)
        {
            at += immediate * 16;
        }
        else if (command == 0x4A)
        {
            at += number * 8;
        }
        else if (command == 0x20)
        {
            at += 4;
        }
        else if (command == 0x30 || command == 0x31)
        {
            at += 16;
        }
    }
}
}
