#pragma once

// The characters' heads for the pause menu's stone (stonemenu.cpp), read out of the game's icons (StartUp\Icons.psm) as they're
// loaded: the game's art stays on the player's disc
#include "common.h"

#include <cstddef>
#include <vector>

namespace NativeUi
{
// The first COUNT icons as 64 by 64 RGBA (red in the low byte, top row first); false when the file isn't as it's known
bool DecodeHeads(const u8* file, size_t size, std::vector<u32>* heads, u32 count);
// The icons read by the game: their heads kept (woodmenus.cpp)
void ReadMenuHeads(const u8* file, size_t size);
}
