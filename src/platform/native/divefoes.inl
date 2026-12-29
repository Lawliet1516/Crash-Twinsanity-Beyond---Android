// The cave's animals (dive.cpp's, in its unnamed namespace): the beach's own pink fish as piranhas, its crabs, jellyfish of ours and
// the guardian, its blue fish grown huge. His spin beats them, their touch hurts him as the game's bites do
struct Beast
{
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
    f32 yaw = 0.0f;
    f32 vx = 0.0f, vy = 0.0f, vz = 0.0f;
    s32 life = 1;
    // Since it was hit, since it died (negative: alive), what it does now and since when
    f32 hit = 10.0f;
    f32 dead = -1.0f;
    u32 does = 0;
    f32 since = 0.0f;
};
std::vector<Beast> g_Beasts;

enum FoeKind : u32
{
    FoePiranha,
    FoeCrab,
    FoeJelly,
    FoeGuardian,
};
constexpr f32 FoeSizes[] = {0.62f, 0.60f, 0.60f, 1.9f};

bool GuardianAlive()
{
    for (size_t i = 0; i < g_Beasts.size(); i++)
    {
        if (g_Data.foes[i].kind == FoeGuardian && g_Beasts[i].dead < 0.0f)
        {
            return true;
        }
    }

    return false;
}

void ResetBeasts()
{
    g_Beasts.assign(g_Data.foes.size(), {});
    for (size_t i = 0; i < g_Beasts.size(); i++)
    {
        const Foe& foe = g_Data.foes[i];
        g_Beasts[i].x = foe.x;
        g_Beasts[i].y = foe.y;
        g_Beasts[i].z = foe.z;
        g_Beasts[i].life = foe.kind == FoeGuardian ? 3 : 1;
        // ($TWIN_DIVE_WON: the guardian beaten already, the tests')
        static const bool won = std::getenv("TWIN_DIVE_WON") != nullptr;
        if (won && foe.kind == FoeGuardian)
        {
            g_Beasts[i].dead = 5.0f;
        }
    }
}

// They swim, chase and are hit; he's hurt by what he touches and doesn't spin into
void StepBeasts(CharacterAgent* agent, f32 seconds, bool spins)
{
    Dive& dive = g_Dive;
    if (g_Beasts.size() != g_Data.foes.size())
    {
        ResetBeasts();
    }

    dive.hurt = std::max(0.0f, dive.hurt - seconds);
    const f32 hx = dive.x;
    const f32 hy = dive.y + Middle;
    const f32 hz = dive.z;
    for (size_t i = 0; i < g_Beasts.size(); i++)
    {
        const Foe& foe = g_Data.foes[i];
        Beast& beast = g_Beasts[i];
        if (beast.dead >= 0.0f)
        {
            beast.dead += seconds;
            continue;
        }

        // (Each cave's only while he's in it)
        if ((i >= g_Data.grottoFoes) == dive.swimming)
        {
            continue;
        }

        const f32 fx = hx - foe.x;
        const f32 fy = hy - foe.y;
        const f32 fz = hz - foe.z;
        if (fx * fx + fy * fy + fz * fz > 32.0f * 32.0f)
        {
            continue;
        }

        beast.hit += seconds;
        beast.since += seconds;
        const f32 dx = hx - beast.x;
        const f32 dy = hy - beast.y;
        const f32 dz = hz - beast.z;
        const f32 distance = std::max(0.01f, std::sqrt(dx * dx + dy * dy + dz * dz));
        const f32 seed = static_cast<f32>(i) * 1.7f;
        // Toward a place at a speed
        auto go = [&](f32 x, f32 y, f32 z, f32 speed, f32 rate) {
            const f32 ax = x - beast.x;
            const f32 ay = y - beast.y;
            const f32 az = z - beast.z;
            const f32 length = std::max(0.3f, std::sqrt(ax * ax + ay * ay + az * az));
            beast.vx = Toward(beast.vx, ax / length * speed, rate, seconds);
            beast.vy = Toward(beast.vy, ay / length * speed, rate, seconds);
            beast.vz = Toward(beast.vz, az / length * speed, rate, seconds);
        };
        if (foe.kind == FoePiranha)
        {
            const bool home = fx * fx + fz * fz < 11.0f * 11.0f;
            if (beast.does == 0 && distance < 7.5f && home && beast.since > 1.2f)
            {
                beast.does = 1;
                beast.since = 0.0f;
            }
            else if (beast.does == 1 && (!home || distance > 11.0f))
            {
                beast.does = 0;
                beast.since = 0.0f;
            }

            if (beast.does == 1)
            {
                go(hx, hy, hz, 4.7f, 2.6f);
            }
            else
            {
                const f32 angle = dive.time * 0.8f + seed;
                go(foe.x + std::cos(angle) * foe.reach * 0.55f, foe.y + 0.5f * std::sin(dive.time * 1.1f + seed), foe.z + std::sin(angle) * foe.reach * 0.55f, 2.4f, 2.0f);
            }
        }
        else if (foe.kind == FoeCrab)
        {
            // (Sideways along the floor, to him when he's low and near)
            const f32 swing = std::sin(dive.time * 0.75f + seed);
            const bool near = distance < 4.5f && dy < 1.6f;
            go(near ? hx : foe.x + std::cos(seed) * swing * foe.reach * 0.7f, foe.y, near ? hz : foe.z + std::sin(seed) * swing * foe.reach * 0.7f, near ? 2.3f : 1.7f, 5.0f);
            beast.vy = 0.0f;
            beast.y = foe.y;
        }
        else if (foe.kind == FoeJelly)
        {
            go(foe.x + 0.8f * std::cos(dive.time * 0.3f + seed), foe.y + 1.1f * std::sin(dive.time * 0.9f + seed), foe.z + 0.8f * std::sin(dive.time * 0.3f + seed), 1.0f, 2.0f);
        }
        else
        {
            // The guardian: round the hall, a stare, then straight at him
            constexpr f32 Round = 4.2f;
            constexpr f32 Stare = 0.9f;
            constexpr f32 Charge = 1.25f;
            const bool awake = fx * fx + fz * fz < 13.0f * 13.0f;
            if (beast.does == 0)
            {
                const f32 angle = dive.time * 0.55f;
                go(foe.x + std::cos(angle) * 7.0f, foe.y + 1.0f * std::sin(dive.time * 0.8f), foe.z + std::sin(angle) * 7.0f, 4.0f, 2.0f);
                if (awake && beast.since > Round)
                {
                    beast.does = 1;
                    beast.since = 0.0f;
                }
            }
            else if (beast.does == 1)
            {
                go(beast.x, beast.y, beast.z, 0.0f, 6.0f);
                beast.yaw += std::remainder(std::atan2(dx, dz) - beast.yaw, 2.0f * Pi) * (1.0f - std::exp(-7.0f * seconds));
                if (beast.since > Stare)
                {
                    beast.does = 2;
                    beast.since = 0.0f;
                    beast.vx = dx / distance * 10.5f;
                    beast.vy = dy / distance * 10.5f;
                    beast.vz = dz / distance * 10.5f;
                }
            }
            else if (beast.since > Charge)
            {
                beast.does = 0;
                beast.since = 0.0f;
            }
        }

        beast.x += beast.vx * seconds;
        beast.y += beast.vy * seconds;
        beast.z += beast.vz * seconds;
        f32 y = beast.y;
        // (Those of the cave he walks never leave their reach)
        const f32 ox = beast.x - foe.x;
        const f32 oz = beast.z - foe.z;
        const f32 out = std::sqrt(ox * ox + oz * oz);
        if (i >= g_Data.grottoFoes && out > foe.reach)
        {
            beast.x = foe.x + ox / out * foe.reach;
            beast.z = foe.z + oz / out * foe.reach;
        }
        else if (i < g_Data.grottoFoes)
        {
            KeepInCave(&beast.x, &y, &beast.z, FoeSizes[foe.kind] * 0.7f);
        }

        beast.y = foe.kind == FoeCrab ? foe.y : y;
        if (!(foe.kind == FoeGuardian && beast.does == 1) && beast.vx * beast.vx + beast.vz * beast.vz > 0.05f)
        {
            beast.yaw += std::remainder(std::atan2(beast.vx, beast.vz) - beast.yaw, 2.0f * Pi) * (1.0f - std::exp(-6.0f * seconds));
        }

        // Together: the spin's reach is longer than his body
        const f32 most = FoeSizes[foe.kind] + (spins ? 1.05f : 0.42f);
        const f32 low = foe.kind == FoeCrab ? 0.35f : 0.0f;
        const f32 ny = hy - (beast.y + low);
        if (dx * dx + ny * ny + dz * dz > most * most)
        {
            continue;
        }

        // (On his feet, falling on it does too)
        const bool stamps = i >= g_Data.grottoFoes && agent->velocity.y < -1.5f && dive.y > beast.y + 0.25f;
        if (spins || stamps)
        {
            if (stamps)
            {
                agent->velocity.y = 9.0f;
            }

            if (beast.hit > 0.8f)
            {
                beast.hit = 0.0f;
                beast.life--;
                beast.vx = -dx / distance * 7.0f;
                beast.vy = -dy / distance * 4.0f;
                beast.vz = -dz / distance * 7.0f;
                beast.does = 0;
                beast.since = 0.0f;
                if (beast.life <= 0)
                {
                    beast.dead = 0.0f;
                    const bool guardian = foe.kind == FoeGuardian;
                    if (g_AgentsGameController != nullptr)
                    {
                        g_AgentsGameController->oleg.wumpaToAdd += guardian ? 20 : 3;
                    }

                    Native::Log("dive: beaten, its kind %u", foe.kind);
                }
            }

            continue;
        }

        if (dive.hurt <= 0.0f && beast.hit > 0.8f)
        {
            dive.hurt = 1.9f;
            dive.vx = dx / distance * 7.0f;
            dive.vy = dy / distance * 4.0f;
            dive.vz = dz / distance * 7.0f;
            beast.does = 0;
            beast.since = 0.0f;
            ContactMessage message;
            message.point = {hx, hy, hz, 0.0f};
            message.hitKinds = foe.kind == FoeJelly ? HitElectric : HitBite;
            message.damage = 1;
            CallVirtual<void>(agent, agent->vtable, CharacterAgent::ContactSlot, &message, agent->instance, 1u);
            Native::Log("dive: bitten, its kind %u", foe.kind);
        }
    }
}
