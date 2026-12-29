#include "dive.h"

#include "native.h"

#include "game/agents.h"
#include "game/animation.h"
#include "game/characters.h"
#include "game/chunkdata.h"
#include "game/clock.h"
#include "game/gamecontroller.h"
#include "game/controllers.h"
#include "game/instances.h"
#include "game/lights.h"
#include "game/math.h"
#include "game/objectnode.h"
#include "game/place.h"
#include "game/player.h"
#include "game/reference.h"
#include "game/resources.h"
#include "platform/graphics.h"
#include "platform/math.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace NativeDive
{
namespace
{
constexpr u32 CrashOgi = 0;
// He as he spins: a figure of him and his whirl, then the suit made for it
constexpr u32 SpinnerOgi = 1;
constexpr u32 SpinnerOwn = 2;
constexpr u32 Joints = 51;
// The water's surface and how high a swimmer's middle is over his place
constexpr f32 Surface = -2.05f;
constexpr f32 Middle = 0.95f;
// The floor deeper than this is swum over, higher than that walked on again
constexpr f32 DeepEnough = -2.75f;
constexpr f32 Shallow = -2.5f;
constexpr f32 PoseRate = 25.0f;
constexpr f32 Pi = 3.14159265f;
// Head first the way he goes, face down
constexpr f32 Laid = 88.0f / 180.0f * Pi;

struct Quat
{
    f32 x, y, z, w;
};
struct JointPose
{
    Quat turn;
    f32 x, y, z;
};
struct Thing
{
    u32 model;
    f32 x, y, z, yaw, size, height;
};
struct Foe
{
    u32 kind;
    f32 x, y, z, reach;
};
struct Clip
{
    std::vector<JointPose> joints;
    u32 frames = 0;
};
enum ClipIndex : u32
{
    ClipSwim,
    ClipFloat,
    ClipCount,
};

struct Data
{
    bool read = false;
    bool good = false;
    std::vector<std::string> models;
    std::vector<s32> joints;
    f32 left = 0.0f, near = 0.0f, step = 1.0f;
    u32 across = 0, along = 0;
    std::vector<f32> heights;
    std::vector<Thing> things;
    Clip clips[ClipCount];
    // The cave under the island: the middles of its way and how wide it is there (w), its floor this share of that below, the first of
    // the things in it; and its animals
    std::vector<Vector4> cave;
    f32 caveFloor = 0.6f;
    size_t caveThings = 0;
    std::vector<Foe> foes;
    // The cave he walks, far under the island: the middles of its way and its width there (w), its first thing and animal; its mouth on
    // the beach (the way it faces in w), how far the same is there (its ring where it bends in w), its shore (the height of its sand in y, in w where on its way it begins)
    // and where in the sea that takes him
    std::vector<Vector4> grotto;
    size_t grottoThings = 0;
    size_t grottoFoes = 0;
    Vector4 mouth = {}, shift = {}, shore = {}, sea = {};
    // The spring crates of the cave he walks, each before a high wall
    std::vector<Vector4> springs;
    // Where the crate with the suit is, on that shore
    Vector4 crate = {};
};
Data g_Data;

struct Dive
{
    bool suited = false;
    bool swimming = false;
    f32 time = 0.0f;
    // His speed and the turn he leans up or down by
    f32 vx = 0.0f, vy = 0.0f, vz = 0.0f;
    f32 pitch = 0.0f;
    // How fast he turns and how far he banks with it; since his dash began; the camera's point and distance, easing after him
    f32 turning = 0.0f;
    f32 bank = 0.0f;
    f32 burst = 9.0f;
    Vector4 watched = {};
    f32 far = 5.4f;
    // His spin is the game's own, laid along the way he goes: whether he spins, and how far he's laid down (upright 0)
    bool spinning = false;
    f32 laid = 0.0f;
    // The suit's crate was there when last looked for
    bool crate = false;
    bool broken = false;
    // The camera as the scene was last drawn, and the way it looks; put elsewhere this frame, or carried by so much; fallen into a
    // hole already
    Vector4 seen = {};
    Vector4 looks = {};
    bool moved = false;
    bool carried = false;
    Vector4 by = {};
    bool fallen = false;
    // He swims at the cave's shore, still there: his place in all of the dive is the bay's (that and the shift, g_Data.sea) till the
    // camera's under too, and then he is in the bay; the height the camera comes down from
    bool shoring = false;
    f32 dip = -99.0f;
    // He spins, as last told
    bool twirls = false;
    // How fast he went up or down the frame before
    f32 rose = 0.0f;
    // Below a hole's edge: the camera stays where it was then, looking down at him
    bool falling = false;
    Vector4 eye = {};
    // The chests he opened (by their thing)
    std::vector<u8> opened;
    // Whether he's in the cave; until he can be hurt again; the way out taken (the screen white and back)
    bool inside = false;
    f32 hurt = 0.0f;
    f32 leaving = -1.0f;
    // How thick the bubbles round the camera are as he's taken up and out
    f32 swarm = 0.0f;
    // The keys he carries; the chest he tried without one, since when, and how long he's told of it
    u32 keys = 0;
    size_t locked = 0;
    f32 shaken = 10.0f;
    // The lives a chest still gives, one after another, and when the next
    u32 lives = 0;
    f32 lifeIn = 0.0f;
    // How much of the pose is the dive's, and each clip's share and frame
    f32 share = 0.0f;
    f32 shares[ClipCount] = {0.0f, 1.0f};
    f32 frames[ClipCount] = {};
    // The camera: the way it looks (behind him), how far round and over the stick has it, since the stick was let go
    f32 view = 0.0f;
    f32 aside = 0.0f;
    f32 over = 0.0f;
    f32 let = 0.0f;
    const void* animator = nullptr;
    const GameOGI* ogi = nullptr;
    // His own skeleton, which has our models (as he spins he's another)
    const GameOGI* crash = nullptr;
    bool posing = false;
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
};
Dive g_Dive;
// How deep the camera was when the scene was last drawn (the overlay's thread reads it)
std::atomic<f32> g_CameraDepth = 0.0f;
std::atomic<s32> g_KeysShown = -1;
std::atomic<bool> g_LockedShown = false;
std::atomic<bool> g_GuardedShown = false;

InstanceContext* Player()
{
    return g_PlayerInstance != nullptr ? static_cast<InstanceContext*>(g_PlayerInstance->object) : nullptr;
}

const Data& Read()
{
    Data& data = g_Data;
    if (data.read)
    {
        return data;
    }

    data.read = true;
    const char* path = std::getenv("TWIN_DIVE");
    FILE* file = path != nullptr && path[0] != '\0' ? std::fopen(path, "rb") : nullptr;
    if (file == nullptr)
    {
        return data;
    }

    bool good = true;
    auto take = [&](void* into, size_t size) { good = good && std::fread(into, 1, size, file) == size; };
    char magic[4] = {};
    u32 count = 0;
    take(magic, 4);
    take(&count, 4);
    good = good && std::memcmp(magic, "MRG2", 4) == 0 && count < 200;
    for (u32 i = 0; good && i < count; i++)
    {
        char name[17] = {};
        s32 joint = 0;
        u32 size = 0;
        take(name, 16);
        u32 material = 0;
        take(&joint, 4);
        take(&material, 4);
        take(&size, 4);
        good = good && std::fseek(file, static_cast<long>(size), SEEK_CUR) == 0;
        data.models.push_back(name);
        data.joints.push_back(joint);
    }

    take(&data.left, 4);
    take(&data.near, 4);
    take(&data.step, 4);
    take(&data.across, 4);
    take(&data.along, 4);
    good = good && data.across > 1 && data.along > 1 && data.across < 1000 && data.along < 1000;
    if (good)
    {
        data.heights.resize(static_cast<size_t>(data.across) * data.along);
        take(data.heights.data(), data.heights.size() * sizeof(f32));
    }

    u32 things = 0;
    take(&things, 4);
    good = good && things < 5000;
    if (good)
    {
        data.things.resize(things);
        take(data.things.data(), things * sizeof(Thing));
    }

    u32 clips = 0;
    take(&clips, 4);
    good = good && clips == ClipCount;
    for (u32 i = 0; good && i < ClipCount; i++)
    {
        char name[16];
        take(name, 16);
        take(&data.clips[i].frames, 4);
        good = good && data.clips[i].frames != 0 && data.clips[i].frames < 1000;
        if (good)
        {
            data.clips[i].joints.resize(static_cast<size_t>(data.clips[i].frames) * Joints);
            take(data.clips[i].joints.data(), data.clips[i].joints.size() * sizeof(JointPose));
        }
    }

    u32 cave = 0;
    f32 caveThings = 0.0f;
    take(&cave, 4);
    take(&data.caveFloor, 4);
    take(&caveThings, 4);
    good = good && cave > 1 && cave < 2000;
    if (good)
    {
        data.cave.resize(cave);
        take(data.cave.data(), cave * sizeof(Vector4));
        data.caveThings = static_cast<size_t>(caveThings);
    }

    u32 foes = 0;
    take(&foes, 4);
    good = good && foes < 500;
    if (good)
    {
        data.foes.resize(foes);
        take(data.foes.data(), foes * sizeof(Foe));
    }

    u32 grotto = 0;
    f32 grottoThings = 0.0f;
    f32 grottoFoes = 0.0f;
    take(&grotto, 4);
    take(&grottoThings, 4);
    take(&grottoFoes, 4);
    good = good && grotto > 2 && grotto < 2000;
    if (good)
    {
        data.grotto.resize(grotto);
        take(data.grotto.data(), grotto * sizeof(Vector4));
        data.grottoThings = static_cast<size_t>(grottoThings);
        data.grottoFoes = static_cast<size_t>(grottoFoes);
        take(&data.mouth, sizeof(Vector4));
        take(&data.shift, sizeof(Vector4));
        take(&data.shore, sizeof(Vector4));
        take(&data.sea, sizeof(Vector4));
    }

    // (The game's own things last, the suit's crate first of them; the file's last word where they are)
    u32 list = 0;
    u32 items = 0;
    good = good && std::fseek(file, -4, SEEK_END) == 0;
    take(&list, 4);
    good = good && std::fseek(file, static_cast<long>(list), SEEK_SET) == 0;
    take(&items, 4);
    good = good && items != 0;
    u32 object = 0;
    take(&object, 4);
    take(&data.crate, 12);
    // (The way it faces in w, once its record's last word is read)
    for (u32 i = 1; i < items && good; i++)
    {
        constexpr u32 IronSpringCrate = 14;
        s32 yaw = 0;
        Vector4 at = {};
        take(&yaw, 4);
        if (i == 1)
        {
            data.crate.w = static_cast<f32>(yaw) / 65536.0f * 2.0f * Pi;
        }

        take(&object, 4);
        take(&at, 12);
        if (object == IronSpringCrate && at.y < -40.0f)
        {
            data.springs.push_back(at);
        }
    }


    std::fclose(file);
    for (const Thing& thing : data.things)
    {
        good = good && thing.model < data.models.size();
    }

    data.good = good;
    Native::Log(good ? "dive: %zu models, %zu things on the sea floor" : "dive: its file isn't good (%zu models, %zu things)", data.models.size(),
                data.things.size());
    return data;
}

// The sea floor's height
f32 Floor(f32 x, f32 z)
{
    const Data& data = g_Data;
    const f32 across = std::clamp((x - data.left) / data.step, 0.0f, static_cast<f32>(data.across) - 1.001f);
    const f32 along = std::clamp((z - data.near) / data.step, 0.0f, static_cast<f32>(data.along) - 1.001f);
    const u32 i = static_cast<u32>(across);
    const u32 k = static_cast<u32>(along);
    const f32 u = across - static_cast<f32>(i);
    const f32 v = along - static_cast<f32>(k);
    const f32* row = &data.heights[static_cast<size_t>(k) * data.across + i];
    const f32* next = row + data.across;
    return (row[0] * (1.0f - u) + row[1] * u) * (1.0f - v) + (next[0] * (1.0f - u) + next[1] * u) * v;
}

// How far a place is inside the cave (its walls 0, outside negative), and the nearest of its middles
f32 CaveRoom(f32 x, f32 y, f32 z, size_t* nearest = nullptr)
{
    f32 best = -1e9f;
    for (size_t i = 0; i < g_Data.cave.size(); i++)
    {
        const Vector4& c = g_Data.cave[i];
        const f32 dx = x - c.x;
        const f32 dy = y - c.y;
        const f32 dz = z - c.z;
        const f32 room = c.w - std::sqrt(dx * dx + dy * dy + dz * dz);
        if (room > best)
        {
            best = room;
            if (nearest != nullptr)
            {
                *nearest = i;
            }
        }
    }

    return best;
}

// A place kept off the cave's walls and floor by a body's size: whether it was moved
bool KeepInCave(f32* x, f32* y, f32* z, f32 body)
{
    if (g_Data.cave.empty())
    {
        return false;
    }

    // (The nearest of its middles, whose width it has across there)
    size_t i = 0;
    f32 nearest = 1e30f;
    for (size_t k = 0; k < g_Data.cave.size(); k++)
    {
        const f32 ox = *x - g_Data.cave[k].x;
        const f32 oy = *y - g_Data.cave[k].y;
        const f32 oz = *z - g_Data.cave[k].z;
        if (const f32 square = ox * ox + oy * oy + oz * oz; square < nearest)
        {
            nearest = square;
            i = k;
        }
    }

    const Vector4& c = g_Data.cave[i];
    const f32 dx = *x - c.x;
    const f32 dy = *y - c.y;
    const f32 dz = *z - c.z;
    const f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    // (The walls come in by a sixth in places)
    const f32 most = std::max(0.2f, c.w * 0.86f - body);
    bool moved = false;
    if (distance > most)
    {
        *x = c.x + dx / distance * most;
        *y = c.y + dy / distance * most;
        *z = c.z + dz / distance * most;
        moved = true;
    }

    // (Its end is a wall across the last of its middles, not the round of it)
    const size_t last = g_Data.cave.size() - 1;
    if (i + 6 > last)
    {
        const Vector4& end = g_Data.cave[last];
        const Vector4& before = g_Data.cave[last - 1];
        const f32 ax = end.x - before.x;
        const f32 az = end.z - before.z;
        const f32 length = std::max(0.01f, std::sqrt(ax * ax + az * az));
        const f32 past = ((*x - end.x) * ax + (*z - end.z) * az) / length + body + 0.3f;
        if (past > 0.0f)
        {
            *x -= ax / length * past;
            *z -= az / length * past;
            moved = true;
        }
    }

    const f32 lowest = c.y - g_Data.caveFloor * c.w + body;
    if (*y < lowest)
    {
        *y = lowest;
        moved = true;
    }

    return moved;
}

bool OnMap(f32 x, f32 z)
{
    const Data& data = g_Data;
    return x > data.left + 4.0f && z > data.near + 4.0f && x < data.left + data.step * static_cast<f32>(data.across - 1) - 2.0f &&
           z < data.near + data.step * static_cast<f32>(data.along - 1);
}

bool AtBeach(const ChunkData* chunk)
{
    const char* name = chunk != nullptr ? chunk->name.string : nullptr;
    if (name == nullptr)
    {
        return false;
    }

    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.find("hub\\beach") != std::string::npos || lower.find("hub/beach") != std::string::npos;
}

// Crash's skeleton with our models after its own
bool Ours(const GameOGI* ogi)
{
    return ogi != nullptr && ogi->id == CrashOgi && ogi->jointCount == Joints && g_Data.good && ogi->rigidModelCount == g_Data.models.size();
}

// Him as he spins, with the suit after its own models
bool Spinner(const GameOGI* ogi)
{
    return ogi != nullptr && ogi->id == SpinnerOgi && g_Data.good && ogi->rigidModelCount > SpinnerOwn;
}

Quat Times(const Quat& a, const Quat& b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Quat Between(const Quat& a, Quat b, f32 share)
{
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f)
    {
        b = {-b.x, -b.y, -b.z, -b.w};
    }

    Quat q = {a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share, a.w + (b.w - a.w) * share};
    const f32 length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return length > 1e-6f ? Quat{q.x / length, q.y / length, q.z / length, q.w / length} : a;
}

JointPose Between(const JointPose& a, const JointPose& b, f32 share)
{
    return {Between(a.turn, b.turn, share), a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share};
}

JointPose At(const Clip& clip, f32 frame, u32 joint)
{
    const u32 now = static_cast<u32>(frame) % clip.frames;
    const u32 next = (now + 1) % clip.frames;
    return Between(clip.joints[now * Joints + joint], clip.joints[next * Joints + joint], frame - std::floor(frame));
}

f32 Toward(f32 value, f32 goal, f32 rate, f32 seconds)
{
    return goal + (value - goal) * std::exp(-rate * seconds);
}

f32 Hash(u32 n)
{
    u32 x = n * 374761393u + 668265263u;
    x = (x ^ (x >> 13)) * 1274126177u;
    return static_cast<f32>((x ^ (x >> 16)) & 0xFFFF) / 65535.0f;
}

void Put(InstanceContext* instance, f32 x, f32 y, f32 z)
{
    ObjectPlace* place = instance->place;
    place->SyncPosition();
    Vector4 at = {x, y, z, 1.0f};
    if (place->MoveTo(&at))
    {
        QueueObject(instance);
    }
}

void Turn(InstanceContext* instance, f32 radians)
{
    s32 yaw;
    AngleFrom(&yaw, radians, AngleRadians);
    if (yaw == 0)
    {
        return;
    }

    ObjectPlace* place = instance->place;
    place->SyncRotation();
    place->MarkTurned();
    Vector4 rotation;
    RotationFromYaw(&rotation, &yaw);
    MultiplyRotations(&rotation, &rotation, &place->rotation);
    place->rotation = rotation;
    QueueObject(instance);
}
}

namespace
{
#include "divefoes.inl"
#include "divegrotto.inl"

// Out of the rocks, the chests and the game's crates (not those he spins into); a chest he spins into opens with a key, its lives his
bool KeptOut(InstanceContext* instance, f32* x, f32* y, f32* z, bool spins)
{
    constexpr f32 Body = 0.45f;
    bool kept = false;
    // A ball's middle at (cx, cy, cz)
    auto keep = [&](f32 cx, f32 cy, f32 cz, f32 radius) {
        const f32 dx = *x - cx;
        const f32 dy = *y + Middle - cy;
        const f32 dz = *z - cz;
        const f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        const f32 most = radius + Body;
        if (distance < most && distance > 0.01f)
        {
            *x = cx + dx / distance * most;
            *y = cy + dy / distance * most - Middle;
            *z = cz + dz / distance * most;
            kept = true;
        }
    };
    g_Dive.opened.resize(g_Data.things.size());
    for (size_t i = 0; i < g_Data.things.size(); i++)
    {
        const Thing& thing = g_Data.things[i];
        const f32 dx = *x - thing.x;
        const f32 dz = *z - thing.z;
        if (dx * dx + dz * dz > 25.0f)
        {
            continue;
        }

        const std::string& name = g_Data.models[thing.model];
        if (name == "rochedo")
        {
            // (A tall one: the ball at his height, narrower to its top)
            const f32 up = std::clamp((*y + Middle - thing.y) / thing.size, 0.0f, 5.0f);
            const f32 wide = 1.5f * std::sqrt(std::max(0.0f, 1.0f - (up - 1.6f) * (up - 1.6f) / (3.5f * 3.5f)));
            if (wide > 0.1f)
            {
                keep(thing.x, std::min(*y + Middle, thing.y + 5.0f * thing.size), thing.z, wide * thing.size);
            }
        }
        else if (name == "colunaa" || name == "arcoa")
        {
            // (A column, or an arch's two)
            const f32 up = *y + Middle - thing.y;
            const f32 apart = name == "arcoa" ? 1.9f * thing.size : 0.0f;
            for (const f32 side : {-1.0f, 1.0f})
            {
                if (up < 4.2f * thing.size)
                {
                    keep(thing.x + side * apart * std::cos(thing.yaw), *y + Middle, thing.z - side * apart * std::sin(thing.yaw), 0.80f * thing.size);
                }
            }
        }
        else if (name == "chave")
        {
            const f32 dy = *y + Middle - thing.y;
            constexpr f32 Reach = 1.35f;
            if (g_Dive.opened[i] == 0 && dx * dx + dy * dy + dz * dz < Reach * Reach)
            {
                g_Dive.opened[i] = 1;
                g_Dive.keys++;
                Native::Log("dive: a key, %u with him", g_Dive.keys);
            }
        }
        else if (name == "bloco")
        {
            keep(thing.x, thing.y + 0.5f * thing.size, thing.z, 0.85f * thing.size);
        }
        else if (name.rfind("pedra", 0) == 0)
        {
            keep(thing.x, thing.y + 0.2f * thing.size, thing.z, 0.82f * thing.size);
        }
        else if (name == "bau")
        {
            const f32 dy = *y + Middle - thing.y;
            const f32 Reach = 1.4f + 0.95f * thing.size;
            // (The hall's great one is the guardian's)
            const bool guarded = thing.size > 1.4f && GuardianAlive();
            if (spins && guarded && dx * dx + dy * dy + dz * dz < Reach * Reach * 2.0f)
            {
                g_Dive.locked = i;
                g_Dive.shaken = g_Dive.shaken > 0.6f ? 0.0f : g_Dive.shaken;
                g_GuardedShown = true;
                keep(thing.x, thing.y + 0.4f * thing.size, thing.z, 0.8f * thing.size);
                continue;
            }

            g_GuardedShown = spins ? false : g_GuardedShown.load();
            if (spins && g_Dive.opened[i] == 0 && g_Dive.keys == 0 && dx * dx + dy * dy + dz * dz < Reach * Reach)
            {
                g_Dive.locked = i;
                g_Dive.shaken = g_Dive.shaken > 0.6f ? 0.0f : g_Dive.shaken;
            }

            if (spins && g_Dive.opened[i] == 0 && g_Dive.keys != 0 && dx * dx + dy * dy + dz * dz < Reach * Reach && g_AgentsGameController != nullptr)
            {
                constexpr u32 Lives = 3;
                g_Dive.opened[i] = 1;
                g_Dive.keys--;
                g_Dive.lives += Lives;
                g_Dive.lifeIn = 0.35f;
                Native::Log("dive: a chest opened");
            }

            keep(thing.x, thing.y + 0.4f * thing.size, thing.z, 0.8f * thing.size);
        }
    }

    if (!spins)
    {
        constexpr u16 Most = 16;
        void* results[Most];
        InstanceQuery query = {};
        query.results = results;
        query.most = Most;
        query.distance = 1e30f;
        query.bits.value = InstanceQueryBits::AllWanted;
        query.unwantedFlags = ReferencedObjectFlags::Asleep;
        Vector4 sphere = {*x, *y + Middle, *z, 1.0f};
        if (ChunkInstancesInSphere(instance->chunk, &sphere, 1u << NodeCrate, &query, 1) != 0)
        {
            for (u32 i = 0; i < query.count; i++)
            {
                ObjectPlace* place = static_cast<InstanceContext*>(query.results[i])->place;
                place->SyncPosition();
                keep(place->position.x, place->position.y + 0.5f, place->position.z, 0.6f);
            }
        }
    }

    return kept;
}
}

namespace
{
// Where the cave's shore is in the bay
constexpr Vector4 Landing = {-17.0f, -2.05f, -90.0f, 1.0f};

// The camera and what he keeps of where he was moved with him (characterframe.cpp has the camera's: Carried)
void Carry(CharacterAgent* agent, const Vector4& by)
{
    Dive& dive = g_Dive;
    dive.by = {by.x, by.y, by.z, 0.0f};
    dive.carried = true;
    for (Vector4* point : {&agent->lastPosition, &agent->groundPoint, &agent->fallStart, &dive.seen, &dive.eye})
    {
        point->x += by.x;
        point->y += by.y;
        point->z += by.z;
    }
}
}

bool Swims(CharacterAgent* agent, f32 seconds, bool spins, f32 lookX, f32 lookY)
{
    InstanceContext* instance = agent->instance;
    if (instance != Player() || !Read().good)
    {
        return false;
    }

    Dive& dive = g_Dive;
    if (!AtBeach(instance->chunk))
    {
        if (dive.suited || dive.swimming || dive.broken || !dive.opened.empty())
        {
            dive = {};
        }

        return false;
    }

    static const bool given = std::getenv("TWIN_DIVE_SUIT") != nullptr;
    dive.suited = dive.suited || given;
    ObjectPlace* place = instance->place;
    // $TWIN_DIVE_AT=X,Y,Z: put there once, a second into play (the tests')
    static const char* where = std::getenv("TWIN_DIVE_AT");
    if (where != nullptr && dive.time > 1.0f)
    {
        Vector4 to = {0.0f, 0.0f, 0.0f, 1.0f};
        if (std::sscanf(where, "%f,%f,%f", &to.x, &to.y, &to.z) == 3)
        {
            Put(instance, to.x, to.y, to.z);
            // (In the cave he walks, the way it goes)
            size_t next = 0;
            f32 best = 1e30f;
            for (size_t i = 0; to.y < -40.0f && i + 3 < g_Data.grotto.size(); i++)
            {
                const f32 dx = to.x - g_Data.grotto[i].x;
                const f32 dz = to.z - g_Data.grotto[i].z;
                if (dx * dx + dz * dz < best)
                {
                    best = dx * dx + dz * dz;
                    next = i + 3;
                }
            }

            // (On the beach by the cave, to its mouth)
            const f32 mx = g_Data.mouth.x - to.x;
            const f32 mz = g_Data.mouth.z - to.z;
            if (to.y > -5.0f && mx * mx + mz * mz < 30.0f * 30.0f)
            {
                PutFacing(instance, to, std::atan2(mx, mz));
                dive.moved = true;
            }

            if (to.y < -5.0f && next == 0)
            {
                PutFacing(instance, to, 0.0f);
            }

            if (next != 0)
            {
                PutFacing(instance, to, std::atan2(g_Data.grotto[next].x - to.x, g_Data.grotto[next].z - to.z));
                dive.moved = true;
            }
        }

        // ($TWIN_DIVE_THEN: then there, two and a half seconds into play)
        where = nullptr;
    }

    // $TWIN_DIVE_TOUR=X,Y,Z,DEGREES;...: put in each of those in turn, facing that way, 1.6 s apart (the tests', to see places)
    static const char* tour = std::getenv("TWIN_DIVE_TOUR");
    static f32 stop = 1.0f;
    if (tour != nullptr && dive.time > stop)
    {
        Vector4 to = {0.0f, 0.0f, 0.0f, 1.0f};
        f32 degrees = 0.0f;
        if (std::sscanf(tour, "%f,%f,%f,%f", &to.x, &to.y, &to.z, &degrees) == 4)
        {
            PutFacing(instance, to, degrees / 180.0f * Pi);
            dive.moved = true;
            Native::Log("dive: the tour at (%.0f, %.0f)", to.x, to.z);
        }

        stop += 1.6f;
        tour = std::strchr(tour, ';');
        tour = tour != nullptr ? tour + 1 : nullptr;
    }

    static const char* then = std::getenv("TWIN_DIVE_THEN");
    if (then != nullptr && dive.time > 2.5f)
    {
        Vector4 to = {0.0f, 0.0f, 0.0f, 1.0f};
        if (std::sscanf(then, "%f,%f,%f", &to.x, &to.y, &to.z) == 3)
        {
            Put(instance, to.x, to.y, to.z);
        }

        then = nullptr;
    }

    RotateAndTranslate(place);
    Vector4 at = place->position;
    const Vector4& sea = g_Data.sea;
    dive.twirls = spins;
    dive.shoring = dive.shoring && dive.swimming;
    if (dive.shoring)
    {
        at = {at.x + sea.x, at.y + sea.y, at.z + sea.z, 1.0f};
    }

    static const bool traced = std::getenv("TWIN_DIVE_TRACE") != nullptr;
    if (traced && std::floor(dive.time * 2.0f) != std::floor((dive.time + seconds) * 2.0f))
    {
        Native::Log("dive: at (%.1f, %.1f, %.1f), the floor %.1f, %s", at.x, at.y, at.z, Floor(at.x, at.z), dive.swimming ? "swimming" : "on foot");
    }

    auto* model = static_cast<ModelNode*>(GetGameNode(&instance->nodes, NodeModel));
    dive.animator = model != nullptr ? model->animator : nullptr;
    dive.ogi = model != nullptr ? model->ogi : nullptr;
    dive.crash = Ours(dive.ogi) ? dive.ogi : dive.crash;
    static const GameOGI* last = nullptr;
    if (dive.ogi != last && dive.ogi != nullptr)
    {
        last = dive.ogi;
        Native::Log("dive: his skeleton 0x%X, %u joints, %u rigid models, a skin %u, blended %u", last->id, last->jointCount, last->rigidModelCount, last->hasSkin,
                    last->hasBlendSkin);
    }

    dive.time += seconds;
    dive.swarm = std::max(0.0f, dive.swarm - (dive.leaving < 0.0f ? seconds * 1.1f : 0.0f));

    if (dive.swimming && (std::fabs(at.x - dive.x) > 9.0f || std::fabs(at.z - dive.z) > 9.0f || std::fabs(at.y - dive.y) > 9.0f))
    {
        // Put elsewhere (he died): not in the water any more, unless that's in it
        dive.swimming = false;
        dive.inside = false;
        ResetBeasts();
    }

    if (!dive.swimming)
    {
        // A crate with the suit broken by him: the suit's on him as he spins
        const Vector4& crate = g_Data.crate;
        const f32 dx = at.x - crate.x;
        const f32 dy = at.y - crate.y;
        const f32 dz = at.z - crate.z;
        if (!dive.suited && dx * dx + dy * dy + dz * dz < 12.0f * 12.0f)
        {
            constexpr u16 Most = 32;
            void* results[Most];
            InstanceQuery query = {};
            query.results = results;
            query.most = Most;
            query.distance = 1e30f;
            query.bits.value = InstanceQueryBits::AllWanted;
            query.unwantedFlags = ReferencedObjectFlags::Asleep;
            Vector4 sphere = {crate.x, crate.y + 0.5f, crate.z, 0.6f};
            const bool there = ChunkInstancesInSphere(instance->chunk, &sphere, 1u << NodeCrate, &query, 1) != 0 && query.count != 0;
            // (Broken by his spin: the suit's on him while he still spins. Once lost, another crate's where that one was)
            dive.broken = dive.broken || (dive.crate && !there);
            constexpr f32 Near = 1.9f;
            if (dive.broken && spins && dx * dx + dz * dz < Near * Near && std::fabs(dy) < 1.5f)
            {
                dive.suited = true;
                Native::Log("dive: the suit on");
            }

            dive.crate = there;
        }

        dive.share = Toward(dive.share, 0.0f, 9.0f, seconds);
        // (On land his spin's upright, one begun in the water too)
        dive.laid = 0.0f;
        g_KeysShown = -1;
        g_LockedShown = false;
        const bool sinks = WalksGrotto(agent, seconds, spins, at);
        if (sinks)
        {
            at = {at.x + sea.x, at.y + sea.y, at.z + sea.z, 1.0f};
        }
        else if (at.y < GrottoTop)
        {
            return false;
        }

        const bool caved = CaveRoom(at.x, at.y + Middle, at.z) > 0.2f && at.y < -6.0f;
        if (!sinks && (!dive.suited || (!caved && (!OnMap(at.x, at.z) || Floor(at.x, at.z) > DeepEnough || at.y > -1.2f))))
        {
            return false;
        }

        dive.swimming = true;
        dive.inside = caved && !(OnMap(at.x, at.z) && at.y + Middle > Floor(at.x, at.z) + 0.75f);
        dive.x = at.x;
        dive.y = at.y;
        dive.z = at.z;
        dive.vx = agent->velocity.x * 0.5f;
        dive.vy = -1.0f;
        dive.vz = agent->velocity.z * 0.5f;
        dive.spinning = false;
        const Vector4 facing = *RowOf(&place->matrix, 2);
        dive.view = std::atan2(facing.x, facing.z);
        dive.aside = 0.0f;
        dive.over = 0.0f;
        dive.shoring = sinks;
        dive.dip = -99.0f;
        if (sinks)
        {
            // On from where the camera is, with the way he was going
            const Vector4 eye = {dive.seen.x + sea.x, dive.seen.y + sea.y, dive.seen.z + sea.z, 1.0f};
            const Vector4 watch = {at.x, at.y + Middle + 0.35f, at.z, 1.0f};
            const f32 dx = watch.x - eye.x;
            const f32 dy = watch.y - eye.y;
            const f32 dz = watch.z - eye.z;
            const f32 flat = std::sqrt(dx * dx + dz * dz);
            constexpr f32 Down = 0.20f;
            dive.watched = watch;
            dive.far = std::clamp(std::sqrt(flat * flat + dy * dy), 3.0f, 9.0f);
            dive.view = std::atan2(dx, dz);
            dive.over = std::clamp(std::atan2(-dy, flat) - Down, -0.75f, 0.95f);
            dive.dip = eye.y;
            dive.vx = agent->velocity.x * 0.8f;
            dive.vz = agent->velocity.z * 0.8f;
            dive.let = 1.0f;
        }

        Native::Log("dive: in the water at (%.1f, %.1f, %.1f)", at.x, at.y, at.z);
    }

    // The stick turns him and drives him on; cross up, circle down, and his spin drives him ahead
    const CharacterButtons& buttons = agent->buttons;
    const f32 push = std::min(1.0f, std::sqrt(buttons.moveX * buttons.moveX + buttons.moveZ * buttons.moveZ));
    dive.spinning = spins;
    dive.shaken += seconds;
    dive.lifeIn -= seconds;
    if (dive.lives != 0 && dive.lifeIn <= 0.0f && g_AgentsGameController != nullptr)
    {
        // (The game's own extra life: its head across the screen, its sound)
        constexpr f32 Apart = 0.75f;
        dive.lives--;
        dive.lifeIn = Apart;
        g_AgentsGameController->oleg.AddLives(1, 1);
        Native::Log("dive: a life from the chest");
    }

    g_KeysShown = static_cast<s32>(dive.keys);
    g_LockedShown = dive.shaken < 2.6f;
    const bool dashing = dive.spinning;
    if (push > 0.05f)
    {
        // (He leans into his turns: they start and end softly)
        const f32 most = dashing ? 2.0f : 3.6f;
        dive.turning = Toward(dive.turning, std::clamp(buttons.turn * Pi * 5.0f, -most, most), 7.0f, seconds);
    }
    else
    {
        dive.turning = Toward(dive.turning, 0.0f, 5.0f, seconds);
    }

    if (std::fabs(dive.turning) > 0.01f)
    {
        Turn(instance, dive.turning * seconds);
        RotateAndTranslate(place);
    }

    dive.bank = Toward(dive.bank, std::clamp(dive.turning * 0.17f, -0.55f, 0.55f), 4.5f, seconds);
    dive.burst = dashing ? dive.burst + seconds : -seconds;

    const Vector4 ahead = *RowOf(&place->matrix, 2);
    const f32 rise = (buttons.cross > 0.0f ? 1.0f : 0.0f) - (buttons.circle > 0.0f ? 1.0f : 0.0f);
    // Each beat of his flippers pushes him on; his dash leaps off and slows, and what speed he has he glides on when he stops. He goes
    // the way the camera looks, up or down too
    const f32 beat = dive.frames[ClipSwim] / static_cast<f32>(std::max(1u, g_Data.clips[ClipSwim].frames)) * 4.0f * Pi;
    const f32 speed = dashing ? 11.5f + 8.0f * std::exp(-std::max(dive.burst, 0.0f) * 3.2f) : 7.0f * push * (1.0f + 0.16f * std::sin(beat));
    const f32 going2 = dive.vx * ahead.x + dive.vz * ahead.z;
    const f32 rate = dashing ? 11.0f : going2 > speed + 0.3f ? 1.5f : 3.4f;
    const f32 slope = std::clamp(dive.over, -0.75f, 0.95f);
    const f32 climb = dashing ? rise * 5.5f - std::sin(slope) * 7.0f
                              : rise * 5.2f - std::sin(slope) * 6.0f * push + (push < 0.05f ? 0.22f * std::sin(dive.time * 1.5f) : 0.0f);
    dive.vx = Toward(dive.vx, ahead.x * speed, rate, seconds);
    dive.vz = Toward(dive.vz, ahead.z * speed, rate, seconds);
    dive.vy = Toward(dive.vy, climb, std::fabs(climb) > std::fabs(dive.vy) ? 4.0f : 2.4f, seconds);

    // The camera behind him, round him with its stick; let go of, back behind him
    const f32 facing = std::atan2(ahead.x, ahead.z);
    dive.view += std::remainder(facing - dive.view, 2.0f * Pi) * (1.0f - std::exp(-(dashing ? 4.5f : 2.7f) * seconds));
    const bool looks = lookX * lookX + lookY * lookY > 0.01f;
    dive.let = looks ? 0.0f : dive.let + seconds;
    if (looks)
    {
        dive.aside = std::clamp(dive.aside + lookX * 2.6f * seconds, -Pi, Pi);
        dive.over = std::clamp(dive.over + lookY * 1.6f * seconds, -0.75f, 0.95f);
    }
    else if (dive.let > 0.5f)
    {
        dive.aside = Toward(dive.aside, 0.0f, push > 0.05f ? 2.0f : 1.0f, seconds);
        dive.over = Toward(dive.over, 0.0f, push > 0.05f ? 1.1f : 0.6f, seconds);
    }

    // What the camera watches eases after him, and it falls back as he dashes
    const Vector4 watch = {at.x, at.y + Middle + 0.35f, at.z, 1.0f};
    const f32 off = std::fabs(watch.x - dive.watched.x) + std::fabs(watch.y - dive.watched.y) + std::fabs(watch.z - dive.watched.z);
    dive.watched.x = off > 8.0f ? watch.x : Toward(dive.watched.x, watch.x, 9.0f, seconds);
    dive.watched.y = off > 8.0f ? watch.y : Toward(dive.watched.y, watch.y, 6.0f, seconds);
    dive.watched.z = off > 8.0f ? watch.z : Toward(dive.watched.z, watch.z, 9.0f, seconds);
    dive.far = Toward(dive.far, dashing ? 6.6f : dive.inside ? 5.0f : 5.6f, 2.5f, seconds);

    // Where that takes him: along the floor when it rises gently, stopped where it's a wall, under the surface
    auto free = [&](f32 x, f32 z) { return dive.inside || CaveRoom(x, at.y + Middle, z) > 0.5f || (OnMap(x, z) && Floor(x, z) < at.y + 1.0f); };
    f32 x = at.x + dive.vx * seconds;
    f32 z = at.z + dive.vz * seconds;
    if (!free(x, z))
    {
        if (free(x, at.z))
        {
            z = at.z;
            dive.vz = 0.0f;
        }
        else if (free(at.x, z))
        {
            x = at.x;
            dive.vx = 0.0f;
        }
        else
        {
            x = at.x;
            z = at.z;
            dive.vx = 0.0f;
            dive.vz = 0.0f;
        }
    }

    f32 y = at.y + dive.vy * seconds;
    if (KeptOut(instance, &x, &y, &z, dashing))
    {
        dive.vx *= 0.9f;
        dive.vz *= 0.9f;
    }

    // The rock over the sea cave's way in, from outside it
    constexpr f32 MouthZ = -117.0f;
    if (!dive.inside && z > MouthZ && CaveRoom(x, y + Middle, z) <= 0.0f)
    {
        for (size_t i = 2; i < std::min<size_t>(11, g_Data.cave.size()); i++)
        {
            const Vector4& c = g_Data.cave[i];
            const f32 dx = x - c.x;
            const f32 dy = (y + Middle - c.y) / 0.92f;
            const f32 dz = z - c.z;
            const f32 most = c.w * 1.42f + 0.45f;
            const f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (distance < most && distance > 0.01f)
            {
                x = c.x + dx / distance * most;
                y = c.y + dy / distance * most * 0.92f - Middle;
                z = c.z + dz / distance * most;
            }
        }
    }

    // In the cave its walls and floor hold him, out of its mouth the sea floor does again
    constexpr f32 Body = 0.55f;
    const f32 room = CaveRoom(x, y + Middle, z);
    const bool open = OnMap(x, z) && y + Middle > Floor(x, z) + 0.75f;
    dive.inside = !open && (dive.inside || room > 0.3f);
    if (dive.inside)
    {
        f32 middle = y + Middle;
        if (KeepInCave(&x, &middle, &z, Body))
        {
            y = middle - Middle;
            dive.vy *= 0.8f;
        }
    }

    // Its end, once the guardian's beaten and its chest open: up with the bubbles, out on the beach
    const Vector4& end = g_Data.cave.back();
    constexpr f32 ByEnd = 4.5f;
    const bool ended = dive.inside && (x - end.x) * (x - end.x) + (z - end.z) * (z - end.z) < ByEnd * ByEnd && !GuardianAlive();
    if (ended && dive.leaving < 0.0f)
    {
        dive.leaving = 0.0f;
        Native::Log("dive: the way out");
    }

    if (dive.leaving >= 0.0f)
    {
        // The bubbles take him up, thicker and thicker round him, and thin out off the island's beach: he swims on ashore
        constexpr f32 Rise = 0.75f;
        constexpr Vector4 Off = {-50.0f, -4.4f, -100.5f, 1.0f};
        dive.leaving += seconds;
        y += 2.6f * seconds;
        dive.swarm = std::min(dive.leaving / Rise, 1.0f);
        if (dive.leaving > Rise)
        {
            PutFacing(instance, Off, 0.0f);
            dive.x = Off.x;
            dive.y = Off.y;
            dive.z = Off.z;
            dive.vx = 0.0f;
            dive.vy = 1.5f;
            dive.vz = 3.5f;
            dive.view = 0.0f;
            dive.aside = 0.0f;
            dive.over = 0.0f;
            dive.inside = false;
            dive.leaving = -1.0f;
            Native::Log("dive: up off the island's beach");
            return true;
        }
    }

    const f32 floor = dive.inside ? -99.0f : Floor(x, z);
    const f32 lowest = floor - 0.35f;
    // (Under the waves' hollows, but where it's too shallow for that)
    const f32 highest = Surface - Middle - 0.5f;
    if (y < lowest)
    {
        y = lowest;
        dive.vy = std::max(dive.vy, 0.0f);
    }

    if (y > highest && !dive.inside)
    {
        y = Toward(y, highest, 6.0f, seconds);
        dive.vy = std::min(dive.vy, 0.0f);
    }

    // Ashore: by the cave's shore he's there again before he stands (the way he went in, back); off the island's beach he swims till the
    // game's own water, solid from below, is behind him. The camera's up out of the water first
    constexpr f32 Beside = 11.0f;
    constexpr f32 Rising = -3.3f;
    constexpr f32 Ashore = -1.30f;
    const bool beside = std::fabs(x - Landing.x) < Beside && z > Landing.z - 14.0f;
    const bool landing = !dive.inside && floor > Rising && dive.vz > 0.4f;
    if (landing && beside && !dive.shoring)
    {
        dive.shoring = true;
        dive.dip = Surface + 0.45f;
        Carry(agent, {-sea.x, -sea.y, -sea.z, 0.0f});
        Native::Log("dive: back at the cave's shore");
    }

    if (floor > (dive.shoring ? Shallow : Ashore))
    {
        // Out on the sand: on his feet, the suit gone
        // (By the cave's shore it's the cave's sand, and the suit's still his)
        const bool shored = dive.shoring;
        if (shored)
        {
            Put(instance, x - sea.x, floor - sea.y + 0.35f, z - sea.z);
        }
        else
        {
            Put(instance, x, floor + 0.05f, z);
        }

        dive.swimming = false;
        dive.shoring = false;
        dive.suited = shored;
        if (shored)
        {
            Native::Log("dive: back on the cave's shore");
        }

        dive.spinning = false;
        agent->velocity = {dive.vx, 0.0f, dive.vz, 1.0f};
        Native::Log("dive: out of the water at (%.1f, %.1f, %.1f)", x, floor, z);
        return true;
    }

    // Between the walls of the cave's end, as far as they go
    if (std::fabs(x - Landing.x) < 14.0f && z > Landing.z - 17.5f)
    {
        size_t ring = 0;
        f32 best = 1e30f;
        for (size_t i = static_cast<size_t>(g_Data.shore.w); i < g_Data.grotto.size(); i++)
        {
            const f32 dx = x - sea.x - g_Data.grotto[i].x;
            const f32 dz = z - sea.z - g_Data.grotto[i].z;
            if (const f32 square = dx * dx + dz * dz; square < best)
            {
                best = square;
                ring = i;
            }
        }

        if (const Vector4& c = g_Data.grotto[ring]; ring + 1 < g_Data.grotto.size() && ring != 0)
        {
            const f32 most = c.w * 0.84f;
            const f32 aside = std::sqrt(best);
            if (aside > most && aside < most + 1.2f)
            {
                x = c.x + sea.x + (x - sea.x - c.x) / aside * most;
                z = c.z + sea.z + (z - sea.z - c.z) / aside * most;
            }
        }
    }

    // The camera under now, he's in the bay: all it sees changes as it goes through the surface, nothing where it is or he is
    // (Quickly through the surface itself, waves and all)
    const f32 pass = (std::fabs(dive.dip - Surface) < 0.45f ? 11.0f : 4.6f) * seconds;
    if (landing)
    {
        constexpr f32 Over = 2.3f;
        dive.dip = std::min(std::max(dive.dip, Surface - 0.75f) + pass, Surface + Over);
    }
    else
    {
        dive.dip -= pass;
    }

    if (dive.shoring && !landing && dive.dip < Surface + 0.10f)
    {
        // (From just over it to well under in one frame: never between the two)
        dive.shoring = false;
        dive.dip = -99.0f;
        Carry(agent, sea);
        Native::Log("dive: under, in the bay");
    }

    if (dive.shoring)
    {
        Put(instance, x - sea.x, y - sea.y, z - sea.z);
    }
    else
    {
        Put(instance, x, y, z);
    }

    agent->velocity = {dive.vx, dive.vy, dive.vz, 1.0f};
    dive.x = x;
    dive.y = y;
    dive.z = z;
    StepBeasts(agent, seconds, dashing);

    // His pose: the clips' shares after what he does, each one's own time, leaning the way he goes
    const f32 along = std::sqrt(dive.vx * dive.vx + dive.vz * dive.vz);
    dive.share = Toward(dive.share, dashing ? 0.0f : 1.0f, dashing ? 16.0f : 8.0f, seconds);
    dive.laid = Toward(dive.laid, dashing ? 1.0f : 0.0f, dashing ? 16.0f : 8.0f, seconds);
    const f32 going = std::clamp((std::max(along, std::fabs(dive.vy)) - 0.6f) / 1.6f, 0.0f, 1.0f);
    const f32 goals[ClipCount] = {going, 1.0f - going};
    const f32 rates[ClipCount] = {0.55f + 0.09f * std::min(std::max(along, std::fabs(dive.vy)), 9.0f), 1.0f};
    for (u32 i = 0; i < ClipCount; i++)
    {
        dive.shares[i] = Toward(dive.shares[i], goals[i], 5.0f, seconds);
        const f32 frames = static_cast<f32>(g_Data.clips[i].frames);
        dive.frames[i] = std::fmod(dive.frames[i] + PoseRate * rates[i] * seconds, frames);
    }

    dive.pitch = Toward(dive.pitch, going * -std::atan2(dive.vy, std::max(along, 1.5f)) * 0.85f, 5.0f, seconds);
    return true;
}

void BeginPose(const void* animator)
{
    g_Dive.posing = (g_Dive.share > 0.01f || g_Dive.laid > 0.01f) && animator == g_Dive.animator && g_Data.good;
}

bool Poses()
{
    return g_Dive.posing;
}

void JointMade(u32 joint, const Matrix4x4* matrix)
{
    static const bool traced = std::getenv("TWIN_DIVE_TRACE") != nullptr;
    const bool spun = g_Dive.laid > 0.5f && joint < 15;
    if (!traced || !g_Dive.posing || (!spun && ((joint != 1 && joint != 14) || std::fmod(g_Dive.time, 0.5f) > 0.017f)))
    {
        return;
    }

    const Vector4 at = *RowOf(matrix, 3);
    const Vector4 up = *RowOf(matrix, 1);
    const Vector4 ahead = *RowOf(matrix, 2);
    Native::Log("dive: joint %u at (%.2f, %.2f, %.2f), its up (%.2f, %.2f, %.2f), ahead (%.2f, %.2f, %.2f); share %.2f, laid %.2f, swim %.2f", joint, at.x, at.y, at.z,
                up.x, up.y, up.z, ahead.x, ahead.y, ahead.z, g_Dive.share, g_Dive.laid, g_Dive.shares[0]);
}

void EndPose()
{
    g_Dive.posing = false;
}

void PoseJoint(JointAnimator* animator)
{
    const Dive& dive = g_Dive;
    if (!dive.posing || animator->flags.done != 0 || animator->joint->index >= Joints)
    {
        return;
    }

    const u32 joint = animator->joint->index;
    if (joint == 0 && dive.laid > 0.01f)
    {
        // The whole of him laid down about his middle
        const f32 turn = dive.laid * Laid + dive.pitch * dive.laid;
        const Quat own = animator->flags.hasRotation != 0
                             ? Quat{animator->rotation.x, animator->rotation.y, animator->rotation.z, animator->rotation.w}
                             : Quat{0.0f, 0.0f, 0.0f, 1.0f};
        const Quat made = Times({std::sin(turn * 0.5f), 0.0f, 0.0f, std::cos(turn * 0.5f)}, own);
        const Vector4 at = animator->flags.hasTranslation != 0 ? animator->translation : Vector4{0.0f, 0.0f, 0.0f, 1.0f};
        const f32 y = at.y - Middle;
        animator->rotation = {made.x, made.y, made.z, made.w};
        animator->translation = {at.x, Middle + y * std::cos(turn) - at.z * std::sin(turn), y * std::sin(turn) + at.z * std::cos(turn), 1.0f};
        animator->flags.hasRotation = 1;
        animator->flags.hasTranslation = 1;
        return;
    }

    JointPose pose = {};
    f32 total = 0.0f;
    for (u32 i = 0; i < ClipCount; i++)
    {
        if (dive.shares[i] < 0.01f)
        {
            continue;
        }

        const JointPose own = At(g_Data.clips[i], dive.frames[i], joint);
        total += dive.shares[i];
        pose = total == dive.shares[i] ? own : Between(pose, own, dive.shares[i] / total);
    }

    if (total == 0.0f)
    {
        return;
    }

    if (joint == 1)
    {
        // Leaning up or down about his middle
        const Quat lean = {std::sin(dive.pitch * 0.5f), 0.0f, 0.0f, std::cos(dive.pitch * 0.5f)};
        const f32 c = std::cos(dive.pitch);
        const f32 s = std::sin(dive.pitch);
        const f32 y = pose.y - Middle;
        const f32 z = pose.z;
        pose.turn = Times(lean, pose.turn);
        pose.y = Middle + y * c - z * s;
        pose.z = y * s + z * c;
        // And into his turns, about the way he goes
        const f32 bc = std::cos(dive.bank);
        const f32 bs = std::sin(dive.bank);
        const f32 bx = pose.x;
        const f32 by = pose.y - Middle;
        pose.turn = Times({0.0f, 0.0f, std::sin(dive.bank * 0.5f), std::cos(dive.bank * 0.5f)}, pose.turn);
        pose.x = bx * bc - by * bs;
        pose.y = Middle + bx * bs + by * bc;
    }

    if (joint == 13 || joint == 14)
    {
        // His head the way the camera looks: about what's up, seen from the joint before it as he lies (the neck a third of it)
        constexpr f32 MostLook = 1.0f;
        const f32 look = std::clamp(dive.aside, -MostLook, MostLook) * (joint == 13 ? 0.38f : 0.62f);
        const f32 lying = (dive.shares[ClipSwim] * (joint == 13 ? 82.0f : 55.0f) + dive.shares[ClipFloat] * (joint == 13 ? 14.0f : 9.0f)) / 180.0f * Pi;
        const f32 s = std::sin(look * 0.5f);
        pose.turn = Times({0.0f, s * std::cos(lying), -s * std::sin(lying), std::cos(look * 0.5f)}, pose.turn);
    }

    const OgiJoint* bind = animator->joint;
    JointPose his = {{bind->bindRotation.x, bind->bindRotation.y, bind->bindRotation.z, bind->bindRotation.w},
                     bind->bindPosition.x,
                     bind->bindPosition.y,
                     bind->bindPosition.z};
    if (animator->flags.hasRotation != 0)
    {
        his.turn = {animator->rotation.x, animator->rotation.y, animator->rotation.z, animator->rotation.w};
    }

    if (animator->flags.hasTranslation != 0)
    {
        his.x = animator->translation.x;
        his.y = animator->translation.y;
        his.z = animator->translation.z;
    }

    const JointPose made = Between(his, pose, std::clamp(dive.share, 0.0f, 1.0f));
    animator->rotation = {made.turn.x, made.turn.y, made.turn.z, made.turn.w};
    animator->translation = {made.x, made.y, made.z, 1.0f};
    animator->scale = {1.0f, 1.0f, 1.0f, 1.0f};
    animator->flags.hasRotation = 1;
    animator->flags.hasTranslation = 1;
    animator->flags.hasScale = 1;
    animator->flags.independentScaling = 0;
}

bool Draws(const GameOGI* ogi, u32 index)
{
    if (Spinner(ogi))
    {
        return index < SpinnerOwn || g_Dive.suited;
    }

    return !Ours(ogi) || (g_Data.joints[index] >= 0 && g_Dive.suited && ogi == g_Dive.ogi);
}

s32 Mouth(const GameOGI* ogi)
{
    // (The lips closed round what's in them)
    constexpr s32 Pursed = 2;
    return Ours(ogi) && g_Dive.suited && ogi == g_Dive.ogi ? Pursed : -1;
}

bool HidesJoint(const GameOGI* ogi, u32 joint)
{
    // (His shoes: the flippers are over them)
    return (joint == 4 || joint == 5 || joint == 8 || joint == 9) && Ours(ogi) && g_Dive.suited && ogi == g_Dive.ogi;
}

void DrawWorld(const ObjectPlace* camera)
{
    InstanceContext* player = Player();
    g_CameraDepth = 0.0f;
    if (player == nullptr || !Read().good || !AtBeach(player->chunk) || !Ours(g_Dive.crash))
    {
        return;
    }

    const ChunkData* chunk = player->chunk;
    const Platform::Graphics::ModelLights lights = {chunk->lights->directions, chunk->lights->colours, &chunk->lights->ambient};
    const Vector4 eye = *RowOf(&camera->matrix, 3);
    const Vector4 ahead = *RowOf(&camera->matrix, 2);
    const bool grotto = eye.y < GrottoTop;
    g_Dive.seen = eye;
    g_Dive.looks = ahead;
    if (grotto && !g_Dive.falling)
    {
        g_Dive.eye = eye;
    }

    size_t eyeWay = 0;
    const bool eyeInside = CaveRoom(eye.x, eye.y, eye.z, &eyeWay) > -0.6f && !(OnMap(eye.x, eye.z) && eye.y > Floor(eye.x, eye.z) + 0.3f);
    g_CameraDepth = grotto ? 0.0f : eyeInside || (OnMap(eye.x, eye.z) && Floor(eye.x, eye.z) < DeepEnough) ? std::max(0.0f, Surface - eye.y) : 0.0f;
    // Far in the cave nothing of the bay shows; far out, nothing of the cave
    const bool deep = eyeInside && eyeWay > 16;
    const f32 time = g_Dive.time;
    auto draw = [&](u32 model, f32 x, f32 y, f32 z, f32 yaw, f32 pitch, f32 size, f32 height, f32 leanX, f32 leanZ) {
        const f32 c = std::cos(yaw);
        const f32 s = std::sin(yaw);
        const f32 pc = std::cos(pitch);
        const f32 ps = std::sin(pitch);
        Matrix4x4 own;
        own.m[0][0] = c * size;
        own.m[0][1] = 0.0f;
        own.m[0][2] = -s * size;
        own.m[0][3] = 0.0f;
        own.m[1][0] = s * ps * size + leanX * height;
        own.m[1][1] = pc * height;
        own.m[1][2] = c * ps * size + leanZ * height;
        own.m[1][3] = 0.0f;
        own.m[2][0] = s * pc * size;
        own.m[2][1] = -ps * size;
        own.m[2][2] = c * pc * size;
        own.m[2][3] = 0.0f;
        own.m[3][0] = x;
        own.m[3][1] = y;
        own.m[3][2] = z;
        own.m[3][3] = 1.0f;
        Matrix4x4 placed;
        VuMultiplyMatrices(&own, &chunk->drawMatrix, &placed);
        constexpr u32 Clipped = 2;
        Platform::Graphics::DrawRigidModel(g_Dive.crash->rigidModels[model], &placed, lights, Clipped);
    };
    // Whether something round a place is near enough and ahead of the camera
    auto seen = [&](f32 x, f32 y, f32 z, f32 radius, f32 far) {
        const f32 dx = x - eye.x;
        const f32 dy = y - eye.y;
        const f32 dz = z - eye.z;
        const f32 depth = dx * ahead.x + dy * ahead.y + dz * ahead.z;
        const f32 square = dx * dx + dy * dy + dz * dz;
        return depth > -radius && square < (far + radius) * (far + radius) && square - depth * depth < (depth * 1.25f + radius * 1.6f) * (depth * 1.25f + radius * 1.6f);
    };
    static const u32 bubble = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "bolha") - g_Data.models.begin());
    // The beach's own fish (the fountain's, the pink and the blue): their skins bent along their joints as they swim
    static const u16 Fishes[2] = {0x38F, 0x390};
    static const f32 Sizes[2] = {0.62f, 0.42f};
    auto swim = [&](u32 kind, f32 x, f32 y, f32 z, f32 yaw, f32 size, f32 beat) {
        const ResourceTable* all = G_GameResourcesObjectPointer != nullptr ? G_GameResourcesObjectPointer->models : nullptr;
        auto* ogi = all != nullptr ? static_cast<GameOGI*>(all->items[Fishes[kind]]) : nullptr;
        static u32 told = 0;
        if (told < 2 && std::getenv("TWIN_DIVE_TRACE") != nullptr)
        {
            told++;
            Native::Log("dive: a fish at (%.1f, %.1f, %.1f), its skeleton %s, %u joints, a skin %u", x, y, z, ogi != nullptr ? "there" : "missing",
                        ogi != nullptr ? ogi->jointCount : 0, ogi != nullptr && ogi->skin != nullptr ? 1u : 0u);
        }

        if (ogi == nullptr || ogi->hasSkin == 0 || ogi->skin == nullptr || ogi->jointCount == 0 || ogi->jointCount > 32)
        {
            return;
        }

        auto* bent = static_cast<Matrix4x4*>(Platform::Graphics::AllocFrameMemory(ogi->jointCount, sizeof(Matrix4x4)));
        const f32 half = std::max(ogi->bounds.max.z, 0.1f);
        for (u32 joint = 0; joint < ogi->jointCount; joint++)
        {
            // (The tail swings, the head hardly)
            const f32 along = ogi->joints[joint].worldPosition.z;
            const f32 swing = 0.10f + 0.42f * std::clamp(0.5f - along / half * 0.5f, 0.0f, 1.0f);
            const f32 turn = swing * std::sin(beat + along / half * 1.7f);
            const f32 c = std::cos(turn);
            const f32 s = std::sin(turn);
            Matrix4x4& m = bent[joint];
            InitIdentityMatrix(&m);
            m.m[0][0] = c;
            m.m[0][2] = -s;
            m.m[2][0] = s;
            m.m[2][2] = c;
            m.m[3][0] = -along * s;
            m.m[3][2] = along - along * c;
        }

        const f32 c = std::cos(yaw) * size;
        const f32 s = std::sin(yaw) * size;
        Matrix4x4 own;
        InitIdentityMatrix(&own);
        own.m[0][0] = c;
        own.m[0][2] = -s;
        own.m[1][1] = size;
        own.m[2][0] = s;
        own.m[2][2] = c;
        own.m[3][0] = x;
        own.m[3][1] = y;
        own.m[3][2] = z;
        Matrix4x4 placed;
        VuMultiplyMatrices(&own, &chunk->drawMatrix, &placed);
        Platform::Graphics::DrawSkin(ogi->skin, bent, ogi->jointCount, &placed, lights, 2);
    };

    // A crab: its skin, its claws and legs going from its joints
    auto crawl = [&](f32 x, f32 y, f32 z, f32 yaw, f32 size, f32 beat) {
        constexpr u32 Crab = 0x28;
        const ResourceTable* all = G_GameResourcesObjectPointer != nullptr ? G_GameResourcesObjectPointer->models : nullptr;
        auto* ogi = all != nullptr ? static_cast<GameOGI*>(all->items[Crab]) : nullptr;
        if (ogi == nullptr || ogi->hasSkin == 0 || ogi->skin == nullptr || ogi->jointCount == 0 || ogi->jointCount > 64)
        {
            return;
        }

        auto* bent = static_cast<Matrix4x4*>(Platform::Graphics::AllocFrameMemory(ogi->jointCount, sizeof(Matrix4x4)));
        for (u32 joint = 0; joint < ogi->jointCount; joint++)
        {
            const OgiJoint& own = ogi->joints[joint];
            const Vector4& p = own.worldPosition;
            const bool limb = std::fabs(p.x) > 0.10f;
            const f32 turn = limb ? 0.16f * std::sin(beat + static_cast<f32>(joint) * 1.3f) : 0.0f;
            const f32 c = std::cos(turn);
            const f32 s = std::sin(turn);
            Matrix4x4 m;
            InitIdentityMatrix(&m);
            m.m[0][0] = c;
            m.m[0][1] = s;
            m.m[1][0] = -s;
            m.m[1][1] = c;
            m.m[3][0] = p.x - (p.x * c - p.y * s);
            m.m[3][1] = p.y - (p.x * s + p.y * c);
            if (own.parent != GameOGI::NoJoint && own.parent < joint)
            {
                VuMultiplyMatrices(&m, &bent[own.parent], &bent[joint]);
            }
            else
            {
                bent[joint] = m;
            }
        }

        const f32 c = std::cos(yaw) * size;
        const f32 s = std::sin(yaw) * size;
        Matrix4x4 own;
        InitIdentityMatrix(&own);
        own.m[0][0] = c;
        own.m[0][2] = -s;
        own.m[1][1] = size;
        own.m[2][0] = s;
        own.m[2][2] = c;
        own.m[3][0] = x;
        own.m[3][1] = y;
        own.m[3][2] = z;
        Matrix4x4 placed;
        VuMultiplyMatrices(&own, &chunk->drawMatrix, &placed);
        Platform::Graphics::DrawSkin(ogi->skin, bent, ogi->jointCount, &placed, lights, 2);
    };

    // The cave's animals: one that's beaten turns, shrinks and leaves bubbles
    static const u32 jelly = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "aguaviva") - g_Data.models.begin());
    auto drawBeast = [&](size_t i) {
        const Beast& beast = g_Beasts[i];
        const u32 kind = g_Data.foes[i].kind;
        constexpr f32 Going = 0.6f;
        if (beast.dead > 1.6f || !seen(beast.x, beast.y, beast.z, FoeSizes[kind] * 1.6f, 36.0f))
        {
            return;
        }

        const f32 left = beast.dead < 0.0f ? 1.0f : std::max(0.0f, 1.0f - beast.dead / Going);
        if (left > 0.0f)
        {
            const f32 turn = beast.yaw + (1.0f - left) * 9.0f;
            // (Hit, it flinches larger)
            const f32 swell = left * (1.0f + (beast.hit < 0.35f ? 0.25f * std::sin(beast.hit / 0.35f * Pi) : 0.0f));
            if (kind == FoePiranha)
            {
                swim(0, beast.x, beast.y, beast.z, turn, 0.95f * swell, time * (beast.does == 1 ? 15.0f : 8.0f) + static_cast<f32>(i));
            }
            else if (kind == FoeGuardian)
            {
                const f32 shiver = beast.does == 1 ? 0.10f * std::sin(time * 40.0f) : 0.0f;
                swim(1, beast.x + shiver, beast.y, beast.z, turn, 1.75f * swell, time * (beast.does == 2 ? 13.0f : 5.0f));
            }
            else if (kind == FoeCrab)
            {
                crawl(beast.x, beast.y, beast.z, turn + Pi * 0.5f, 0.62f * swell, time * 11.0f + static_cast<f32>(i));
            }
            else if (jelly < g_Data.models.size())
            {
                const f32 beat = std::sin(time * 2.6f + static_cast<f32>(i));
                draw(jelly, beast.x, beast.y + 0.35f, beast.z, turn, 0.0f, (1.25f + 0.13f * beat) * swell, (1.25f - 0.16f * beat) * swell, 0.10f * std::sin(time + static_cast<f32>(i)), 0.10f * std::cos(time * 0.8f + static_cast<f32>(i)));
            }
        }

        if (beast.dead >= 0.0f)
        {
            for (u32 k = 0; k < 9; k++)
            {
                const f32 angle = static_cast<f32>(k) * 0.7f;
                const f32 out = 1.6f * FoeSizes[kind] * (1.0f - std::exp(-beast.dead * 3.0f));
                const f32 size = (0.05f + 0.07f * Hash(k + static_cast<u32>(i) * 9)) * FoeSizes[kind] * std::max(0.0f, 1.6f - beast.dead);
                draw(bubble, beast.x + std::cos(angle) * out, beast.y + beast.dead * 1.4f + (Hash(k) - 0.4f) * out, beast.z + std::sin(angle) * out, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
            }
        }
    };

    // From the shore only the shallows show through the water: what's far down only once he's in it
    const bool under = !grotto && (CameraDepth() > 0.0f || g_Dive.swimming);
    if (!under)
    {
        // The mouth of the cave he walks and, in it, what's in sight of it
        for (u32 i = 0; i < g_Data.models.size(); i++)
        {
            const std::string& name = g_Data.models[i];
            u32 ring;
            if (g_Data.joints[i] != -2)
            {
                continue;
            }

            if (!grotto && name.rfind("boca", 0) == 0 && seen(g_Data.mouth.x, g_Data.mouth.y + 2.0f, g_Data.mouth.z, 18.0f, 130.0f))
            {
                draw(i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            }
            else if (grotto && name.rfind("gru", 0) == 0 && std::sscanf(name.c_str() + 4, "%u", &ring) == 1)
            {
                const Vector4& c = g_Data.grotto[std::min<size_t>(ring + 4, g_Data.grotto.size() - 1)];
                if (seen(c.x, c.y, c.z, c.w * 1.4f + 9.0f, 62.0f))
                {
                    draw(i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
                }
            }
        }

        for (size_t i = g_Data.grottoThings; i < g_Data.things.size(); i++)
        {
            const Thing& thing = g_Data.things[i];
            if ((thing.y < GrottoTop) == grotto && seen(thing.x, thing.y + thing.height, thing.z, std::max(thing.size * 2.5f, thing.height), grotto ? 48.0f : 110.0f))
            {
                draw(thing.model, thing.x, thing.y, thing.z, thing.yaw, 0.0f, thing.size, thing.height, 0.0f, 0.0f);
            }
        }

        // The suit's crate again (the game's own crate's model), when the one he broke is gone and he has no suit
        constexpr u32 CrateOgi = 4;
        const ResourceTable* all = G_GameResourcesObjectPointer != nullptr ? G_GameResourcesObjectPointer->models : nullptr;
        auto* ogi = all != nullptr ? static_cast<GameOGI*>(all->items[CrateOgi]) : nullptr;
        const Vector4& at = g_Data.crate;
        // (What's in it painted on it, while it's there)
        static const u32 emblem = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "emblema") - g_Data.models.begin());
        if (grotto && emblem < g_Data.models.size() && !g_Dive.suited && seen(at.x, at.y + 0.5f, at.z, 1.0f, 45.0f))
        {
            draw(emblem, at.x, at.y, at.z, at.w, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
        }

        if (g_Dive.broken && !g_Dive.suited && ogi != nullptr && ogi->rigidModelCount != 0 && seen(at.x, at.y, at.z, 1.0f, 60.0f))
        {
            Matrix4x4 own;
            InitIdentityMatrix(&own);
            own.m[0][0] = std::cos(at.w);
            own.m[0][2] = -std::sin(at.w);
            own.m[2][0] = std::sin(at.w);
            own.m[2][2] = std::cos(at.w);
            own.m[3][0] = at.x;
            own.m[3][1] = at.y;
            own.m[3][2] = at.z;
            Matrix4x4 placed;
            VuMultiplyMatrices(&own, &chunk->drawMatrix, &placed);
            Platform::Graphics::DrawRigidModel(ogi->rigidModels[0], &placed, lights, 2);
        }

        if (grotto)
        {
            for (size_t i = g_Data.grottoFoes; i < g_Beasts.size(); i++)
            {
                drawBeast(i);
            }
        }

        return;
    }

    for (u32 i = 0; i < g_Data.models.size(); i++)
    {
        // The floor's pieces (their name their first row and column of the heights), those in sight
        constexpr f32 Half = 18.0f;
        u32 row;
        u32 column;
        u32 piece;
        if (g_Data.joints[i] == -2 && g_Data.models[i].rfind("cav", 0) == 0 && std::sscanf(g_Data.models[i].c_str() + 4, "%u", &piece) == 1)
        {
            // (The cave's, by the first of its middles they're round)
            const Vector4& c = g_Data.cave[std::min<size_t>(piece + 3, g_Data.cave.size() - 1)];
            if (seen(c.x, c.y, c.z, c.w * 1.3f + 7.0f, eyeInside ? 54.0f : 46.0f))
            {
                draw(i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            }

            continue;
        }

        if (!deep && g_Data.models[i] == "marw0" && seen(Landing.x, Landing.y - 3.0f, Landing.z - 8.0f, 16.0f, 48.0f))
        {
            draw(i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            continue;
        }

        const bool light = g_Data.models[i].rfind("luzc", 0) == 0;
        if (!deep && g_Data.joints[i] == -2 && (light || g_Data.models[i].rfind("chao", 0) == 0) && std::sscanf(g_Data.models[i].c_str() + 4, "%u_%u", &row, &column) == 2)
        {
            const f32 x = g_Data.left + static_cast<f32>(column) * g_Data.step + Half;
            const f32 z = g_Data.near + static_cast<f32>(row) * g_Data.step + Half;
            if (seen(x, Floor(x, z), z, Half * 1.5f, 48.0f))
            {
                draw(i, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            }
        }
    }

    // The water far off: nothing's seen past it
    static const u32 far = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "longe") - g_Data.models.begin());
    if (!deep && far < g_Data.models.size() && g_CameraDepth > 0.0f)
    {
        constexpr f32 Reach = 46.0f;
        draw(far, eye.x, eye.y, eye.z, 0.0f, 0.0f, Reach, Reach, 0.0f, 0.0f);
    }

    static const u32 chest = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "bauaberto") - g_Data.models.begin());
    static const u32 openGold = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "bauouroaberto") - g_Data.models.begin());
    static const u32 treasure = static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), "tesouro") - g_Data.models.begin());
    for (const Thing& thing : g_Data.things)
    {
        if (static_cast<size_t>(&thing - g_Data.things.data()) >= g_Data.grottoThings)
        {
            break;
        }

        const bool caved = static_cast<size_t>(&thing - g_Data.things.data()) >= g_Data.caveThings;
        if ((caved ? !eyeInside && !g_Dive.inside : deep) ||
            !seen(thing.x, thing.y + thing.height * 0.5f, thing.z, std::max(thing.size * 2.5f, thing.height), caved ? 34.0f : 42.0f))
        {
            continue;
        }

        const size_t index = static_cast<size_t>(&thing - g_Data.things.data());
        // (A chest is two: its wood, then its gold; open, with its treasure)
        const std::string& name = g_Data.models[thing.model];
        const bool gold = name == "bauouro";
        const size_t own = gold && index > 0 ? index - 1 : index;
        const bool open = (gold || name == "bau") && own < g_Dive.opened.size() && g_Dive.opened[own] != 0;
        if (name == "chave")
        {
            // Turning, up and down, a bubble or two off it; not once it's his
            if (own < g_Dive.opened.size() && g_Dive.opened[own] == 0)
            {
                const f32 y = thing.y + 0.12f * std::sin(time * 2.0f + thing.x);
                draw(thing.model, thing.x, y, thing.z, time * 1.9f, 0.0f, thing.size, thing.size, 0.0f, 0.0f);
                for (u32 k = 0; k < 3; k++)
                {
                    const f32 up = std::fmod(time * 0.45f + static_cast<f32>(k) / 3.0f, 1.0f);
                    draw(bubble, thing.x + 0.35f * std::sin(up * 7.0f + static_cast<f32>(k) * 2.1f), thing.y + 0.3f + up * 2.4f, thing.z + 0.35f * std::cos(up * 7.0f + static_cast<f32>(k) * 2.1f), 0.0f, 0.0f, 0.05f, 0.05f, 0.0f, 0.0f);
                }
            }

            continue;
        }

        // (Shut and he has no key: it shakes)
        const f32 shake = own == g_Dive.locked && (gold || name == "bau") && g_Dive.shaken < 0.6f ? 0.09f * std::sin(g_Dive.shaken * 46.0f) * (1.0f - g_Dive.shaken / 0.6f) : 0.0f;
        const bool weed = name == "alga";
        const f32 lean = weed ? 0.10f : 0.0f;
        draw(!open ? thing.model : gold ? openGold : chest, thing.x, thing.y, thing.z, thing.yaw + shake, 0.0f, thing.size, thing.height, lean * std::sin(time * 0.9f + thing.x),
             lean * std::cos(time * 0.7f + thing.z));
        if (open && gold)
        {
            draw(treasure, thing.x, thing.y, thing.z, thing.yaw, 0.0f, thing.size, thing.height, 0.0f, 0.0f);
        }
    }


    for (size_t i = 0; i < std::min(g_Data.grottoFoes, g_Beasts.size()) && (eyeInside || g_Dive.inside); i++)
    {
        drawBeast(i);
    }

    // The sea's light: the surface from below, the sun's shafts down to the sand, the dust in it; and the wake of his dash
    static const auto Named = [](const char* name) { return static_cast<u32>(std::find(g_Data.models.begin(), g_Data.models.end(), name) - g_Data.models.begin()); };
    static const u32 shaft = Named("raio");
    static const u32 roof = Named("superf");
    static const u32 dust = Named("po");
    if (dust < g_Data.models.size() && g_CameraDepth > 0.0f)
    {
        if (!deep && !eyeInside)
        {
            // (Its texture's every six metres: moved with the camera by as much)
            constexpr f32 Every = 6.0f;
            draw(roof, std::floor(eye.x / Every) * Every, Surface - 0.35f, std::floor(eye.z / Every) * Every, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            constexpr f32 Apart = 6.5f;
            const s32 column = static_cast<s32>(std::floor(eye.x / Apart));
            const s32 row = static_cast<s32>(std::floor(eye.z / Apart));
            for (s32 a = -4; a <= 4; a++)
            {
                for (s32 b = -4; b <= 4; b++)
                {
                    const u32 seed = static_cast<u32>((column + a) * 73 + (row + b) * 151);
                    if (Hash(seed) > 0.42f)
                    {
                        continue;
                    }

                    const f32 x = (static_cast<f32>(column + a) + Hash(seed + 1)) * Apart;
                    const f32 z = (static_cast<f32>(row + b) + Hash(seed + 2)) * Apart;
                    if (!OnMap(x, z) || Floor(x, z) > -5.0f)
                    {
                        continue;
                    }

                    const f32 height = Surface - Floor(x, z);
                    const f32 lean = 0.22f + 0.05f * std::sin(time * 0.35f + Hash(seed + 3) * 6.0f);
                    if (seen(x, Floor(x, z) + height * 0.5f, z, height * 0.6f, 24.0f))
                    {
                        draw(shaft, x, Floor(x, z), z, Hash(seed + 4) * 3.0f, 0.0f, 0.7f + 0.9f * Hash(seed + 5), height, lean, lean * 0.4f);
                    }
                }
            }
        }

        constexpr f32 Cell = 9.0f;
        const f32 dx = 0.5f * std::sin(time * 0.21f);
        const f32 dy = 0.4f * std::sin(time * 0.33f);
        for (u32 k = 0; k < 8; k++)
        {
            const f32 x = (std::floor(eye.x / Cell - 0.5f) + static_cast<f32>(k & 1)) * Cell + dx;
            const f32 y = (std::floor(eye.y / Cell - 0.5f) + static_cast<f32>(k >> 1 & 1)) * Cell + dy;
            const f32 z = (std::floor(eye.z / Cell - 0.5f) + static_cast<f32>(k >> 2)) * Cell + dx;
            if (y < Surface - Cell * 0.5f)
            {
                draw(dust, x, y, z, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);
            }
        }

        // (Those that take him out)
        for (u32 k = 0; k < 54 && g_Dive.swarm > 0.02f; k++)
        {
            const f32 depth = 0.9f + 1.9f * Hash(k + 7);
            const f32 across = (Hash(k + 90) * 2.0f - 1.0f) * 1.15f * depth;
            const f32 up = (std::fmod(Hash(k + 200) + time * (0.7f + 0.6f * Hash(k + 300)), 1.0f) * 2.0f - 1.0f) * 0.85f * depth;
            const f32 flat = std::max(0.05f, std::sqrt(ahead.x * ahead.x + ahead.z * ahead.z));
            const f32 size = depth * (0.05f + 0.10f * Hash(k + 400)) * g_Dive.swarm;
            draw(bubble, eye.x + ahead.x * depth + ahead.z / flat * across, eye.y + ahead.y * depth + up, eye.z + ahead.z * depth - ahead.x / flat * across, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
        }

        const f32 pace = std::sqrt(g_Dive.vx * g_Dive.vx + g_Dive.vy * g_Dive.vy + g_Dive.vz * g_Dive.vz);
        if (g_Dive.swimming && pace > 8.0f)
        {
            for (u32 k = 0; k < 18; k++)
            {
                const f32 age = std::fmod(time * 2.4f + static_cast<f32>(k) / 18.0f, 1.0f);
                const f32 back = 0.4f + age * 3.4f;
                const f32 turn = static_cast<f32>(k) * 2.4f + time * 9.0f;
                const f32 wide = 0.25f + age * 0.45f;
                const f32 size = (0.035f + 0.05f * Hash(k)) * (1.0f - age * 0.7f) * std::min(1.0f, (pace - 8.0f) * 0.5f);
                draw(bubble, g_Dive.x - g_Dive.vx / pace * back + std::cos(turn) * wide, g_Dive.y + Middle - g_Dive.vy / pace * back + std::sin(turn) * wide + age * 0.3f, g_Dive.z - g_Dive.vz / pace * back + std::cos(turn + 1.0f) * wide, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
            }
        }
    }

    // The bubbles at its end, the way up
    if (eyeInside && eyeWay + 22 > g_Data.cave.size())
    {
        const Vector4& end = g_Data.cave[g_Data.cave.size() - 2];
        for (u32 k = 0; k < 26; k++)
        {
            const f32 up = std::fmod(time * 0.55f + Hash(k), 1.0f);
            const f32 angle = static_cast<f32>(k) * 2.4f + time * 1.3f;
            const f32 size = 0.07f + 0.10f * Hash(k + 40);
            draw(bubble, end.x + std::cos(angle) * 1.1f, end.y - end.w * 0.6f + up * end.w * 1.5f, end.z + std::sin(angle) * 1.1f, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
        }
    }

    // Shoals going round, and bubbles: his own from the mouthpiece in puffs, others from the floor
    constexpr u32 Shoals = 6;
    constexpr u32 Each = 5;
    static const f32 Places[Shoals][4] = {{-30.0f, -5.5f, -122.0f, 7.0f},  {-52.0f, -7.0f, -142.0f, 9.0f}, {-24.0f, -7.0f, -150.0f, 8.0f},
                                          {-70.0f, -8.0f, -165.0f, 10.0f}, {-40.0f, -9.0f, -175.0f, 9.0f}, {-60.0f, -6.0f, -190.0f, 8.0f}};
    for (u32 shoal = 0; shoal < Shoals; shoal++)
    {
        const f32* at = Places[shoal];
        if (deep || !seen(at[0], at[1], at[2], at[3] + 2.0f, 45.0f))
        {
            continue;
        }

        const f32 way = (shoal & 1) != 0 ? -1.0f : 1.0f;
        for (u32 i = 0; i < Each; i++)
        {
            const u32 seed = shoal * 50 + i * 3;
            const f32 angle = way * time * (0.28f + 0.05f * Hash(shoal)) + (Hash(seed) - 0.5f) * 1.5f + static_cast<f32>(shoal);
            const f32 radius = at[3] + (Hash(seed + 1) - 0.5f) * 2.4f;
            const f32 x = at[0] + std::cos(angle) * radius;
            const f32 z = at[2] + std::sin(angle) * radius;
            const f32 y = std::min(Floor(x, z) + 2.0f + 2.4f * Hash(seed + 2) + 0.15f * std::sin(time * 1.3f + static_cast<f32>(i)), Surface - 1.0f);
            if (seen(x, y, z, 0.8f, 30.0f))
            {
                const u32 kind = shoal % 2;
                const f32 heading = std::atan2(-std::sin(angle) * way, std::cos(angle) * way);
                swim(kind, x, y, z, heading, Sizes[kind] * (0.8f + 0.4f * Hash(seed + 5)), time * 7.0f + static_cast<f32>(i) * 2.0f);
            }
        }
    }

    for (u32 i = 0; i < 26; i++)
    {
        const f32 turns = time * 0.22f * (1.0f + Hash(i)) + Hash(i + 99);
        const u32 turn = static_cast<u32>(turns);
        const f32 up = turns - static_cast<f32>(turn);
        const f32 x = eye.x + (Hash(i * 7 + turn * 13) - 0.5f) * 26.0f;
        const f32 z = eye.z + (Hash(i * 11 + turn * 17) - 0.5f) * 26.0f;
        const f32 floor = Floor(x, z);
        const f32 y = floor + up * (Surface - floor);
        if (!deep && floor < DeepEnough && seen(x, y, z, 0.2f, 20.0f))
        {
            const f32 size = 0.035f + 0.04f * Hash(i * 13);
            draw(bubble, x + 0.12f * std::sin(time * 2.0f + static_cast<f32>(i)), y, z, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
        }
    }

    if (!g_Dive.swimming)
    {
        return;
    }

    constexpr f32 Every = 2.6f;
    constexpr f32 Rise = 1.9f;
    for (u32 i = 0; i < 10; i++)
    {
        // (Where he breathed them out isn't kept: they rise from where he is, soon behind him)
        const f32 age = std::fmod(time + Every, Every) - static_cast<f32>(i) * 0.09f;
        if (age < 0.0f || age > 2.2f)
        {
            continue;
        }

        const f32 x = g_Dive.x - g_Dive.vx * age * 0.9f + (Hash(i) - 0.5f) * 0.3f + 0.08f * std::sin(age * 5.0f + static_cast<f32>(i));
        const f32 z = g_Dive.z - g_Dive.vz * age * 0.9f + (Hash(i + 9) - 0.5f) * 0.3f;
        const f32 y = g_Dive.y + Middle + 0.25f + age * Rise;
        if (y < Surface && (!g_Dive.inside || CaveRoom(x, y, z) > 0.2f))
        {
            const f32 size = (0.03f + 0.05f * Hash(i * 3)) * (1.0f + age * 0.3f);
            draw(bubble, x, y, z, 0.0f, 0.0f, size, size, 0.0f, 0.0f);
        }
    }
}

bool Swimming()
{
    return g_Dive.swimming;
}

bool HoldsCamera()
{
    return g_Dive.swimming || g_Dive.falling;
}

void Camera(Vector4* point, Vector4* place, f32* pitch, f32* yaw)
{
    constexpr f32 Down = 0.20f;
    const Dive& dive = g_Dive;
    if (dive.falling && !dive.swimming)
    {
        *place = dive.eye;
        *point = {dive.x, dive.y + Middle, dive.z, 1.0f};
        const f32 dx = point->x - place->x;
        const f32 dz = point->z - place->z;
        *yaw = std::atan2(dx, dz);
        *pitch = std::atan2(place->y - point->y, std::sqrt(dx * dx + dz * dz));
        return;
    }

    *yaw = dive.view + dive.aside;
    *pitch = Down + dive.over;
    *point = {dive.watched.x, dive.watched.y, dive.watched.z, 1.0f};
    const f32 Distance = dive.far;
    const f32 flat = std::cos(*pitch) * Distance;
    *place = {point->x - std::sin(*yaw) * flat, point->y + std::sin(*pitch) * Distance, point->z - std::cos(*yaw) * flat, 1.0f};
    KeepsCamera(place);
    // (Coming down from over the water; and at the cave's shore it's there)
    place->y = std::max(place->y, std::min(dive.dip, point->y + dive.far));
    if (dive.dip > Surface && !dive.shoring)
    {
        // (Over the beach's sand, up on it)
        place->y = std::max(place->y, Floor(place->x, place->z) + 1.0f);
    }

    if (dive.shoring)
    {
        for (Vector4* at : {point, place})
        {
            at->x -= g_Data.sea.x;
            at->y -= g_Data.sea.y;
            at->z -= g_Data.sea.z;
        }
    }
}

bool KeepsCamera(Vector4* place)
{
    const Vector4 asked = *place;
    if (g_Dive.inside && !(OnMap(place->x, place->z) && place->y > Floor(place->x, place->z) + 0.5f))
    {
        KeepInCave(&place->x, &place->y, &place->z, 0.42f);
    }
    else
    {
        const f32 lowest = Floor(place->x, place->z) + 0.7f;
        const f32 highest = Surface - 0.75f;
        place->y = std::clamp(place->y, std::min(lowest, highest), highest);
    }

    return asked.x != place->x || asked.y != place->y || asked.z != place->z;
}

void CrateSpun(InstanceContext* crate)
{
    const InstanceContext* player = Player();
    if (!g_Data.good || g_Dive.suited || !g_Dive.twirls || player == nullptr || !AtBeach(player->chunk) || crate == nullptr || crate->place == nullptr)
    {
        return;
    }

    constexpr f32 Near = 0.8f;
    crate->place->SyncPosition();
    const Vector4& at = crate->place->position;
    const f32 dx = at.x - g_Data.crate.x;
    const f32 dy = at.y - g_Data.crate.y;
    const f32 dz = at.z - g_Data.crate.z;
    if (dx * dx + dy * dy + dz * dz < Near * Near)
    {
        g_Dive.broken = true;
        g_Dive.suited = true;
        Native::Log("dive: the suit on");
    }
}

void ClearsMouth(Matrix4x4* matrices, u32 count)
{
    static const char* file = std::getenv("TWIN_DIVE");
    if (file == nullptr || file[0] == '\0' || matrices == nullptr)
    {
        return;
    }

    constexpr f32 Pieces[][3] = {{-83.74f, 5.65f, -76.36f}, {-87.98f, 4.0f, -87.31f}, {-88.85f, -0.23f, -77.56f}, {-91.3f, -2.05f, -79.49f}};
    constexpr f32 Near = 0.02f;
    constexpr f32 Away = -500.0f;
    for (u32 i = 0; i < count; i++)
    {
        for (const auto& piece : Pieces)
        {
            f32* at = matrices[i].m[3];
            if (std::fabs(at[0] - piece[0]) < Near && std::fabs(at[1] - piece[1]) < Near && std::fabs(at[2] - piece[2]) < Near)
            {
                at[1] = Away;
                Native::Log("dive: a piece of the beach out of the mouth's way");
                break;
            }
        }
    }
}

void KeepsUnderRoof(Vector4* place)
{
    if (place->y > GrottoTop || !g_Data.good)
    {
        return;
    }

    size_t nearest = 0;
    f32 best = 1e30f;
    for (size_t i = 0; i < g_Data.grotto.size(); i++)
    {
        const f32 dx = place->x - g_Data.grotto[i].x;
        const f32 dz = place->z - g_Data.grotto[i].z;
        if (const f32 square = dx * dx + dz * dz; square < best)
        {
            best = square;
            nearest = i;
        }
    }

    if (nearest == 0)
    {
        return;
    }

    const Vector4& c = g_Data.grotto[nearest];
    const f32 most = c.w * 0.88f - 0.3f;
    const f32 dx = place->x - c.x;
    const f32 dy = place->y - c.y;
    const f32 dz = place->z - c.z;
    const f32 across = std::sqrt(dx * dx + dz * dz);
    if (across > most)
    {
        place->x = c.x + dx / across * most;
        place->z = c.z + dz / across * most;
    }

    const f32 aside = std::min(across, most);
    place->y = c.y + std::min(dy, std::sqrt(std::max(0.0f, most * most - aside * aside)) + 0.3f);
}

s32 KeysShown()
{
    return g_KeysShown;
}

bool LockedShown()
{
    return g_LockedShown;
}

bool GuardedShown()
{
    return g_GuardedShown;
}

bool Moved()
{
    return std::exchange(g_Dive.moved, false);
}

bool Carried(Vector4* by)
{
    *by = g_Dive.by;
    return std::exchange(g_Dive.carried, false);
}

f32 CameraDepth()
{
    return g_CameraDepth;
}
}
