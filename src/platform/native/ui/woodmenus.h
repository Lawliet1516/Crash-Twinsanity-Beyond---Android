#pragma once

// The game's menus drawn anew (OptionWoodMenus; they were planks first, whence the names): the start's on two discs of sea water
// (seamenu.inl), the pause's on a slab of stone (stonemenu.inl), in the title's 3D letters, moving. The game draws its menus as ever
// but for what's told here in place of being drawn (its texts, the blue rings behind them); what's told in a frame is drawn over the
// picture, under the settings' overlay
#include "common.h"

#include <string>
#include <vector>

class MenuPage;
class Widget;
struct MenuItem;

namespace NativeUi
{
struct WoodRow
{
    const MenuPage* page;
    MenuItem* item;
    // Its text, and one at its right end (a save's share done and time; empty: the text in the middle)
    std::string text;
    std::string right;
    bool selected;
    bool shown;
    // A save's: to one side of the post, the next to the other, its two texts one over the other
    bool slot = false;
};

// Whether the option is on and its pieces are there
bool WoodMenus();
// The UI's drawing begins, and ends (what was told is laid out and moved on)
void WoodBegin();
void WoodEnd();
// Whether a page's rows go on wood (not the pages over pictures: the levels, the gallery), and a row of it
bool WoodTakes(const MenuPage* page);
void WoodAdd(const WoodRow& row);
// A label's text, when it's one of the menus' messages or titles: whether it was taken
bool WoodText(const Widget* label, const char* text);
// Whether a ring widget is the menus' background, left out while there's wood
bool WoodHides(const Widget* ring);
// The title's logo and the loading screen's, the player's new one in their place: whether it was taken
bool WoodLogo(const Widget* sprite);
}
