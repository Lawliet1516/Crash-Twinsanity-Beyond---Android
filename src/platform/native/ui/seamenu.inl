// The start's menus on the sea (woodmenus.cpp's, in its unnamed namespace): the game's own two discs with their white rims, full of
// water that moves: waves running across, rings spreading from the logo, bubbles going up. The logo's stays as one menu gives way to
// another, the lower one comes out from behind it and takes the size its lines need; the saves are drops of their own under the logo

constexpr f32 BigY = 184.0f;
constexpr f32 BigA = 352.0f;
constexpr f32 BigB = 150.0f;
constexpr f32 LowY = 470.0f;
constexpr f32 LowA = 262.0f;
constexpr f32 LowB = 172.0f;
constexpr f32 DropA = 208.0f;
constexpr f32 DropB = 44.0f;
constexpr f32 SeaMessageSize = 33.0f;

struct SeaLine
{
    std::u32string text;
    std::u32string right;
    u32 style = StyleMessage;
    // Which of the rows told it is, none a title's or a message's
    s32 row = -1;
    // On a drop of its own, this large
    bool drop = false;
    f32 a = 0.0f;
    f32 b = 0.0f;
    bool selected = false;
    bool shown = true;
    f32 x = Middle;
    f32 y = 0.0f;
    f32 size = 0.0f;
    // How much larger while it's picked
    f32 more = 0.0f;
    f32 delay = 0.0f;
    Spring in;
    Spring grow;
    f32 picked = 0.0f;
};

struct Bubble
{
    f32 x;
    f32 y;
    f32 speedX;
    f32 speedY;
    f32 size;
    f32 age;
    f32 life;
};

struct Sea
{
    bool on = false;
    bool lower = false;
    std::string scene;
    Spring big;
    Spring low;
    // The lower disc's size
    f32 toA = LowA;
    f32 toB = LowB;
    Spring a;
    Spring b;
    std::vector<SeaLine> lines;
    // The menu before's, sinking
    std::vector<SeaLine> sinking;
    std::vector<Bubble> bubbles;
    u32 blown = 0;
};
Sea g_Sea;
Spring g_Loading;

void Blow(f32 x, f32 y, f32 side)
{
    for (u32 i = 0; i < 7; i++)
    {
        const u32 seed = ++g_Sea.blown;
        g_Sea.bubbles.push_back({x + (Chance(seed) - 0.5f) * 24.0f, y + (Chance(seed + 40) - 0.5f) * 34.0f, side * (40.0f + 150.0f * Chance(seed + 80)),
                                 -20.0f - 90.0f * Chance(seed + 9), 0.22f + 0.4f * Chance(seed + 23), 0.0f, 0.5f + 0.5f * Chance(seed + 5)});
    }
}

// Half a disc's width at a height from its middle, as a share of the whole
f32 Chord(f32 y, f32 b)
{
    return std::sqrt(std::max(0.0f, 1.0f - y * y / (b * b)));
}

f32 LineWidth(const SeaLine& line)
{
    return TextWidth(line.text, line.style) * line.size * (1.0f + line.more);
}

void SinkLines()
{
    for (SeaLine& line : g_Sea.lines)
    {
        if (line.delay <= 0.0f)
        {
            g_Sea.sinking.push_back(std::move(line));
        }
    }

    g_Sea.lines.clear();
}

void TellSea()
{
    Sea& sea = g_Sea;
    sea.on = true;
    const size_t slots = static_cast<size_t>(std::count_if(g_Told.rows.begin(), g_Told.rows.end(), [](const WoodRow& row) { return row.slot; }));
    const size_t others = g_Told.rows.size() - slots;
    const bool titled = !g_Told.title.empty();
    const std::vector<std::u32string> message = g_Told.message.empty() ? std::vector<std::u32string>{} : Lines(g_Told.message, SeaMessageSize, 560.0f);
    const size_t count = g_Told.rows.size() + message.size() + (titled ? 1 : 0);
    const std::string scene = g_Told.title + "|" + g_Told.message + "|" + (g_Told.rows.empty() ? "" : std::to_string(reinterpret_cast<uintptr_t>(g_Told.rows[0].page)));
    if (scene != sea.scene || sea.lines.size() != count)
    {
        SinkLines();
        sea.scene = scene;
        sea.lines.assign(count, {});
        for (size_t i = 0; i < count; i++)
        {
            sea.lines[i].delay = (sea.low.value > 0.5f ? 0.08f : 0.26f) + static_cast<f32>(i) * 0.055f;
        }
    }

    // The lines' places: a title, a message's, then the rows, round the lower disc's middle; or with saves, the title on the logo's
    // rim, the saves two by two and the rows under them
    sea.lower = slots == 0;
    constexpr f32 Room = 262.0f;
    constexpr f32 Centre = 474.0f;
    const f32 titleRoom = titled ? 58.0f : 0.0f;
    const f32 messagePitch = std::min(39.0f, (Room - titleRoom - 60.0f) / std::max(static_cast<f32>(message.size()), 1.0f));
    const f32 messageRoom = message.empty() ? 0.0f : static_cast<f32>(message.size()) * messagePitch + (others != 0 ? 12.0f : 0.0f);
    const f32 pitch = others == 0 ? 0.0f : std::min(82.0f, (Room - titleRoom - messageRoom) / static_cast<f32>(others));
    const f32 high = titleRoom + messageRoom + static_cast<f32>(others) * pitch;
    const f32 slotRows = static_cast<f32>((slots + 1) / 2);
    const f32 slotPitch = std::min(106.0f, 212.0f / std::max(slotRows, 1.0f));
    f32 y = Centre - high * 0.5f;
    size_t at = 0;
    if (titled)
    {
        SeaLine& line = sea.lines[at++];
        line.text = Codes(OneLine(g_Told.title));
        line.style = StyleTitle;
        line.size = 46.0f;
        line.y = y + 26.0f;
        if (slots != 0)
        {
            line.drop = true;
            line.size = 36.0f;
            line.y = BigY + BigB + 4.0f;
            line.b = 29.0f;
            line.a = std::max(150.0f, TextWidth(line.text, StyleTitle) * line.size * 0.5f + 52.0f);
        }

        y += titleRoom;
    }

    for (const std::u32string& text : message)
    {
        SeaLine& line = sea.lines[at++];
        line.text = text;
        line.style = StyleMessage;
        line.size = std::min(SeaMessageSize, messagePitch * 0.85f);
        line.y = y + messagePitch * 0.5f;
        y += messagePitch;
    }

    y += message.empty() || others == 0 ? 0.0f : 12.0f;
    size_t slot = 0;
    size_t other = 0;
    for (size_t i = 0; i < g_Told.rows.size(); i++)
    {
        const WoodRow& row = g_Told.rows[i];
        SeaLine& line = sea.lines[at++];
        line.row = static_cast<s32>(i);
        line.text = Codes(OneLine(row.text));
        line.right = Codes(row.right);
        line.shown = row.shown;
        line.style = row.selected ? StyleSelected : row.shown ? StyleRow : StyleOff;
        if (row.slot)
        {
            line.drop = true;
            line.a = DropA;
            line.b = std::min(DropB, slotPitch * 0.42f);
            line.x = Middle + ((slot & 1) == 0 ? -226.0f : 226.0f);
            line.y = 372.0f + (static_cast<f32>(slot / 2) + 0.5f) * slotPitch;
            line.size = std::min(line.b * 0.86f, 330.0f / std::max(TextWidth(line.text, line.style), 0.1f));
            line.more = 0.08f;
            line.style = row.selected ? StyleSelected : StyleMessage;
            slot++;
        }
        else if (slots != 0)
        {
            const f32 under = std::min(62.0f, 72.0f / static_cast<f32>(others));
            line.drop = true;
            line.b = under * 0.45f;
            line.size = line.b * 1.25f;
            line.a = TextWidth(line.text, line.style) * line.size * 0.5f + 62.0f;
            line.y = 372.0f + slotRows * slotPitch + 28.0f + static_cast<f32>(other) * under;
            line.more = 0.08f;
            line.style = row.selected ? StyleSelected : StyleMessage;
        }
        else
        {
            line.size = std::min(54.0f, pitch * 0.66f);
            line.more = 0.42f * pitch / 82.0f;
            line.y = y + pitch * 0.5f;
            y += pitch;
        }

        other += row.slot ? 0 : 1;
        if (row.selected && !line.selected && line.in.value > 0.8f)
        {
            line.picked = 0.0f;
            const f32 half = line.drop ? line.a : LineWidth(line) * 0.5f + 12.0f;
            Blow(line.x - half, line.y, -1.0f);
            Blow(line.x + half, line.y, 1.0f);
        }

        line.selected = row.selected;
    }

    if (sea.lower)
    {
        // As wide as its widest line needs at its height, and a line that doesn't fit even so smaller
        constexpr f32 Widest = 430.0f;
        sea.toB = std::clamp(high * 0.5f + 46.0f, 150.0f, LowB);
        sea.toA = LowA;
        for (SeaLine& line : sea.lines)
        {
            const f32 chord = std::max(0.3f, Chord(std::fabs(line.y - LowY) + line.size * 0.3f, sea.toB));
            const f32 needed = LineWidth(line) * 0.5f + 26.0f;
            line.size *= std::min(1.0f, Widest * chord / needed);
            sea.toA = std::clamp(needed / chord, sea.toA, Widest);
        }
    }
}

void MoveSea(f32 seconds)
{
    Sea& sea = g_Sea;
    if (!sea.on)
    {
        SinkLines();
        sea.scene.clear();
        sea.lower = false;
    }

    // (The lower disc goes behind the logo's before that goes)
    const bool big = sea.on || sea.low.value > 0.45f;
    sea.big.Step(big ? 1.0f : 0.0f, big ? 125.0f : 260.0f, big ? 12.5f : 32.0f, seconds);
    const bool low = sea.lower && sea.big.value > 0.7f;
    if (low && sea.low.value < 0.05f)
    {
        sea.a = {sea.toA, 0.0f};
        sea.b = {sea.toB, 0.0f};
    }

    sea.low.Step(low ? 1.0f : 0.0f, low ? 120.0f : 300.0f, low ? 12.5f : 34.0f, seconds);
    sea.a.Step(sea.toA, 150.0f, 15.0f, seconds);
    sea.b.Step(sea.toB, 150.0f, 15.0f, seconds);
    for (SeaLine& line : sea.lines)
    {
        if (line.delay > 0.0f)
        {
            line.delay -= seconds;
            continue;
        }

        line.in.Step(1.0f, 190.0f, 16.0f, seconds);
        line.grow.Step(line.selected ? 1.0f : 0.0f, 230.0f, 19.0f, seconds);
        line.picked += seconds;
    }

    for (SeaLine& line : sea.sinking)
    {
        line.in.value = std::min(line.in.value, 1.0f) - seconds * 7.5f;
    }

    std::erase_if(sea.sinking, [](const SeaLine& line) { return line.in.value <= 0.0f; });
    for (Bubble& bubble : sea.bubbles)
    {
        bubble.age += seconds;
        bubble.speedX *= std::exp(-2.6f * seconds);
        bubble.speedY -= 60.0f * seconds;
        bubble.x += bubble.speedX * seconds;
        bubble.y += bubble.speedY * seconds;
    }

    std::erase_if(sea.bubbles, [](const Bubble& bubble) { return bubble.age >= bubble.life; });
    g_Loading.Step(g_Told.loadingLogo ? 1.0f : 0.0f, 120.0f, 12.0f, seconds);
    if (!g_Told.loadingLogo)
    {
        // (It goes with its screen)
        g_Loading = {};
    }
}

bool SeaSeen()
{
    return g_Sea.on || g_Sea.big.value > 0.02f || g_Sea.low.value > 0.02f || !g_Sea.sinking.empty() || !g_Sea.bubbles.empty();
}

// The waves in a disc: a strip that repeats, running, cut in slices as wide as the disc is there (their ends under its rim)
void DrawWaves(Drawing& drawing, const Frame& f, f32 a, f32 b, f32 seed)
{
    constexpr f32 Long = 720.0f;
    constexpr f32 High = 44.0f;
    constexpr int Slices = 6;
    const SpriteArt& art = g_Pieces["onda"];
    const f32 places[] = {-0.02f, 0.28f, 0.57f};
    const f32 speeds[] = {30.0f, -22.0f, 38.0f};
    for (int wave = 0; wave < 3; wave++)
    {
        const f32 along = static_cast<f32>(wave);
        const f32 top = b * (places[wave] + 0.035f * std::sin(g_Time * 0.9f + along * 2.1f + seed)) - 9.0f;
        const f32 run = g_Time * speeds[wave] + seed * 97.0f + along * 260.0f;
        for (int slice = 0; slice < Slices; slice++)
        {
            const f32 y0 = top + High * static_cast<f32>(slice) / Slices;
            const f32 y1 = std::min(y0 + High / Slices, b);
            if (y1 <= y0)
            {
                break;
            }

            const f32 nearest = y0 < 0.0f && y1 > 0.0f ? 0.0f : std::min(std::fabs(y0), std::fabs(y1));
            const f32 half = a * Chord(nearest, b) + 2.0f;
            for (f32 x = -half; x < half - 0.01f;)
            {
                f32 u = (x + run) / Long;
                u -= std::floor(u);
                const f32 width = std::min(half - x, std::max((1.0f - u) * Long, 0.5f));
                drawing.Sprite(f, art, x, y0, width, y1 - y0, u, std::min(u + width / Long, 1.0f), 1.0f, 0.0f, (y0 - top) / High, (y1 - top) / High);
                x += width;
            }
        }
    }
}

// The bubbles going up in a disc, each from its bottom to near its top, there gone; then another somewhere else
void DrawBubbles(Drawing& drawing, const Frame& f, f32 a, f32 b, u32 count, u32 seed)
{
    for (u32 i = 0; i < count; i++)
    {
        const u32 own = seed + i * 7;
        const f32 turns = g_Time / (3.6f + 4.2f * Chance(own)) + Chance(own + 1) * 9.0f;
        const f32 turn = std::floor(turns);
        const f32 up = turns - turn;
        const u32 this_ = own + static_cast<u32>(turn) * 131;
        const f32 radius = 3.0f + 5.5f * Chance(this_ + 2);
        const f32 x = (Chance(this_ + 3) * 2.0f - 1.0f) * a * 0.84f;
        const f32 most = std::max(0.0f, b * Chord(x, a) - radius - 6.0f);
        const f32 pop = std::max(0.0f, (up - 0.93f) / 0.07f);
        const f32 sway = std::sin(g_Time * 2.3f + static_cast<f32>(own)) * 3.0f;
        DrawRound(drawing, f, "bolha", (x + sway) * f.scale, most * (1.0f - 1.65f * up) * f.scale, radius / 16.0f * (1.0f + 0.7f * pop), 0.0f, 1.0f,
                  std::min(1.0f, up * 6.0f) * (1.0f - pop) * 0.85f);
    }
}

// A picture round a disc's middle, stretched as the disc is
void DrawDisc(Drawing& drawing, const Frame& f, const char* name, f32 wide, f32 high, f32 light = 1.0f)
{
    const SpriteArt& art = g_Pieces[name];
    const f32 width = static_cast<f32>(art->width) / ArtScale * wide;
    const f32 height = static_cast<f32>(art->height) / ArtScale * high;
    drawing.Sprite(f, art, -width * 0.5f, -height * 0.5f, width, height, 0.0f, 1.0f, light);
}

void DrawSeaLine(Drawing& drawing, const Frame& at, const SeaLine& line, bool sinking, size_t index)
{
    const f32 in = std::max(line.in.value, 0.0f);
    if (in <= 0.0f)
    {
        return;
    }

    const f32 grow = std::clamp(line.grow.value, 0.0f, 1.3f);
    Frame f = at;
    f.scale *= sinking ? 0.8f + 0.2f * in : 0.45f + 0.55f * in;
    f.alpha *= std::min(1.0f, in * (sinking ? 1.0f : 1.5f));
    f.y += sinking ? (1.0f - in) * 26.0f : 0.0f;
    const f32 beat = line.selected ? 0.022f * std::sin(line.picked * 4.4f) * std::min(1.0f, line.picked * 2.0f) : 0.0f;
    const f32 size = line.size * (1.0f + line.more * grow + beat);
    const f32 wave = line.selected && !sinking ? 0.8f * std::exp(-line.picked * 2.2f) : 0.0f;
    if (line.drop)
    {
        // Afloat, each to its own beat; the picked one's water turns gold
        const f32 own = static_cast<f32>(index) * 1.7f;
        f.y += std::sin(g_Time * 1.5f + own) * 2.6f;
        f.angle += Wind(g_Time * 1.1f, own + 3.0f) * 1.6f * Degrees;
        f.scale *= 1.0f + 0.07f * grow;
        const f32 gold = std::clamp(grow * 1.3f, 0.0f, 1.0f);
        const f32 light = line.shown ? 1.0f : 0.66f;
        if (gold < 1.0f)
        {
            DrawDisc(drawing, f, "gota", line.a / DropA, line.b / DropB, light);
        }

        Frame over = f;
        over.alpha *= gold;
        DrawDisc(drawing, over, "gotaouro", line.a / DropA, line.b / DropB, light);
    }

    if (line.right.empty())
    {
        drawing.Text(f, line.text, line.style, size, 0.0f, 0.0f, 0.5f, wave, line.picked + 0.3f);
        return;
    }

    // A save: the level's name over what's done of the game and the time played
    drawing.Text(f, line.text, line.style, size, 0.0f, -line.b * 0.28f, 0.5f, wave, line.picked + 0.3f);
    drawing.Text(f, line.right, line.style, line.b * 0.62f, 0.0f, line.b * 0.5f, 0.5f, 0.0f, 0.0f);
}

void DrawSea(Drawing& drawing)
{
    const Sea& sea = g_Sea;
    const f32 logoGrow = std::max(sea.big.value, 0.0f);
    const f32 low = std::max(sea.low.value, 0.0f);
    Frame lower = {Middle + std::sin(g_Time * 0.7f + 1.0f) * 2.5f, LowY - (1.0f - low) * 215.0f + std::sin(g_Time * 1.15f) * 3.0f,
                   Wind(g_Time * 0.8f, 9.0f) * 0.9f * Degrees, 0.62f + 0.38f * low, std::clamp(low * 2.5f, 0.0f, 1.0f)};
    if (low > 0.02f)
    {
        const f32 a = std::max(sea.a.value, 60.0f);
        const f32 b = std::max(sea.b.value, 60.0f);
        DrawDisc(drawing, lower, "menorfundo", a / LowA, b / LowB);
        DrawWaves(drawing, lower, a, b, 2.0f);
        DrawBubbles(drawing, lower, a, b, 11, 400);
        DrawDisc(drawing, lower, "menorfrente", a / LowA, b / LowB);
    }

    auto place = [&](const SeaLine& line) {
        if (line.drop)
        {
            return Frame{line.x, line.y, 0.0f, 1.0f, 1.0f};
        }

        // (On the lower disc, moving with it)
        const f32 c = std::cos(lower.angle);
        const f32 s = std::sin(lower.angle);
        const f32 x = (line.x - Middle) * lower.scale;
        const f32 y = (line.y - LowY) * lower.scale;
        return Frame{lower.x + x * c - y * s, lower.y + x * s + y * c, lower.angle, lower.scale, lower.alpha};
    };
    auto draw = [&](bool drops) {
        for (size_t i = 0; i < sea.sinking.size(); i++)
        {
            if (sea.sinking[i].drop == drops)
            {
                DrawSeaLine(drawing, place(sea.sinking[i]), sea.sinking[i], true, i);
            }
        }

        // (The one picked over its neighbours)
        for (const bool picked : {false, true})
        {
            for (size_t i = 0; i < sea.lines.size(); i++)
            {
                if (sea.lines[i].drop == drops && sea.lines[i].selected == picked)
                {
                    DrawSeaLine(drawing, place(sea.lines[i]), sea.lines[i], false, i);
                }
            }
        }
    };
    draw(false);
    if (logoGrow > 0.02f)
    {
        const Frame f = {Middle, BigY + std::sin(g_Time * 0.95f + 2.0f) * 2.2f, Wind(g_Time * 0.7f, 4.0f) * 0.5f * Degrees, logoGrow,
                         std::clamp(logoGrow * 2.0f, 0.0f, 1.0f)};
        DrawDisc(drawing, f, "marfundo", 1.0f, 1.0f);
        const SpriteArt& ring = g_Pieces["anel"];
        for (int i = 0; i < 4; i++)
        {
            // Rings spreading from the logo's middle
            const f32 turn = g_Time * 0.16f + static_cast<f32>(i) * 0.25f;
            const f32 out = turn - std::floor(turn);
            Frame spread = f;
            spread.scale *= 0.12f + 0.88f * out;
            spread.alpha *= std::min(1.0f, out * 5.0f) * (1.0f - out) * 0.55f;
            const f32 width = static_cast<f32>(ring->width) / ArtScale;
            const f32 height = static_cast<f32>(ring->height) / ArtScale;
            drawing.Sprite(spread, ring, -width * 0.5f, -height * 0.5f, width, height);
        }

        DrawWaves(drawing, f, BigA, BigB, 5.0f);
        DrawBubbles(drawing, f, BigA, BigB, 15, 900);
        DrawDisc(drawing, f, "marfrente", 1.0f, 1.0f);
        DrawLogo(drawing, {f.x, f.y - 6.0f, 0.0f, f.scale, f.alpha}, 214.0f);
    }

    draw(true);
    for (const Bubble& bubble : sea.bubbles)
    {
        const f32 left = 1.0f - bubble.age / bubble.life;
        DrawRound(drawing, {0.0f, 0.0f, 0.0f, 1.0f, 1.0f}, "bolha", bubble.x, bubble.y, bubble.size * (1.3f - 0.3f * left), 0.0f, 1.0f, std::min(1.0f, left * 3.0f));
    }

    if (g_Loading.value > 0.02f)
    {
        // The loading screen's, in its corner
        DrawLogo(drawing, {250.0f, 118.0f, 0.0f, g_Loading.value, std::clamp(g_Loading.value * 2.0f, 0.0f, 1.0f)}, 170.0f);
    }
}

// The rows' places for the mouse and the touches (fractions of the picture)
void TellSeaPlaces()
{
    for (const SeaLine& line : g_Sea.lines)
    {
        if (line.row < 0 || static_cast<size_t>(line.row) >= g_Told.rows.size())
        {
            continue;
        }

        const f32 halfWidth = line.drop ? line.a : std::max(LineWidth(line) * 0.5f + 16.0f, 150.0f);
        const f32 halfHeight = line.drop ? line.b : line.size * 0.62f;
        f32 x0;
        f32 y0;
        f32 x1;
        f32 y1;
        ReferenceToWindowShare(line.x - halfWidth, line.y - halfHeight, &x0, &y0);
        ReferenceToWindowShare(line.x + halfWidth, line.y + halfHeight, &x1, &y1);
        const WoodRow& row = g_Told.rows[static_cast<size_t>(line.row)];
        RecordMenuRect(const_cast<MenuPage*>(row.page), row.item, x0, y0, x1, y1);
    }
}
