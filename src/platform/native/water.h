#pragma once

// The sea's new look (the app's own textures, android/water, over the disc's by the texture pack: graphics/hw/replace.h). The disc
// colours the sea's vertexes blue, with no red at all, which would turn any texture blue again: they're made as light and grey
#include "common.h"

namespace NativeWater
{
// A model's packet read (its VIF codes): the sea's vertexes' colours changed when the model's one of the sea's and the new look is on
void ModelRead(u32 model, u8* packet, u32 size);
}
