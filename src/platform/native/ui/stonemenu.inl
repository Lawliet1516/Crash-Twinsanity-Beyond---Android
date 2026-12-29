// The pause on stone (woodmenus.cpp's, in its unnamed namespace): a temple's slab that falls in from above and lands with dust, the
// menu's rows its blocks, the selected one gold; the level's name over them, the fruit, the lives, the crystals and what's done of
// the game down its left, the level's gems down its right. The slab stays as one of the pause's pages gives way to another: only
// the title and the blocks change

constexpr f32 SlabLeft = 212.0f;
constexpr f32 SlabTop = 88.0f;
constexpr f32 SlabWidth = 856.0f;
constexpr f32 SlabHeight = 540.0f;
constexpr f32 RowsMiddle = 399.0f;
constexpr f32 RowsRoom = 452.0f;
constexpr f32 BlockLength = 440.0f;
constexpr f32 StoneMessageSize = 31.0f;
constexpr f32 StoneMessagePitch = 39.0f;
constexpr u32 LevelNames = 0xBC;
constexpr u32 Heads = 6;
constexpr u32 Counts = 4;

struct Block
{
    std::u32string text;
    std::u32string right;
    bool selected = false;
    bool shown = true;
    f32 y = 0.0f;
    f32 height = 58.0f;
    f32 delay = 0.0f;
    // Out of the slab, and picked
    Spring out;
    Spring grow;
    f32 picked = 0.0f;
};

struct Speck
{
    f32 x;
    f32 y;
    f32 speedX;
    f32 speedY;
    f32 size;
    f32 life;
    f32 age;
    f32 turn;
    bool chip;
};

struct Stone
{
    bool on = false;
    // Above its place, how fast it falls, whether it has landed; since it came; how much it shakes
    f32 above = 0.0f;
    f32 fall = 0.0f;
    bool landed = false;
    f32 age = 0.0f;
    f32 shake = 0.0f;
    std::string scene;
    std::u32string title;
    Spring titleTurn;
    std::vector<std::u32string> lines;
    f32 linesTop = 0.0f;
    std::vector<Block> blocks;
    // The blocks of the page before, going back in
    std::vector<Block> sinking;
    std::string counts[Counts];
    bool gems[GameProgress::Gems] = {};
    Spring gemsIn[GameProgress::Gems];
    u32 head = 0;
    std::vector<Speck> specks;
    u32 thrown = 0;
};
Stone g_Stone;
SpriteArt g_Heads[Heads];

bool InPause()
{
    const GameController* controller = g_AgentsGameController;
    return controller != nullptr && controller->State() == GameController::StatePaused;
}

void Throw(f32 x, f32 y, f32 spread, f32 speed, f32 up, u32 count, bool chips)
{
    for (u32 i = 0; i < count; i++)
    {
        const u32 seed = ++g_Stone.thrown;
        const f32 side = Chance(seed) * 2.0f - 1.0f;
        const bool chip = chips && (i & 1) == 0;
        g_Stone.specks.push_back({x + side * spread, y, side * speed + (Chance(seed + 40) - 0.5f) * 90.0f,
                                  -up * (0.35f + 0.65f * Chance(seed + 80)), chip ? 0.5f + 0.6f * Chance(seed + 9) : 0.8f + 1.5f * Chance(seed + 9),
                                  chip ? 0.9f : 0.6f + 0.5f * Chance(seed + 23), 0.0f, Chance(seed + 5) * 6.0f, chip});
    }
}

void TellStone(OLEG* oleg)
{
    Stone& stone = g_Stone;
    if (!stone.on)
    {
        std::vector<Speck> specks = std::move(stone.specks);
        const u32 thrown = stone.thrown;
        stone = {};
        stone.specks = std::move(specks);
        stone.thrown = thrown;
        stone.on = true;
        stone.above = 760.0f;
        stone.fall = 500.0f;
    }

    // What the game's own pause shows round its menu
    const GameProgress* progress = oleg->progress;
    const String* const counts[Counts] = {&oleg->wumpaText.text, &oleg->livesText.text, &oleg->crystalText.text, &oleg->completionText.text};
    for (u32 i = 0; i < Counts; i++)
    {
        stone.counts[i] = counts[i]->string != nullptr ? counts[i]->string : "";
    }

    const u32 level = g_AreaLevels[progress->play.area];
    for (u32 gem = 0; gem < GameProgress::Gems; gem++)
    {
        stone.gems[gem] = (progress->levels[level].gems & 1u << gem) != 0;
    }

    stone.head = progress->play.character;
    const std::string title = g_Told.title.empty() ? std::string(GameText(LevelNames + level)) : g_Told.title;
    const std::string scene = title + "|" + (g_Told.rows.empty() ? "" : std::to_string(reinterpret_cast<uintptr_t>(g_Told.rows[0].page)));
    if (scene != stone.scene || stone.blocks.size() != g_Told.rows.size())
    {
        const bool first = stone.scene.empty();
        stone.scene = scene;
        stone.sinking = std::move(stone.blocks);
        stone.blocks.assign(g_Told.rows.size(), {});
        for (size_t i = 0; i < stone.blocks.size(); i++)
        {
            stone.blocks[i].delay = (first ? 0.06f : 0.10f) + static_cast<f32>(i) * 0.05f;
        }

        stone.titleTurn.speed = first ? 0.0f : 60.0f * Degrees;
    }

    stone.title = Codes(OneLine(title));
    stone.lines = g_Told.message.empty() ? std::vector<std::u32string>{} : Lines(g_Told.message, StoneMessageSize, 500.0f);
    const f32 message = stone.lines.empty() ? 0.0f : static_cast<f32>(stone.lines.size()) * StoneMessagePitch + 18.0f;
    const f32 count = static_cast<f32>(stone.blocks.size());
    const f32 pitch = stone.blocks.empty() ? 0.0f : std::min(72.0f, (RowsRoom - message) / count);
    const f32 top = RowsMiddle - (message + count * pitch) * 0.5f;
    stone.linesTop = top + StoneMessagePitch * 0.5f;
    for (size_t i = 0; i < stone.blocks.size(); i++)
    {
        const WoodRow& row = g_Told.rows[i];
        Block& block = stone.blocks[i];
        block.text = Codes(OneLine(row.text));
        block.right = Codes(row.right);
        block.shown = row.shown;
        block.y = top + message + (static_cast<f32>(i) + 0.5f) * pitch;
        block.height = std::max(24.0f, pitch * 58.0f / 72.0f);
        if (row.selected && !block.selected && block.out.value > 0.8f)
        {
            // Picked: chips fly off its ends
            block.picked = 0.0f;
            Throw(Middle - 236.0f, block.y, 10.0f, 130.0f, 190.0f, 5, true);
            Throw(Middle + 236.0f, block.y, 10.0f, 130.0f, 190.0f, 5, true);
        }

        block.selected = row.selected;
    }
}

void MoveStone(f32 seconds)
{
    Stone& stone = g_Stone;
    for (Speck& speck : stone.specks)
    {
        speck.age += seconds;
        speck.speedY += (speck.chip ? 900.0f : 60.0f) * seconds;
        speck.speedX *= std::exp(-(speck.chip ? 0.6f : 3.0f) * seconds);
        speck.x += speck.speedX * seconds;
        speck.y += speck.speedY * seconds;
        speck.turn += (speck.speedX > 0.0f ? 7.0f : -7.0f) * seconds;
    }

    std::erase_if(stone.specks, [](const Speck& speck) { return speck.age >= speck.life; });
    if (!stone.on)
    {
        // Played on: up and away
        if (stone.above < 800.0f)
        {
            stone.fall += 9000.0f * seconds;
            stone.above += stone.fall * seconds;
        }

        return;
    }

    stone.age += seconds;
    stone.shake *= std::exp(-7.5f * seconds);
    if (stone.above > 0.0f || stone.fall != 0.0f)
    {
        stone.fall += 5600.0f * seconds;
        stone.above -= stone.fall * seconds;
        if (stone.above <= 0.0f)
        {
            stone.above = 0.0f;
            if (!stone.landed)
            {
                stone.shake = 1.0f;
                stone.titleTurn.speed = 110.0f * Degrees;
                Throw(Middle, SlabTop + SlabHeight, SlabWidth * 0.5f, 260.0f, 120.0f, 34, true);
            }

            // (One small bounce)
            stone.fall = stone.landed ? 0.0f : -stone.fall * 0.09f;
            stone.landed = true;
        }
    }

    if (!stone.landed)
    {
        return;
    }

    stone.titleTurn.Step(0.0f, 120.0f, 7.0f, seconds);
    for (Block& block : stone.blocks)
    {
        if (block.delay > 0.0f)
        {
            block.delay -= seconds;
            continue;
        }

        block.out.Step(1.0f, 260.0f, 19.0f, seconds);
        block.grow.Step(block.selected ? 1.0f : 0.0f, 240.0f, 19.0f, seconds);
        block.picked += seconds;
    }

    for (Block& block : stone.sinking)
    {
        block.out.value -= seconds * 9.0f;
    }

    std::erase_if(stone.sinking, [](const Block& block) { return block.out.value <= 0.0f; });
    for (u32 gem = 0; gem < GameProgress::Gems; gem++)
    {
        if (stone.age > 0.55f + static_cast<f32>(gem) * 0.07f)
        {
            stone.gemsIn[gem].Step(1.0f, 230.0f, 13.0f, seconds);
        }
    }
}

// A text no longer than ROOM
f32 Fitted(const std::u32string& text, u32 style, f32 size, f32 room)
{
    return std::min(size, room / std::max(TextWidth(text, style), 0.1f));
}

void DrawBlock(Drawing& drawing, const Frame& slab, const Block& block, size_t index)
{
    const f32 out = std::max(block.out.value, 0.0f);
    if (out <= 0.0f)
    {
        return;
    }

    static const char* const Stones[] = {"bloco0", "bloco1", "bloco2"};
    const f32 grow = std::max(block.grow.value, 0.0f);
    Frame f = slab;
    f.x += Middle;
    f.y += block.y + (1.0f - out) * 12.0f;
    f.scale = 0.82f + 0.18f * out;
    f.alpha = std::min(1.0f, out * 1.6f);
    const f32 length = BlockLength + 60.0f * grow;
    const f32 height = block.height * (1.0f + 0.17f * grow);
    Frame lit = f;
    lit.alpha *= std::min(grow, 1.0f);
    lit.alpha *= 0.55f + 0.45f * std::exp(-block.picked * 5.0f);
    drawing.Plank(lit, "brilhopedra", length + 6.0f, height + 6.0f, false);
    drawing.Plank(f, Stones[index % 3], length, height, (index & 1) != 0, block.shown ? 1.0f : 0.6f);
    lit.alpha = f.alpha * std::min(grow * 1.4f, 1.0f);
    drawing.Plank(lit, "blocoouro", length, height, false);
    const u32 style = block.selected ? StyleStoneSelected : block.shown ? StyleStone : StyleStoneOff;
    const f32 size = block.height * (0.72f + 0.24f * grow);
    const f32 wave = block.selected ? 0.8f * std::exp(-block.picked * 2.4f) : 0.0f;
    if (block.right.empty())
    {
        drawing.Text(f, block.text, style, Fitted(block.text, style, size, length - 56.0f), 0.0f, 0.0f, 0.5f, wave, block.picked + 0.3f);
        return;
    }

    // A save: the level's name, then what's done of the game and the time played
    const f32 half = length * 0.5f - 26.0f;
    const f32 own = Fitted(block.right, style, size * 0.8f, 150.0f);
    const f32 room = length - 72.0f - TextWidth(block.right, style) * own;
    drawing.Text(f, block.text, style, Fitted(block.text, style, size, room), -half, 0.0f, 0.0f, wave, block.picked + 0.3f);
    drawing.Text(f, block.right, style, own, half, 0.0f, 1.0f, 0.0f, 0.0f);
}

// A piece round a place of the slab, turned, SCALE as large
void DrawRound(Drawing& drawing, const Frame& slab, const char* name, f32 x, f32 y, f32 scale, f32 angle = 0.0f, f32 wide = 1.0f, f32 alpha = 1.0f)
{
    const SpriteArt& art = g_Pieces[name];
    const f32 width = static_cast<f32>(art->width) / ArtScale * std::fabs(wide);
    const f32 height = static_cast<f32>(art->height) / ArtScale;
    drawing.Sprite({slab.x + x, slab.y + y, angle, scale, slab.alpha * alpha}, art, -width * 0.5f, -height * 0.5f, width, height,
                   wide < 0.0f ? 1.0f : 0.0f, wide < 0.0f ? 0.0f : 1.0f);
}

void DrawStone(Drawing& drawing)
{
    const Stone& stone = g_Stone;
    if (stone.above < 780.0f && (stone.on || stone.landed))
    {
        const f32 tremble = stone.shake * 7.0f;
        const Frame slab = {std::sin(stone.age * 71.0f) * tremble, std::sin(stone.age * 83.0f + 1.0f) * tremble - stone.above, 0.0f, 1.0f, 1.0f};
        drawing.Piece(slab, "pedra", SlabLeft, SlabTop - 16.0f);
        for (int i = 0; i < 3; i++)
        {
            const f32 angles[] = {-104.0f, -28.0f, -66.0f};
            const f32 sway = Wind(g_Time * 1.25f, static_cast<f32>(i) * 1.7f + 40.0f) * 7.0f + stone.shake * 16.0f * std::sin(stone.age * 30.0f + static_cast<f32>(i));
            const Frame leaf = {slab.x + SlabLeft + 6.0f, slab.y + SlabTop + SlabHeight + 6.0f, (angles[i] + sway) * Degrees, 0.46f, 1.0f};
            drawing.Piece(leaf, i == 1 ? "folha1" : "folha0", -4.0f, -50.0f);
        }

        // The counts, up from nothing as the slab lands
        const f32 counted = std::clamp((stone.age - 0.45f) / 0.65f, 0.0f, 1.0f);
        const f32 share = 1.0f - (1.0f - counted) * (1.0f - counted);
        for (u32 i = 0; i < Counts; i++)
        {
            constexpr f32 x = 292.0f;
            const f32 y = 196.0f + static_cast<f32>(i) * 108.0f;
            DrawRound(drawing, slab, "rodela", x, y, 1.0f);
            std::string text = stone.counts[i];
            const int number = std::atoi(text.c_str());
            if (counted < 1.0f && number > 0)
            {
                text = std::to_string(static_cast<int>(static_cast<f32>(number) * share)) + (text.back() == '%' ? "%" : "");
            }

            const f32 beat = static_cast<f32>(i) * 1.3f;
            if (i == 0)
            {
                DrawRound(drawing, slab, "wumpa", x, y - 6.0f, 0.74f + 0.035f * std::sin(g_Time * 4.2f), Wind(g_Time * 1.4f, 61.0f) * 7.0f * Degrees);
            }
            else if (i == 1 && stone.head < Heads && g_Heads[stone.head] != nullptr)
            {
                const Frame f = {slab.x + x, slab.y + y - 4.0f + std::sin(g_Time * 5.1f) * 1.6f, std::sin(g_Time * 2.6f + beat) * 8.0f * Degrees, 1.0f, 1.0f};
                drawing.Sprite(f, g_Heads[stone.head], -38.0f, -38.0f, 76.0f, 76.0f);
            }
            else if (i == 2)
            {
                // (Turning about its height)
                const f32 turned = std::cos(g_Time * 2.1f);
                DrawRound(drawing, slab, "cristal", x, y - 3.0f + std::sin(g_Time * 2.7f) * 2.5f, 0.92f, 0.0f,
                          (turned < 0.0f ? -1.0f : 1.0f) * std::max(std::fabs(turned), 0.34f));
            }

            const std::u32string shown = Codes(text);
            const bool alone = i == 3;
            drawing.Text(slab, shown, StyleTitle, Fitted(shown, StyleTitle, 42.0f, alone ? 78.0f : 70.0f), alone ? x : x + 30.0f, alone ? y : y + 33.0f, 0.5f,
                         counted < 1.0f && counted > 0.0f ? 0.7f : 0.0f, g_Time * 2.0f);
        }

        // The level's gems, those found with a glint now and then
        for (u32 gem = 0; gem < GameProgress::Gems; gem++)
        {
            constexpr f32 x = 989.0f;
            const f32 y = 202.0f + static_cast<f32>(gem) * 72.0f;
            DrawRound(drawing, slab, "cela", x, y, 1.0f);
            const std::string name = stone.gems[gem] ? "gema" + std::to_string(gem) : "gemavazia";
            DrawRound(drawing, slab, name.c_str(), x, y, 0.76f * std::max(stone.gemsIn[gem].value, 0.0f));
            const f32 glint = std::fmod(g_Time + static_cast<f32>(gem) * 0.83f, 2.9f) / 0.55f;
            if (stone.gems[gem] && glint < 1.0f && stone.gemsIn[gem].value > 0.9f)
            {
                DrawRound(drawing, slab, "estrela", x - 13.0f + glint * 24.0f, y - 11.0f + glint * 6.0f, std::sin(glint * 3.14159f) * 0.85f, glint * 1.2f);
            }
        }

        for (size_t i = 0; i < stone.sinking.size(); i++)
        {
            DrawBlock(drawing, slab, stone.sinking[i], i);
        }

        for (size_t i = 0; i < stone.lines.size(); i++)
        {
            Frame f = slab;
            f.alpha = std::clamp((stone.age - 0.4f) * 5.0f, 0.0f, 1.0f);
            drawing.Text(f, stone.lines[i], StyleStone, StoneMessageSize, Middle, stone.linesTop + static_cast<f32>(i) * StoneMessagePitch, 0.5f, 0.0f, 0.0f);
        }

        // (The one picked over its neighbours)
        for (const bool picked : {false, true})
        {
            for (size_t i = 0; i < stone.blocks.size(); i++)
            {
                if (stone.blocks[i].selected == picked)
                {
                    DrawBlock(drawing, slab, stone.blocks[i], i);
                }
            }
        }

        const f32 length = std::clamp(TextWidth(stone.title, StyleTitle) * 56.0f + 110.0f, 480.0f, 640.0f);
        const Frame title = {slab.x + Middle, slab.y + 108.0f, stone.titleTurn.value, 1.0f, 1.0f};
        drawing.Plank(title, "pedratitulo", length, 84.0f, false);
        drawing.Text(title, stone.title, StyleTitle, Fitted(stone.title, StyleTitle, 56.0f, length - 70.0f), 0.0f, 0.0f, 0.5f, 0.0f, 0.0f);
    }

    for (const Speck& speck : stone.specks)
    {
        const f32 left = 1.0f - speck.age / speck.life;
        DrawRound(drawing, {0.0f, 0.0f, 0.0f, 1.0f, 1.0f}, speck.chip ? "lasca" : "poeira", speck.x, speck.y,
                  speck.chip ? speck.size : speck.size * (1.6f - 0.6f * left), speck.turn, 1.0f, speck.chip ? std::min(1.0f, left * 3.0f) : left * 0.8f);
    }
}

void TellStonePlaces()
{
    for (size_t i = 0; i < g_Told.rows.size() && i < g_Stone.blocks.size(); i++)
    {
        const Block& block = g_Stone.blocks[i];
        f32 x0;
        f32 y0;
        f32 x1;
        f32 y1;
        ReferenceToWindowShare(Middle - BlockLength * 0.5f, block.y - block.height * 0.5f, &x0, &y0);
        ReferenceToWindowShare(Middle + BlockLength * 0.5f, block.y + block.height * 0.5f, &x1, &y1);
        RecordMenuRect(const_cast<MenuPage*>(g_Told.rows[i].page), g_Told.rows[i].item, x0, y0, x1, y1);
    }
}
