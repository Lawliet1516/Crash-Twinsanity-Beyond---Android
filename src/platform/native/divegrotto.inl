// The cave he walks (dive.cpp's, in its unnamed namespace): built far under the island, its collision in the beach's (beyondtitle.cpp),
// its crates the game's own. Here: in and out through its mouth, its holes, its animals and its shore
constexpr f32 GrottoTop = -40.0f;

void PutFacing(InstanceContext* instance, const Vector4& to, f32 yaw)
{
    Put(instance, to.x, to.y, to.z);
    const Vector4 facing = *RowOf(&instance->place->matrix, 2);
    Turn(instance, std::remainder(yaw - std::atan2(facing.x, facing.z), 2.0f * Pi));
}

// On his feet in it or by its mouth; whether he just went under in the water of its shore, the suit on
bool WalksGrotto(CharacterAgent* agent, f32 seconds, bool spins, const Vector4& at)
{
    Dive& dive = g_Dive;
    InstanceContext* instance = agent->instance;
    const bool in = at.y < GrottoTop;
    // Its first stretch is there twice, on the beach and far under it, the same but for the shift: he's carried from one to the other
    // by the way the camera looks, on in from the beach's and back out from the other, where all it sees is the same in both
    const Vector4& shift = g_Data.shift;
    const auto bend = static_cast<size_t>(shift.w);
    const f32 raise = in ? 0.0f : 1.0f;
    const Vector4 here = {at.x + shift.x * raise, at.y + shift.y * raise, at.z + shift.z * raise, 1.0f};
    size_t ring = 0;
    f32 least = 1e30f;
    for (size_t i = 0; i < bend + 6 && i + 1 < g_Data.grotto.size(); i++)
    {
        const f32 dx = here.x - g_Data.grotto[i].x;
        const f32 dz = here.z - g_Data.grotto[i].z;
        if (const f32 square = dx * dx + dz * dz; square < least)
        {
            least = square;
            ring = i;
        }
    }

    const Vector4& middle = g_Data.grotto[ring];
    if (least < (middle.w + 0.6f) * (middle.w + 0.6f) && std::fabs(here.y - middle.y) < middle.w * 1.3f)
    {
        const f32 lift = dive.seen.y < GrottoTop ? 0.0f : 1.0f;
        const Vector4 eye = {dive.seen.x + shift.x * lift, dive.seen.y + shift.y * lift, dive.seen.z + shift.z * lift, 1.0f};
        bool within = false;
        for (size_t i = 1; i < bend + 6 && i + 1 < g_Data.grotto.size() && !within; i++)
        {
            const Vector4& c = g_Data.grotto[i];
            const f32 dx = eye.x - c.x;
            const f32 dy = eye.y - c.y;
            const f32 dz = eye.z - c.z;
            within = dx * dx + dy * dy + dz * dz < c.w * c.w * 0.9f;
        }

        const Vector4& before = g_Data.grotto[ring == 0 ? 0 : ring - 1];
        const Vector4& after = g_Data.grotto[ring + 1];
        const f32 wx = after.x - before.x;
        const f32 wz = after.z - before.z;
        const f32 inward = (dive.looks.x * wx + dive.looks.z * wz) / std::max(0.01f, std::sqrt(wx * wx + wz * wz));
        const bool enters = !in && ((inward > 0.1f && within) || ring > bend + 1);
        const bool leaves = in && ((inward < -0.1f && ring <= bend) || ring <= 1);
        if (enters || leaves)
        {
            const f32 way = enters ? 1.0f : -1.0f;
            dive.by = {shift.x * way, shift.y * way, shift.z * way, 0.0f};
            dive.carried = true;
            Put(instance, at.x + dive.by.x, at.y + dive.by.y, at.z + dive.by.z);
            for (Vector4* point : {&agent->lastPosition, &agent->groundPoint, &agent->fallStart, &dive.seen, &dive.eye})
            {
                point->x += dive.by.x;
                point->y += dive.by.y;
                point->z += dive.by.z;
            }

            Native::Log("dive: %s the cave, by its ring %zu", enters ? "into" : "out of", ring);
            return false;
        }
    }

    if (!in)
    {
        dive.fallen = false;
        dive.falling = false;
        return false;
    }

    // Over a hole's edge and far down it: the game's own fall
    size_t nearest = 0;
    f32 best = 1e30f;
    for (size_t i = 0; i < g_Data.grotto.size(); i++)
    {
        const f32 dx = at.x - g_Data.grotto[i].x;
        const f32 dz = at.z - g_Data.grotto[i].z;
        if (const f32 square = dx * dx + dz * dz; square < best)
        {
            best = square;
            nearest = i;
        }
    }

    constexpr f32 Raised = 0.92f;
    const f32 floor = g_Data.grotto[nearest].y - Raised * g_Data.grotto[nearest].w;
    const bool shore = static_cast<f32>(nearest) > g_Data.shore.w;
    // Wading in till the sea's floor there is deep enough he swims, where he is: its water's the bay's (Shored)
    constexpr f32 Chest = 0.7f;
    if (shore && dive.suited && at.y < g_Data.shore.y - Chest && Floor(at.x + g_Data.sea.x, at.z + g_Data.sea.z) < DeepEnough - 0.05f)
    {
        return true;
    }

    dive.falling = !shore && at.y < floor - 0.7f && dive.eye.y < GrottoTop;
    if (at.y > floor - 1.0f)
    {
        dive.fallen = false;
    }
    else if (!shore && at.y < floor - 4.5f && !dive.fallen)
    {
        dive.fallen = true;
        ContactMessage message;
        message.point = {at.x, at.y, at.z, 0.0f};
        message.hitKinds = HitFallingThrough;
        message.damage = 100;
        CallVirtual<void>(agent, agent->vtable, CharacterAgent::ContactSlot, &message, agent->instance, 1u);
        Native::Log("dive: down a hole");
    }

    // His head stops at the roof: under it, whatever threw him up
    constexpr f32 Tall = 1.75f;
    const Vector4& over = g_Data.grotto[nearest];
    const f32 roof = over.y + std::sqrt(std::max(0.0f, over.w * over.w - std::min(best, over.w * over.w))) * 0.88f;
    if (at.y + Tall > roof && at.y > floor + 1.0f)
    {
        Put(instance, at.x, std::max(roof - Tall, floor + 0.5f), at.z);
        agent->velocity.y = std::min(agent->velocity.y, 0.0f);
    }

    // A spring crate's bounce, higher than elsewhere: over the wall it's before (five metres; a jump of his own is two)
    constexpr f32 Bounce = 21.0f;
    for (const Vector4& spring : g_Data.springs)
    {
        const f32 sx = at.x - spring.x;
        const f32 sz = at.z - spring.z;
        if (dive.rose <= 1.0f && agent->velocity.y > 3.0f && agent->velocity.y < Bounce && sx * sx + sz * sz < 1.2f * 1.2f && at.y > spring.y + 0.7f)
        {
            agent->velocity.y = Bounce;
            Native::Log("dive: up off a spring crate");
        }
    }

    dive.rose = agent->velocity.y;
    static const bool traced = std::getenv("TWIN_DIVE_TRACE") != nullptr;
    if (traced && at.y > floor + 0.9f)
    {
        Native::Log("dive: up %.2f, going %.2f, in %.4f", at.y - floor, agent->velocity.y, seconds);
    }

    dive.x = at.x;
    dive.y = at.y;
    dive.z = at.z;
    StepBeasts(agent, seconds, spins);
    return false;
}
