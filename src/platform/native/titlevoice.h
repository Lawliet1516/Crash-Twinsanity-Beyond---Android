#pragma once

namespace Native
{
// The title's logo's animation as it comes in (the beach's 0x4A9; 0x4AA is its rest)
constexpr unsigned TitleLogoEntrance = 0x4A9;
// Called as it starts (titlevoice.cpp)
void PlayTitleVoice();
// While the title loads
void PrepareTitleVoice();
}
