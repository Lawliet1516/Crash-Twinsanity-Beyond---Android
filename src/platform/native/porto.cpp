#include "porto.h"

#include "native.h"

#include "game/agents.h"
#include "game/chunkdata.h"
#include "game/collision.h"
#include "game/graphicstables.h"
#include "game/instances.h"
#include "game/lights.h"
#include "game/math.h"
#include "game/gamecontroller.h"
#include "game/objectnode.h"
#include "game/reference.h"
#include "game/place.h"
#include "game/player.h"
#include "platform/graphics.h"
#include "platform/math.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace NativePorto
{
namespace
{
constexpr u32 FirstRigidModel = 0xBE730000;

struct Still
{
    u32 model;
    f32 x, y, z, radius;
};
struct Part
{
    u32 model, joint;
};
// A character: its parts, and where each of its joints is at each of its frames
struct Actor
{
    std::vector<Part> parts;
    std::vector<Matrix4x4> frames;
    u32 joints = 0;
    u32 count = 0;
};
struct Croc
{
    Matrix4x4 place;
    f32 phase;
    s32 mover;
};
// What moves (fase-baia/porto.py's kinds): 1 to and fro, 2 spinning about its axis, 3 diving, 4 travelling with a stop at each end,
// 5 leaping in an arc, 6 swaying; its parent's way added to it; its models, and its solid boxes (their corners at rest)
struct Mover
{
    u32 kind;
    f32 pivot[3];
    f32 way[3];
    f32 period, phase;
    s32 parent;
    std::vector<u32> models;
    std::vector<f32> boxes;
};
struct Data
{
    bool read = false;
    bool good = false;
    std::vector<Still> still;
    Actor porter, croc;
    std::vector<Croc> crocs;
    std::vector<Mover> movers;
    u32 boxes = 0;
    // The porter's walk, there and back
    f32 walk[6] = {};
    f32 size = 1.0f;
};
Data g_Data;

const Data& Read()
{
    Data& data = g_Data;
    if (data.read)
    {
        return data;
    }

    data.read = true;
    const char* path = std::getenv("TWIN_PORTO");
    FILE* file = path != nullptr && path[0] != '\0' ? std::fopen(path, "rb") : nullptr;
    if (file == nullptr)
    {
        return data;
    }

    bool good = true;
    auto take = [&](void* into, size_t size) { good = good && std::fread(into, 1, size, file) == size; };
    u32 where = 0;
    good = std::fseek(file, -20, SEEK_END) == 0;
    take(&where, 4);
    good = good && std::fseek(file, static_cast<long>(where), SEEK_SET) == 0;
    u32 count = 0;
    take(&count, 4);
    good = good && count < 2000;
    if (good)
    {
        data.still.resize(count);
        take(data.still.data(), count * sizeof(Still));
    }

    for (Actor* actor : {&data.porter, &data.croc})
    {
        u32 parts = 0;
        take(&parts, 4);
        take(&actor->joints, 4);
        take(&actor->count, 4);
        good = good && parts < 500 && actor->joints < 200 && actor->count != 0 && actor->count < 2000;
        if (good)
        {
            actor->parts.resize(parts);
            take(actor->parts.data(), parts * sizeof(Part));
            actor->frames.resize(static_cast<size_t>(actor->joints) * actor->count);
            take(actor->frames.data(), actor->frames.size() * sizeof(Matrix4x4));
        }
    }

    take(&count, 4);
    good = good && count < 64;
    for (u32 i = 0; good && i < count; i++)
    {
        Croc croc;
        take(&croc.place, sizeof(Matrix4x4));
        take(&croc.phase, 4);
        take(&croc.mover, 4);
        data.crocs.push_back(croc);
    }

    take(data.walk, sizeof(data.walk));
    take(&data.size, 4);
    take(&count, 4);
    good = good && count < 400;
    for (u32 i = 0; good && i < count; i++)
    {
        Mover mover = {};
        u32 models = 0;
        u32 boxes = 0;
        take(&mover.kind, 4);
        take(mover.pivot, 12);
        take(mover.way, 12);
        take(&mover.period, 4);
        take(&mover.phase, 4);
        take(&mover.parent, 4);
        take(&models, 4);
        good = good && models < 500 && mover.period != 0.0f && mover.parent < static_cast<s32>(i);
        if (good)
        {
            mover.models.resize(models);
            take(mover.models.data(), models * 4);
        }

        take(&boxes, 4);
        good = good && boxes < 16;
        if (good)
        {
            mover.boxes.resize(boxes * 24);
            take(mover.boxes.data(), mover.boxes.size() * 4);
            data.boxes += boxes;
        }

        data.movers.push_back(std::move(mover));
    }
    std::fclose(file);
    data.good = good;
    Native::Log(good ? "porto: %zu pieces of scenery, %zu crocodiles" : "porto: its file isn't good (%zu, %zu)", data.still.size(), data.crocs.size());
    return data;
}

bool AtPier(const ChunkData* chunk)
{
    const char* name = chunk != nullptr ? chunk->name.string : nullptr;
    if (name == nullptr)
    {
        return false;
    }

    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.find("hub\\pier") != std::string::npos || lower.find("hub/pier") != std::string::npos;
}

// The port's time: the player's frames'
f32 g_Clock = 0.0f;
constexpr f32 Turn = 6.2831853f;

f32 Smooth(f32 x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// How far a mover has gone from its rest at a time (turning ones don't go anywhere)
void Way(u32 index, f32 time, f32 out[3])
{
    const Mover& mover = g_Data.movers[index];
    const f32 u = time / mover.period + mover.phase;
    f32 share = 0.0f;
    f32 lift = 0.0f;
    if (mover.kind == 1)
    {
        share = std::sin(Turn * u);
    }
    else if (mover.kind == 3)
    {
        share = Smooth((std::sin(Turn * u) - 0.55f) / 0.35f);
        lift = 0.06f * std::sin(Turn * 3.0f * u);
    }
    else if (mover.kind == 4)
    {
        const f32 f = u - std::floor(u);
        share = Smooth(f < 0.15f ? 0.0f : f < 0.5f ? (f - 0.15f) / 0.35f : f < 0.65f ? 1.0f : 1.0f - (f - 0.65f) / 0.35f);
    }

    out[0] = mover.way[0] * share;
    out[1] = mover.way[1] * share + lift;
    out[2] = mover.way[2] * share;
    if (mover.kind == 5)
    {
        // (A third of the time in the air, the rest under the water)
        const f32 f = u - std::floor(u);
        const f32 a = f / 0.35f;
        out[0] = a < 1.0f ? mover.way[0] * a : 0.0f;
        out[1] = a < 1.0f ? mover.way[1] * std::sin(Turn * 0.5f * a) : -9.0f;
        out[2] = a < 1.0f ? mover.way[2] * a : 0.0f;
    }

    if (mover.parent >= 0)
    {
        f32 more[3];
        Way(static_cast<u32>(mover.parent), time, more);
        out[0] += more[0];
        out[1] += more[1];
        out[2] += more[2];
    }
}

// Where a mover's models go now
Matrix4x4 Moved(u32 index, f32 time)
{
    const Mover& mover = g_Data.movers[index];
    Matrix4x4 own;
    InitIdentityMatrix(&own);
    f32 way[3];
    Way(index, time, way);
    if (mover.kind == 2 || mover.kind == 6)
    {
        const f32 length = std::max(0.0001f, std::sqrt(mover.way[0] * mover.way[0] + mover.way[1] * mover.way[1] + mover.way[2] * mover.way[2]));
        const f32 x = mover.way[0] / length;
        const f32 y = mover.way[1] / length;
        const f32 z = mover.way[2] / length;
        const f32 u = time / mover.period + mover.phase;
        const f32 angle = mover.kind == 2 ? Turn * (u - std::floor(u)) : length * std::sin(Turn * u);
        const f32 c = std::cos(angle);
        const f32 s = std::sin(angle);
        const f32 t = 1.0f - c;
        // (Rows: where each axis goes)
        own.m[0][0] = t * x * x + c;
        own.m[0][1] = t * x * y + s * z;
        own.m[0][2] = t * x * z - s * y;
        own.m[1][0] = t * x * y - s * z;
        own.m[1][1] = t * y * y + c;
        own.m[1][2] = t * y * z + s * x;
        own.m[2][0] = t * x * z + s * y;
        own.m[2][1] = t * y * z - s * x;
        own.m[2][2] = t * z * z + c;
        for (u32 k = 0; k < 3; k++)
        {
            own.m[3][k] = mover.pivot[k] - (mover.pivot[0] * own.m[0][k] + mover.pivot[1] * own.m[1][k] + mover.pivot[2] * own.m[2][k]);
        }
    }

    own.m[3][0] += way[0];
    own.m[3][1] += way[1];
    own.m[3][2] += way[2];
    return own;
}
}

void DrawWorld(const ObjectPlace* camera)
{
    InstanceContext* player = g_PlayerInstance != nullptr ? static_cast<InstanceContext*>(g_PlayerInstance->object) : nullptr;
    if (player == nullptr || !Read().good || !AtPier(player->chunk))
    {
        return;
    }

    const ChunkData* chunk = player->chunk;
    const Platform::Graphics::ModelLights lights = {chunk->lights->directions, chunk->lights->colours, &chunk->lights->ambient};
    const Vector4 eye = *RowOf(&camera->matrix, 3);
    const Vector4 ahead = *RowOf(&camera->matrix, 2);
    // Whether something round a place is near enough and ahead of the camera
    auto seen = [&](f32 x, f32 y, f32 z, f32 radius) {
        constexpr f32 Far = 260.0f;
        const f32 dx = x - eye.x;
        const f32 dy = y - eye.y;
        const f32 dz = z - eye.z;
        const f32 depth = dx * ahead.x + dy * ahead.y + dz * ahead.z;
        const f32 square = dx * dx + dy * dy + dz * dz;
        const f32 wide = depth * 1.25f + radius * 1.6f;
        return depth > -radius && square < (Far + radius) * (Far + radius) && square - depth * depth < wide * wide;
    };
    auto draw = [&](u32 model, const Matrix4x4& own) {
        const u32 id = FirstRigidModel + model;
        RigidModel* rigid = g_RigidModelTable.Get(&id);
        if (rigid == nullptr)
        {
            return;
        }

        Matrix4x4 placed;
        VuMultiplyMatrices(&own, &chunk->drawMatrix, &placed);
        constexpr u32 Clipped = 2;
        Platform::Graphics::DrawRigidModel(rigid, &placed, lights, Clipped);
    };

    Matrix4x4 identity;
    InitIdentityMatrix(&identity);
    for (const Still& piece : g_Data.still)
    {
        if (seen(piece.x, piece.y, piece.z, piece.radius))
        {
            draw(piece.model, identity);
        }
    }

    const f32 time = g_Clock;
    for (u32 index = 0; index < g_Data.movers.size(); index++)
    {
        const Mover& mover = g_Data.movers[index];
        f32 way[3];
        Way(index, time, way);
        const f32 reach = mover.kind == 2 ? 14.0f : 8.0f;
        if (!mover.models.empty() && seen(mover.pivot[0] + way[0], mover.pivot[1] + way[1], mover.pivot[2] + way[2], reach))
        {
            const Matrix4x4 own = Moved(index, time);
            for (const u32 model : mover.models)
            {
                draw(model, own);
            }
        }
    }

    // $TWIN_PORTO_AT=X,Y,Z;X,Y,Z...: put at each in turn, 100 frames apiece (the tests')
    static const char* where = std::getenv("TWIN_PORTO_AT");
    static u32 frames = 0;
    if (where != nullptr && *where != '\0' && ++frames % 100 == 10)
    {
        Vector4 to = {0.0f, 0.0f, 0.0f, 1.0f};
        ObjectPlace* place = player->place;
        if (std::sscanf(where, "%f,%f,%f", &to.x, &to.y, &to.z) == 3)
        {
            place->SyncPosition();
            if (place->MoveTo(&to))
            {
                QueueObject(player);
            }

            Native::Log("porto: put at (%.1f, %.1f, %.1f), frame %u", to.x, to.y, to.z, frames);
        }

        const char* next = std::strchr(where, ';');
        where = next != nullptr ? next + 1 : "";
    }

    constexpr f32 Rate = 15.0f;
    auto act = [&](const Actor& actor, const Matrix4x4& at, f32 frame) {
        const u32 now = static_cast<u32>(frame) % actor.count;
        for (const Part& part : actor.parts)
        {
            if (part.joint >= actor.joints)
            {
                continue;
            }

            Matrix4x4 own;
            VuMultiplyMatrices(&actor.frames[static_cast<size_t>(now) * actor.joints + part.joint], &at, &own);
            draw(part.model, own);
        }
    };

    for (const Croc& croc : g_Data.crocs)
    {
        Matrix4x4 place = croc.place;
        if (croc.mover >= 0 && croc.mover < static_cast<s32>(g_Data.movers.size()))
        {
            f32 way[3];
            Way(static_cast<u32>(croc.mover), time, way);
            place.m[3][0] += way[0];
            place.m[3][1] += way[1];
            place.m[3][2] += way[2];
        }

        if (seen(place.m[3][0], place.m[3][1], place.m[3][2], 3.0f))
        {
            act(g_Data.croc, place, time * Rate + croc.phase * static_cast<f32>(g_Data.croc.count));
        }
    }

    // The porter goes from his door to the barrels and back, turning at each end
    const f32* a = g_Data.walk;
    const f32* b = g_Data.walk + 3;
    const f32 length = std::max(0.1f, std::hypot(b[0] - a[0], b[2] - a[2]));
    constexpr f32 Speed = 0.9f;
    const f32 along = std::fmod(time * Speed, length * 2.0f);
    const bool back = along > length;
    const f32 share = (back ? length * 2.0f - along : along) / length;
    const f32 x = a[0] + (b[0] - a[0]) * share;
    const f32 y = a[1] + (b[1] - a[1]) * share;
    const f32 z = a[2] + (b[2] - a[2]) * share;
    if (seen(x, y, z, 4.0f))
    {
        const f32 way = back ? -1.0f : 1.0f;
        const f32 dx = way * (b[0] - a[0]) / length * g_Data.size;
        const f32 dz = way * (b[2] - a[2]) / length * g_Data.size;
        Matrix4x4 own;
        InitIdentityMatrix(&own);
        own.m[0][0] = dx;
        own.m[0][2] = dz;
        own.m[1][1] = g_Data.size;
        own.m[2][0] = -dz;
        own.m[2][2] = dx;
        own.m[3][0] = x;
        own.m[3][1] = y;
        own.m[3][2] = z;
        act(g_Data.porter, own, time * Rate);
    }

}

void Ride(CharacterAgent* agent, f32 seconds)
{
    InstanceContext* player = g_PlayerInstance != nullptr ? static_cast<InstanceContext*>(g_PlayerInstance->object) : nullptr;
    if (player == nullptr || agent->instance != player || !Read().good || !AtPier(player->chunk))
    {
        return;
    }

    const f32 before = g_Clock;
    g_Clock += std::clamp(seconds, 0.0f, 0.1f);
    const CollisionData* collision = player->chunk->collision;
    const u32 ours = g_Data.boxes * 8;
    if (collision == nullptr || static_cast<u32>(collision->vertexCount) <= ours)
    {
        return;
    }

    // Our moving boxes' corners are the collision's last vertices
    auto* vertices = const_cast<Vector4*>(ChunkCollisionVertices(player->chunk)) + (static_cast<u32>(collision->vertexCount) - ours);
    ObjectPlace* place = player->place;
    place->SyncPosition();
    const Vector4 at = place->position;
    f32 carry[3] = {};
    bool carried = false;
    for (u32 index = 0; index < g_Data.movers.size(); index++)
    {
        const Mover& mover = g_Data.movers[index];
        if (mover.boxes.empty())
        {
            continue;
        }

        f32 was[3];
        f32 now[3];
        Way(index, before, was);
        Way(index, g_Clock, now);
        for (size_t box = 0; box < mover.boxes.size() / 24; box++)
        {
            const f32* corners = &mover.boxes[box * 24];
            // (His feet over its top, as it was: corners 1, 3 and 5 are the top's)
            const f32* o = corners + 3;
            const f32* v = corners + 9;
            const f32* w = corners + 15;
            const f32 ux = w[0] - o[0];
            const f32 uz = w[2] - o[2];
            const f32 vx = v[0] - o[0];
            const f32 vz = v[2] - o[2];
            const f32 px = at.x - (o[0] + was[0]);
            const f32 pz = at.z - (o[2] + was[2]);
            const f32 a = (px * ux + pz * uz) / std::max(0.01f, ux * ux + uz * uz);
            const f32 b = (px * vx + pz * vz) / std::max(0.01f, vx * vx + vz * vz);
            const f32 over = at.y - (o[1] + was[1]);
            if (!carried && a > -0.08f && a < 1.08f && b > -0.08f && b < 1.08f && over > -0.35f && over < 0.3f)
            {
                carried = true;
                for (u32 k = 0; k < 3; k++)
                {
                    carry[k] = now[k] - was[k];
                }
            }

            for (u32 corner = 0; corner < 8; corner++, vertices++)
            {
                vertices->x = corners[corner * 3] + now[0];
                vertices->y = corners[corner * 3 + 1] + now[1];
                vertices->z = corners[corner * 3 + 2] + now[2];
            }
        }
    }

    static const bool traced = std::getenv("TWIN_PORTO_TRACE") != nullptr;
    if (traced && std::floor(before * 2.0f) != std::floor(g_Clock * 2.0f))
    {
        Native::Log("porto: at (%.2f, %.2f, %.2f), %s", at.x, at.y, at.z, carried ? "carried" : "not carried");
    }

    if (carried && (carry[0] != 0.0f || carry[1] != 0.0f || carry[2] != 0.0f))
    {
        Vector4 to = {at.x + carry[0], at.y + carry[1], at.z + carry[2], 1.0f};
        if (place->MoveTo(&to))
        {
            QueueObject(player);
        }

        for (Vector4* point : {&agent->lastPosition, &agent->groundPoint, &agent->fallStart})
        {
            point->x += carry[0];
            point->y += carry[1];
            point->z += carry[2];
        }
    }
}

bool Stirs(const Box* box)
{
    if (!g_Data.good || g_PlayerInstance == nullptr || g_PlayerInstance->object == nullptr ||
        !AtPier(static_cast<InstanceContext*>(g_PlayerInstance->object)->chunk))
    {
        return false;
    }

    for (const Mover& mover : g_Data.movers)
    {
        for (size_t k = 0; k < mover.boxes.size(); k += 24)
        {
            // (Its corners' reach, wide enough for all its way)
            const f32 reach = 3.0f + std::fabs(mover.way[0]) + std::fabs(mover.way[2]);
            if (mover.boxes[k] > box->min.x - reach && mover.boxes[k] < box->max.x + reach && mover.boxes[k + 2] > box->min.z - reach &&
                mover.boxes[k + 2] < box->max.z + reach)
            {
                return true;
            }
        }
    }

    return false;
}
}
