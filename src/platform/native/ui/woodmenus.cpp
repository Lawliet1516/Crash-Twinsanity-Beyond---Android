#include "ui/woodmenus.h"

#include "native.h"
#include "ui/menuheads.h"
#include "ui/nativeui.h"
#include "ui/overlayinternal.h"

#include "game/gamecontroller.h"
#include "game/menus.h"
#include "game/oleg.h"
#include "game/olegpages.h"
#include "game/widgets.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "../../../../native/third_party/stb/stb_truetype.h"

namespace NativeUi
{
namespace
{
using Command = OverlayFrame::Command;
constexpr f32 Middle = ReferenceWidth * 0.5f;
constexpr f32 Degrees = 3.14159265f / 180.0f;

// --------------------------------------------------------------------------------------------------------------- the pictures
// (1.5 pixels a reference pixel, 28 of margin: tools' export; read on a thread of their own, Prepare, and only read once they're
// all there; the presenter's thread makes their textures)
constexpr f32 ArtScale = 1.5f;
constexpr f32 Margin = 28.0f;
// (Never destroyed: the thread may outlive the game's)
std::map<std::string, SpriteArt>& g_Pieces = *new std::map<std::string, SpriteArt>;
std::atomic<bool> g_Ready = false;

bool LoadPieces()
{
    static int loaded = -1;
    if (loaded >= 0)
    {
        return loaded != 0;
    }

    loaded = 0;
    const char* folder = std::getenv("TWIN_WOOD_MENUS");
    if (folder == nullptr || folder[0] == '\0')
    {
        return false;
    }

    for (const char* name : {"marfundo", "marfrente", "menorfundo", "menorfrente", "gota", "gotaouro", "onda", "bolha", "anel", "logo", "folha0",
                             "folha1", "pedra", "pedratitulo", "bloco0", "bloco1", "bloco2", "blocoouro", "brilhopedra", "rodela", "cela", "wumpa",
                             "chave", "cristal", "poeira", "lasca", "estrela", "gemavazia", "gema0", "gema1", "gema2", "gema3", "gema4", "gema5"})
    {
        const std::string path = std::string(folder) + "/" + name + ".png";
        SDL_Surface* read = SDL_LoadPNG(path.c_str());
        SDL_Surface* surface = read != nullptr ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(read);
        if (surface == nullptr)
        {
            Native::Log("menus: the picture %s not read: %s", name, SDL_GetError());
            return false;
        }

        auto pixels = std::make_shared<SpritePixels>();
        pixels->key = name;
        pixels->width = surface->w;
        pixels->height = surface->h;
        pixels->pixels.resize(static_cast<size_t>(surface->w) * static_cast<size_t>(surface->h));
        for (int y = 0; y < surface->h; y++)
        {
            std::memcpy(&pixels->pixels[static_cast<size_t>(y) * surface->w],
                        static_cast<const u8*>(surface->pixels) + static_cast<size_t>(y) * surface->pitch,
                        static_cast<size_t>(surface->w) * 4);
        }

        SDL_DestroySurface(surface);
        g_Pieces[name] = pixels;
    }

    loaded = 1;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------- the letters
// The title's letters: the face a gradient with a shine, its side below it, a dark edge round both
struct LetterStyle
{
    u32 top;
    u32 bottom;
    u32 side;
    u32 edge;
    f32 depth;
};
constexpr LetterStyle Styles[] = {
    // The rows', the one selected's, the titles', and the rows' that can't be picked
    {0xffc24a, 0xf0501a, 0x7a1a06, 0x1c0a1e, 0.075f},
    {0xffffff, 0xfff3a0, 0xd06a00, 0x3a1400, 0.10f},
    {0xfff64a, 0xffd200, 0xb86a00, 0x3a1a00, 0.09f},
    {0xc49a72, 0x9a5a3e, 0x4a2018, 0x1c0a1e, 0.04f},
    // The stone's (stonemenu.inl): the blocks', the one selected's, and those that can't be picked
    {0xffffff, 0xe2e8dc, 0x39443f, 0x141a18, 0.065f},
    {0xffffff, 0xfff2c0, 0xb83a00, 0x3a1000, 0.10f},
    {0xa4aca4, 0x868f88, 0x2b332f, 0x141a18, 0.04f},
    // The sea's messages and saves (seamenu.inl)
    {0xffffff, 0xd8f6ff, 0x0a5a86, 0x04233c, 0.07f},
};
enum Style : u32
{
    StyleRow,
    StyleSelected,
    StyleTitle,
    StyleOff,
    StyleStone,
    StyleStoneSelected,
    StyleStoneOff,
    StyleMessage,
};
constexpr s32 LetterPixels = 132;

struct Letter
{
    SpriteArt art;
    // In ems: the picture's place from the pen on the line's middle, its size, and the pen's step
    f32 x;
    f32 y;
    f32 width;
    f32 height;
    f32 advance;
};

Letter MakeLetter(char32_t code, u32 styleIndex)
{
    Letter letter = {};
    const stbtt_fontinfo* font = OverlayFontInfo(OverlayFont::Display);
    if (font == nullptr)
    {
        return letter;
    }

    const LetterStyle& style = Styles[styleIndex];
    const f32 em = static_cast<f32>(LetterPixels);
    const f32 scale = stbtt_ScaleForMappingEmToPixels(font, em);
    int advance = 0;
    int bearing = 0;
    stbtt_GetCodepointHMetrics(font, static_cast<int>(code), &advance, &bearing);
    letter.advance = static_cast<f32>(advance) * scale / em;
    constexpr int Pad = 14;
    constexpr f32 Edge = 9.0f;
    constexpr f32 Falloff = 9.0f;
    int width = 0;
    int height = 0;
    int left = 0;
    int top = 0;
    unsigned char* field =
        stbtt_GetCodepointSDF(font, scale, static_cast<int>(code), Pad, 128, Falloff, &width, &height, &left, &top);
    if (field == nullptr)
    {
        return letter;
    }

    // How much of a pixel is within DISTANCE pixels of the glyph
    auto inside = [&](int x, int y, f32 distance) {
        const f32 value = x < 0 || y < 0 || x >= width || y >= height ? 0.0f : static_cast<f32>(field[y * width + x]);
        return std::clamp((value - 128.0f) / Falloff + distance + 0.5f, 0.0f, 1.0f);
    };
    const int depth = static_cast<int>(std::lround(style.depth * em));
    const int outWidth = width + depth / 2;
    const int outHeight = height + depth;
    auto art = std::make_shared<SpritePixels>();
    art->key = "letter " + std::to_string(static_cast<u32>(code)) + " " + std::to_string(styleIndex);
    art->width = outWidth;
    art->height = outHeight;
    art->pixels.resize(static_cast<size_t>(outWidth) * static_cast<size_t>(outHeight));
    auto part = [](u32 colour, int shift) { return static_cast<f32>(colour >> shift & 0xFF); };
    // (The face's gradient over the capitals' height)
    const f32 capital = 0.72f * em;
    const f32 faceTop = static_cast<f32>(-top) - capital;
    for (int y = 0; y < outHeight; y++)
    {
        const f32 down = std::clamp((static_cast<f32>(y) - faceTop) / capital, 0.0f, 1.0f);
        for (int x = 0; x < outWidth; x++)
        {
            f32 edge = 0.0f;
            f32 side = 0.0f;
            for (int d = 0; d <= depth; d++)
            {
                const int sx = x - d * 35 / 100;
                edge = std::max(edge, inside(sx, y - d, Edge));
                side = d == 0 ? side : std::max(side, inside(sx, y - d, 0.0f));
            }

            const f32 face = inside(x, y, 0.0f);
            const f32 shine = std::clamp(face - inside(x - 2, y - 4, 0.0f), 0.0f, 1.0f) * 0.85f;
            f32 colour[3];
            for (int c = 0; c < 3; c++)
            {
                const int shift = 16 - 8 * c;
                f32 value = part(style.edge, shift);
                value += (part(style.side, shift) - value) * side;
                const f32 own = part(style.top, shift) + (part(style.bottom, shift) - part(style.top, shift)) * down;
                value += (own - value) * face;
                value += (255.0f - value) * shine;
                colour[c] = value;
            }

            art->pixels[static_cast<size_t>(y) * outWidth + x] =
                static_cast<u32>(colour[0]) | static_cast<u32>(colour[1]) << 8 | static_cast<u32>(colour[2]) << 16 |
                static_cast<u32>(edge * 255.0f) << 24;
        }
    }

    stbtt_FreeSDF(field, nullptr);
    letter.art = art;
    letter.width = static_cast<f32>(outWidth) / em;
    letter.height = static_cast<f32>(outHeight) / em;
    letter.x = static_cast<f32>(left) / em;
    // (The line's middle: half the capitals above the baseline)
    letter.y = (static_cast<f32>(top) + capital * 0.5f) / em;
    return letter;
}

// The letters made, the game's thread's and Prepare's (not the function's own statics: the build makes those without a lock)
std::map<std::pair<char32_t, u32>, Letter>& g_Letters = *new std::map<std::pair<char32_t, u32>, Letter>;
std::mutex& g_LettersLock = *new std::mutex;

// (Made outside the lock: a letter takes milliseconds, and the game's thread mustn't wait for those the other one makes)
const Letter& LetterFor(char32_t code, u32 styleIndex)
{
    const std::pair<char32_t, u32> key = {code, styleIndex};
    {
        std::lock_guard<std::mutex> held(g_LettersLock);
        const auto found = g_Letters.find(key);
        if (found != g_Letters.end())
        {
            return found->second;
        }
    }

    Letter letter = MakeLetter(code, styleIndex);
    std::lock_guard<std::mutex> held(g_LettersLock);
    return g_Letters.try_emplace(key, std::move(letter)).first->second;
}

f32 TextWidth(const std::u32string& text, u32 style)
{
    f32 width = 0.0f;
    for (char32_t code : text)
    {
        width += LetterFor(code, style).advance;
    }

    return width;
}

// ------------------------------------------------------------------------------------------------------------------ a drawing
// Something turned and scaled about a point: what's given in its own space (from that point) put on the screen
struct Frame
{
    f32 x;
    f32 y;
    f32 angle;
    f32 scale;
    f32 alpha;
};

struct Drawing
{
    std::vector<Command> commands;

    void Sprite(const Frame& f, const SpriteArt& art, f32 x, f32 y, f32 width, f32 height, f32 u0 = 0.0f, f32 u1 = 1.0f,
                f32 light = 1.0f, f32 turn = 0.0f, f32 v0 = 0.0f, f32 v1 = 1.0f)
    {
        if (art == nullptr || f.alpha <= 0.0f)
        {
            return;
        }

        // (Its middle, turned about the frame's point)
        const f32 mx = (x + width * 0.5f) * f.scale;
        const f32 my = (y + height * 0.5f) * f.scale;
        const f32 c = std::cos(f.angle);
        const f32 s = std::sin(f.angle);
        Command command{};
        command.kind = CommandKind::Sprite;
        command.art = art;
        command.x = f.x + mx * c - my * s;
        command.y = f.y + mx * s + my * c;
        command.width = width * f.scale;
        command.height = height * f.scale;
        command.angle = f.angle + turn;
        command.u0 = u0;
        command.u1 = u1;
        command.v0 = v0;
        command.v1 = v1;
        command.light = light;
        command.alpha = std::min(f.alpha, 1.0f);
        commands.push_back(std::move(command));
    }

    // A piece as it is, its own top left (without the margin) at a place
    void Piece(const Frame& f, const char* name, f32 x, f32 y, f32 light = 1.0f)
    {
        const SpriteArt& art = g_Pieces[name];
        Sprite(f, art, x - Margin, y - Margin, static_cast<f32>(art->width) / ArtScale, static_cast<f32>(art->height) / ArtScale, 0.0f,
               1.0f, light);
    }

    // A plank's piece made as long and high as asked round the frame's point: its ends kept, its middle stretched
    void Plank(const Frame& f, const char* name, f32 length, f32 height, bool flipped, f32 light = 1.0f)
    {
        const SpriteArt& art = g_Pieces[name];
        const f32 whole = static_cast<f32>(art->width) / ArtScale;
        const f32 tall = static_cast<f32>(art->height) / ArtScale;
        const f32 grow = height / (tall - 2.0f * Margin);
        const f32 leftEnd = Margin + 40.0f;
        const f32 rightEnd = Margin + 74.0f;
        const f32 total = length + 2.0f * Margin * grow;
        // (The parts overlap a little, but where that would show through)
        const f32 overlap = f.alpha < 1.0f ? 0.0f : 0.6f;
        const f32 lengths[3] = {leftEnd * grow, total - (leftEnd + rightEnd) * grow, rightEnd * grow};
        const f32 cuts[4] = {0.0f, leftEnd / whole, 1.0f - rightEnd / whole, 1.0f};
        f32 at = -total * 0.5f;
        for (int i = 0; i < 3; i++)
        {
            const f32 x = flipped ? -at - lengths[i] : at;
            Sprite(f, art, x, -tall * grow * 0.5f, lengths[i] + overlap, tall * grow, flipped ? cuts[i + 1] : cuts[i],
                   flipped ? cuts[i] : cuts[i + 1], light);
            at += lengths[i];
        }
    }

    // A text's letters from a left place or round one, its line's middle at y; WAVE: each bobbing in turn
    void Text(const Frame& f, const std::u32string& text, u32 style, f32 size, f32 x, f32 y, f32 align, f32 wave, f32 time)
    {
        const f32 left = x - TextWidth(text, style) * size * align;
        for (int pass = 0; pass < 2; pass++)
        {
            f32 pen = left;
            int index = 0;
            for (char32_t code : text)
            {
                const Letter& letter = LetterFor(code, style);
                if (letter.art != nullptr)
                {
                    const f32 phase = time * 5.0f - static_cast<f32>(index) * 0.55f;
                    const f32 lift = wave * std::max(0.0f, std::sin(phase)) * size * 0.13f;
                    const f32 turn = wave * std::sin(phase + 0.8f) * 4.0f * Degrees;
                    Frame own = f;
                    f32 drop = 0.0f;
                    if (pass == 0)
                    {
                        own.alpha *= 0.4f;
                        drop = size * 0.09f + lift * 0.6f;
                    }

                    Sprite(own, letter.art, pen + letter.x * size, y + letter.y * size - lift + drop, letter.width * size,
                           letter.height * size, 0.0f, 1.0f, pass == 0 ? 0.0f : 1.0f, turn);
                }

                pen += letter.advance * size;
                index++;
            }
        }
    }
};

// ------------------------------------------------------------------------------------------------------------------ the scene
// The wind on something, -1 to 1: gusts that come and go, never twice the same (sines whose times don't meet)
f32 Wind(f32 time, f32 seed)
{
    const f32 gust = 0.55f + 0.45f * std::sin(time * 0.23f + seed * 2.7f) * std::sin(time * 0.37f + seed);
    return gust * (0.55f * std::sin(time * 1.07f + seed * 1.9f) + 0.30f * std::sin(time * 1.73f + seed * 4.1f) +
                   0.15f * std::sin(time * 3.11f + seed * 0.7f));
}

// A number of its own for each thing, 0 to 1
f32 Chance(u32 seed)
{
    const f32 value = std::sin(static_cast<f32>(seed) * 12.9898f + 4.1f) * 43758.5453f;
    return value - std::floor(value);
}

// A value pulled to where it's asked to be, past it and back
struct Spring
{
    f32 value = 0.0f;
    f32 speed = 0.0f;

    void Step(f32 target, f32 stiffness, f32 damping, f32 seconds)
    {
        // (Short steps: a slow picture mustn't throw it)
        for (f32 left = seconds; left > 0.0f; left -= 0.008f)
        {
            const f32 step = std::min(left, 0.008f);
            speed += ((target - value) * stiffness - speed * damping) * step;
            value += speed * step;
        }
    }
};

struct Told
{
    std::vector<WoodRow> rows;
    std::string title;
    std::string message;
    bool titleLogo = false;
    bool loadingLogo = false;
};

Told g_Told;
// What was told last by menus that weren't leaving, and when; when anything was, leaving or not; which state of the game's
Told g_Held;
std::chrono::steady_clock::time_point g_HeldAt;
std::chrono::steady_clock::time_point g_SeenAt;
u32 g_HeldState = 0;
bool g_Leaving = false;
f32 g_Time = 0.0f;
std::chrono::steady_clock::time_point g_Last;
std::mutex g_Lock;
std::vector<Command> g_Submitted;
std::chrono::steady_clock::time_point g_SubmittedAt;
// Whether the frame submitted has a menu, not only what one left behind
bool g_SubmittedMenu = false;
// The pictures whose textures aren't made yet, handed to the presenter a few a frame
std::vector<SpriteArt> g_Unsent;

std::u32string Codes(const std::string& text)
{
    // (Capitals, as the title's: the face's small letters are capitals of another shape)
    std::u32string codes = GameTextCodepoints(text);
    for (char32_t& code : codes)
    {
        if ((code >= U'a' && code <= U'z') || (code >= 0xE0 && code <= 0xFE && code != 0xF7))
        {
            code -= 0x20;
        }
    }

    return codes;
}

std::string OneLine(std::string text)
{
    std::replace(text.begin(), text.end(), '~', ' ');
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

// A message's lines: its own breaks, and those that are too long for the board
std::vector<std::u32string> Lines(const std::string& message, f32 size, f32 most)
{
    std::vector<std::u32string> lines;
    std::string line;
    std::string word;
    auto fits = [&](const std::string& text) { return TextWidth(Codes(text), StyleRow) * size <= most; };
    auto endWord = [&]() {
        if (word.empty())
        {
            return;
        }

        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && !fits(longer))
        {
            lines.push_back(Codes(line));
            line = word;
        }
        else
        {
            line = longer;
        }

        word.clear();
    };
    for (char c : message)
    {
        if (c == ' ')
        {
            endWord();
        }
        else if (c == '~' || c == '\n')
        {
            endWord();
            if (!line.empty())
            {
                lines.push_back(Codes(line));
                line.clear();
            }
        }
        else
        {
            word += c;
        }
    }

    endWord();
    if (!line.empty())
    {
        lines.push_back(Codes(line));
    }

    return lines;
}

// The title's logo, a height, over its shadow
void DrawLogo(Drawing& drawing, const Frame& f, f32 height)
{
    const SpriteArt& art = g_Pieces["logo"];
    const f32 width = height * static_cast<f32>(art->width) / static_cast<f32>(art->height);
    Frame shadow = f;
    shadow.y += 9.0f;
    shadow.alpha *= 0.4f;
    drawing.Sprite(shadow, art, -width * 0.5f, -height * 0.5f, width, height, 0.0f, 1.0f, 0.0f);
    drawing.Sprite(f, art, -width * 0.5f, -height * 0.5f, width, height);
}

OLEG* Oleg()
{
    GameController* controller = g_AgentsGameController;
    return controller != nullptr ? &controller->oleg : nullptr;
}

#include "ui/stonemenu.inl"
#include "ui/seamenu.inl"

std::vector<Command> Draw()
{
    Drawing drawing;
    DrawSea(drawing);
    DrawStone(drawing);
    return std::move(drawing.commands);
}

// The pictures read and the menus' letters made before a menu wants them, on a thread of their own: made as they're first drawn,
// they'd stop the game each time a menu opens or another row is picked
void Prepare()
{
    if (!LoadPieces())
    {
        return;
    }

    std::vector<SpriteArt> made;
    for (const auto& [name, art] : g_Pieces)
    {
        made.push_back(art);
    }

    {
        std::lock_guard<std::mutex> lock(g_Lock);
        g_Unsent.insert(g_Unsent.end(), made.begin(), made.end());
    }

    g_Ready = true;
    auto letters = [](const char32_t* codes, std::initializer_list<u32> styles) {
        for (const u32 style : styles)
        {
            for (const char32_t* code = codes; *code != 0; code++)
            {
                const Letter& letter = LetterFor(*code, style);
                if (letter.art != nullptr)
                {
                    std::lock_guard<std::mutex> lock(g_Lock);
                    g_Unsent.push_back(letter.art);
                }
            }
        }
    };
    letters(U"ABCDEFGHIJKLMNOPQRSTUVWXYZ", {StyleRow, StyleSelected, StyleMessage, StyleStone, StyleStoneSelected, StyleTitle});
    letters(U"0123456789%:.", {StyleRow, StyleSelected, StyleMessage, StyleStone, StyleStoneSelected, StyleTitle});
    letters(U"?!,'-", {StyleMessage, StyleStone});
}

// The menu showing a page, none when it's not one of the wood's
const MenuWidget* MenuOf(const OLEG* oleg, const MenuPage* page)
{
    const MenuWidget* const menus[] = {&oleg->mainMenu,          &oleg->pauseMenu,        &oleg->optionsMenu,   &oleg->quitMenu,
                                       &oleg->disableAutosaveMenu, &oleg->autosaveOffMenu, &oleg->autosaveOnMenu, &oleg->autosaveFailedMenu,
                                       &oleg->fourthNoticeMenu,  &oleg->gameOverMenu,     &oleg->saveChoicesMenu, &oleg->saveSlotsMenu};
    const auto found = std::find_if(std::begin(menus), std::end(menus), [page](const MenuWidget* menu) { return menu->shown == page; });
    return page != nullptr && found != std::end(menus) ? *found : nullptr;
}

// Whether one of the pages over the game's own rings is up: the levels, the extras, the screen's position
bool RingsPage(const OLEG* oleg)
{
    return oleg->extrasMenu.shown != nullptr || oleg->screenPositionMenu.shown != nullptr ||
           std::any_of(std::begin(oleg->levelsMenus), std::end(oleg->levelsMenus), [](const MenuWidget& menu) { return menu.shown != nullptr; });
}
}

void ReadMenuHeads(const u8* file, size_t size)
{
    std::vector<u32> heads[Heads];
    if (!DecodeHeads(file, size, heads, Heads))
    {
        Native::Log("menus: the characters' heads not found in the icons");
        return;
    }

    for (u32 i = 0; i < Heads; i++)
    {
        auto head = std::make_shared<SpritePixels>();
        head->key = "head" + std::to_string(i);
        head->width = 64;
        head->height = 64;
        head->pixels = std::move(heads[i]);
        g_Heads[i] = head;
    }
}

SpriteArt MenuPiece(const char* name)
{
    if (!g_Ready)
    {
        return nullptr;
    }

    const auto found = g_Pieces.find(name);
    return found != g_Pieces.end() ? found->second : nullptr;
}

// (The start's menus on the sea, the pause's on stone; the rest in play are the game's own)
bool WoodMenus()
{
    const GameController* controller = g_AgentsGameController;
    if (controller == nullptr || !IsOn(OptionWoodMenus))
    {
        return false;
    }

    const u32 state = controller->State();
    return (state == GameController::StateTitle || state == GameController::StateMainMenu || state == GameController::StatePaused) && g_Ready;
}

void WoodBegin()
{
    g_Told = {};
    g_Leaving = false;
    static bool prepared = false;
    if (!prepared && IsOn(OptionWoodMenus))
    {
        prepared = true;
        std::thread(Prepare).detach();
    }
}

bool WoodTakes(const MenuPage* page)
{
    OLEG* oleg = Oleg();
    return oleg != nullptr && WoodMenus() && MenuOf(oleg, page) != nullptr;
}

void WoodAdd(const WoodRow& row)
{
    // (One menu goes as another comes, both told: the one going isn't laid out, or its rows would be among the other's)
    const OLEG* oleg = Oleg();
    const MenuWidget* menu = oleg != nullptr ? MenuOf(oleg, row.page) : nullptr;
    if (menu == nullptr || menu->State() == Widget::StateDisappearing)
    {
        g_Leaving = true;
        return;
    }

    // (A row told twice: a save's by its page, then as a save)
    for (WoodRow& known : g_Told.rows)
    {
        if (known.item == row.item)
        {
            known = row;
            return;
        }
    }

    g_Told.rows.push_back(row);
}

bool WoodText(const Widget* label, const char* text)
{
    OLEG* oleg = Oleg();
    if (oleg == nullptr || text == nullptr || !WoodMenus())
    {
        return false;
    }

    // (The pause's counts, on the stone)
    if (InPause() && (label == &oleg->completionText || label == &oleg->wumpaText || label == &oleg->livesText || label == &oleg->crystalText))
    {
        return true;
    }

    const Widget* const titles[] = {&oleg->saveSlotsTitle, &oleg->quitTitle, &oleg->disableAutosaveTitle, &oleg->discErrorTitle,
                                    &oleg->autosaveOffTitle, &oleg->autosaveOnTitle, &oleg->fourthNoticeTitle};
    const Widget* const messages[] = {&oleg->saveMessage,     &oleg->saveChoicesMessage, &oleg->noControllerText, &oleg->discErrorText,
                                      &oleg->autosaveOffText, &oleg->autosaveOnText,     &oleg->autosaveFailedText, &oleg->fourthNoticeText};
    const bool title = std::find(std::begin(titles), std::end(titles), label) != std::end(titles);
    const bool message = std::find(std::begin(messages), std::end(messages), label) != std::end(messages);
    if ((title || message) && label->State() == Widget::StateDisappearing)
    {
        g_Leaving = true;
        return true;
    }

    if (title)
    {
        // (A title too long for a plank is a message)
        const std::string line = OneLine(text);
        constexpr size_t Most = 26;
        if (line.size() <= Most)
        {
            g_Told.title = line;
        }
        else
        {
            g_Told.message = g_Told.message.empty() ? std::string(text) : std::string(text) + "~" + g_Told.message;
        }

        return true;
    }

    if (message)
    {
        g_Told.message += g_Told.message.empty() ? std::string(text) : "~" + std::string(text);
        return true;
    }

    return false;
}

bool WoodHides(const Widget* ring)
{
    OLEG* oleg = Oleg();
    if (oleg == nullptr || !WoodMenus())
    {
        return false;
    }

    // (And each save's own)
    const auto* saves = static_cast<const SaveSlotsPage*>(oleg->saveSlotsMenu.firstPage);
    if (saves != nullptr && std::find(saves->rings, saves->rings + saves->count, ring) != saves->rings + saves->count)
    {
        return true;
    }

    if (InPause() && (ring == &oleg->wumpaRing || ring == &oleg->livesRing || ring == &oleg->crystalRing || ring == &oleg->completionRing ||
                      ring == &oleg->gemArc))
    {
        return true;
    }

    // (Never for a frame before the planks or after them: only the pages that aren't on wood have it)
    if (RingsPage(oleg))
    {
        return false;
    }

    return ring == &oleg->menuRings || ring == &oleg->menuPanel || ring == &oleg->optionsPanel || ring == &oleg->saveSlotsPanel;
}

bool WoodLogo(const Widget* sprite)
{
    OLEG* oleg = Oleg();
    if (oleg != nullptr && InPause() && WoodMenus() &&
        (sprite == &oleg->levelPicture || sprite == &oleg->wumpaSprite || sprite == &oleg->livesSprite || sprite == &oleg->crystalSprite ||
         std::find(std::begin(oleg->gemSprites), std::end(oleg->gemSprites), sprite) != std::end(oleg->gemSprites)))
    {
        return true;
    }

    if (oleg == nullptr || !IsOn(OptionWoodMenus) || !g_Ready ||
        !(sprite == &oleg->loadingLogo || (sprite == &oleg->titleLogo && WoodMenus())))
    {
        return false;
    }

    (sprite == &oleg->titleLogo ? g_Told.titleLogo : g_Told.loadingLogo) = true;
    return true;
}

void WoodEnd()
{
    const auto now = std::chrono::steady_clock::now();
    const f32 seconds = std::clamp(std::chrono::duration<f32>(now - g_Last).count(), 0.0f, 0.05f);
    g_Last = now;
    g_Time += seconds;
    bool shown = !g_Told.rows.empty() || !g_Told.message.empty() || !g_Told.title.empty();
    const u32 state = g_AgentsGameController != nullptr ? g_AgentsGameController->State() : 0;
    bool held = false;
    if (shown)
    {
        g_Held = g_Told;
        g_HeldAt = now;
        g_SeenAt = now;
        g_HeldState = state;
    }
    else
    {
        // One menu gone and the next not yet come: what there was stays till it does (the stone's while its menu is still going)
        constexpr std::chrono::milliseconds Gap(120);
        g_SeenAt = g_Leaving ? now : g_SeenAt;
        held = state == g_HeldState && WoodMenus() && now - (InPause() ? g_SeenAt : g_HeldAt) < Gap;
        if (held)
        {
            const bool titleLogo = g_Told.titleLogo;
            const bool loadingLogo = g_Told.loadingLogo;
            g_Told = g_Held;
            g_Told.titleLogo = titleLogo;
            g_Told.loadingLogo = loadingLogo;
            shown = true;
        }
    }

    if (shown && InPause())
    {
        // The stone's: the sea is told nothing
        TellStone(Oleg());
        MoveStone(seconds);
        if (!held)
        {
            TellStonePlaces();
        }

        g_Told.rows.clear();
        g_Told.message.clear();
        g_Told.title.clear();
        shown = false;
    }
    else
    {
        if (g_Stone.on)
        {
            g_Stone.on = false;
            g_Stone.fall = 0.0f;
        }

        MoveStone(seconds);
    }

    const bool stone = g_Stone.on || (g_Stone.landed && g_Stone.above < 780.0f) || !g_Stone.specks.empty();
    if (!stone && !shown && !g_Told.loadingLogo && !SeaSeen())
    {
        std::lock_guard<std::mutex> lock(g_Lock);
        g_Submitted.clear();
        g_Loading = {};
        return;
    }

    g_Sea.on = shown;
    if (shown)
    {
        TellSea();
    }

    MoveSea(seconds);
    if (shown && !held)
    {
        TellSeaPlaces();
    }

    std::vector<Command> commands = Draw();
    std::lock_guard<std::mutex> lock(g_Lock);
    g_Submitted = std::move(commands);
    g_SubmittedAt = std::chrono::steady_clock::now();
    g_SubmittedMenu = shown || g_Stone.on || g_Told.loadingLogo;
}

std::vector<OverlayFrame::Command> WoodFrame()
{
    // (Left from before a movie or a loading picture, which the UI isn't drawn over: not shown; what a menu left behind, still falling
    // as the game stops to load, sooner)
    std::lock_guard<std::mutex> lock(g_Lock);
    const std::chrono::milliseconds kept(g_SubmittedMenu ? 400 : 90);
    std::vector<Command> commands = std::chrono::steady_clock::now() - g_SubmittedAt < kept ? g_Submitted : std::vector<Command>{};
    // The textures made ahead of their first menu: drawn unseen, a few a frame
    for (int i = 0; i < 2 && !g_Unsent.empty(); i++)
    {
        Command command{};
        command.kind = CommandKind::Sprite;
        command.art = std::move(g_Unsent.back());
        command.width = 1.0f;
        command.height = 1.0f;
        command.u1 = 1.0f;
        command.v1 = 1.0f;
        g_Unsent.pop_back();
        commands.push_back(std::move(command));
    }

    return commands;
}
}
