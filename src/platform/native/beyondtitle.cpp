// "BEYOND" under the title's logo: the beach's RM2, read from the player's own disc, with a model of ours on a joint of the logo's
// skeleton the western logo leaves empty (it holds the Japanese title's "5"), moved as TWINSANITY's joint is, a little later. The
// game then draws it as the rest of the logo: its camera, its portal, its fades. Nothing of the game's is kept in the repository:
// android/titulo/beyond.bin has only our model, the file is made on the player's phone.
//
// An RM2 is sections in sections: a magic, the entries' count, their bytes, then each entry's place, size and ID, then the entries.
// What changes: the model and a rigid model of it (with the logo's first material) added, the logo's skeleton (OGI 0x393) given one
// rigid model more on joint 5 and joint 4's bind pose there, and its two animations (0x4A9 the entrance, 0x4AA the rest, looped)
// joint 5's tracks from joint 4's.
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace BeyondTitle
{
namespace
{
using Bytes = std::vector<std::uint8_t>;
constexpr std::uint32_t Magics[] = {0x00010001, 0x00010003};
constexpr std::uint32_t ModelId = 0xBE70BD01, RigidModelId = 0xBE70BD02;
constexpr std::uint32_t Graphics = 11, Code = 10, Models = 2, RigidModels = 3, Animations = 2, Skeletons = 3;
constexpr std::uint32_t Logo = 0x393, Entrance = 0x4A9, Rest = 0x4AA;
// BEYOND's joint and TWINSANITY's, and how many frames after it BEYOND comes in and sways
constexpr std::uint32_t Joint = 5, Like = 4;
constexpr std::uint32_t EntranceDelay = 24, RestDelay = 6;
// The skeleton's file: its counts and bounds, a joint's record (its links, then its poses), an exit point's
constexpr std::size_t SkeletonHead = 0x30, JointBytes = 100, JointPoses = 20, ExitPointBytes = 72, RigidModelBytes = 16;

// (The game's built without exceptions: the first problem is kept and everything after it does nothing)
bool g_Bad = false;

std::uint32_t U32(const Bytes& b, std::size_t at)
{
    std::uint32_t v = 0;
    if (at + 4 > b.size())
    {
        g_Bad = true;
        return 0;
    }

    std::memcpy(&v, &b[at], 4);
    return v;
}

std::uint16_t U16(const Bytes& b, std::size_t at)
{
    std::uint16_t v = 0;
    if (at + 2 > b.size())
    {
        g_Bad = true;
        return 0;
    }

    std::memcpy(&v, &b[at], 2);
    return v;
}

template <typename T>
void Put(Bytes& b, T value)
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
    b.insert(b.end(), bytes, bytes + sizeof(T));
}

struct Entry
{
    std::uint32_t id;
    Bytes data;
};

struct Section
{
    std::uint32_t magic = 0;
    std::vector<Entry> entries;

    Entry* Find(std::uint32_t id)
    {
        for (Entry& entry : entries)
        {
            if (entry.id == id)
            {
                return &entry;
            }
        }

        g_Bad = true;
        return nullptr;
    }
};

Section Parse(const Bytes& b)
{
    Section section;
    section.magic = U32(b, 0);
    const std::uint32_t count = U32(b, 4);
    if ((section.magic != Magics[0] && section.magic != Magics[1]) || 12 + 12ull * count > b.size())
    {
        g_Bad = true;
        return section;
    }

    for (std::uint32_t i = 0; i < count; i++)
    {
        const std::size_t at = U32(b, 12 + 12 * i);
        const std::size_t size = U32(b, 16 + 12 * i);
        if (at + size > b.size())
        {
            g_Bad = true;
            return section;
        }

        section.entries.push_back({U32(b, 20 + 12 * i), Bytes(b.begin() + static_cast<std::ptrdiff_t>(at),
                                                             b.begin() + static_cast<std::ptrdiff_t>(at + size))});
    }

    return section;
}

Bytes Build(const Section& section)
{
    Bytes out;
    std::uint32_t total = 0;
    for (const Entry& entry : section.entries)
    {
        total += static_cast<std::uint32_t>(entry.data.size());
    }

    const auto count = static_cast<std::uint32_t>(section.entries.size());
    out.reserve(12 + 12 * count + total);
    Put(out, section.magic);
    Put(out, count);
    Put(out, total);
    std::uint32_t at = 12 + 12 * count;
    for (const Entry& entry : section.entries)
    {
        Put(out, at);
        Put(out, static_cast<std::uint32_t>(entry.data.size()));
        Put(out, entry.id);
        at += static_cast<std::uint32_t>(entry.data.size());
    }

    for (const Entry& entry : section.entries)
    {
        out.insert(out.end(), entry.data.begin(), entry.data.end());
    }

    return out;
}

// The section WITHIN's section ID changed
void Edit(Section& within, std::uint32_t id, const std::function<void(Section&)>& change)
{
    if (Entry* entry = within.Find(id); entry != nullptr)
    {
        Section section = Parse(entry->data);
        if (!g_Bad)
        {
            change(section);
            entry->data = Build(section);
        }
    }
}

// (The graphics' sections are in their IDs' order, from the greatest)
void Add(Section& section, std::uint32_t id, Bytes data)
{
    std::size_t place = 0;
    while (place < section.entries.size() && section.entries[place].id > id)
    {
        place++;
    }

    section.entries.insert(section.entries.begin() + static_cast<std::ptrdiff_t>(place), Entry{id, std::move(data)});
}

// An animation's joints' tracks (include/game/animation.h: AnimationLayout, JointTrackSettings)
struct Tracks
{
    static constexpr std::uint32_t Channels = 9;
    struct Settings
    {
        std::uint16_t flags, statics, staticIndex, frameIndex;
    };
    std::uint32_t bits = 0, layout = 0;
    std::uint16_t frames = 0;
    std::vector<Settings> joints;
    std::vector<std::int16_t> statics;
    std::vector<std::vector<std::int16_t>> values;
    Bytes rest;

    void Read(const Bytes& b)
    {
        bits = U32(b, 0);
        layout = U32(b, 4);
        frames = U16(b, 8);
        const std::uint32_t staticCount = layout >> 11 & 2047, frameCount = layout >> 22;
        std::size_t at = 10;
        for (std::uint32_t i = 0; i < (layout & 127); i++, at += 8)
        {
            joints.push_back({U16(b, at), U16(b, at + 2), U16(b, at + 4), U16(b, at + 6)});
        }

        for (std::uint32_t i = 0; i < staticCount; i++, at += 2)
        {
            statics.push_back(static_cast<std::int16_t>(U16(b, at)));
        }

        values.resize(frames);
        for (auto& frame : values)
        {
            for (std::uint32_t i = 0; i < frameCount; i++, at += 2)
            {
                frame.push_back(static_cast<std::int16_t>(U16(b, at)));
            }
        }

        if (at > b.size() || joints.size() <= Joint || frames == 0 || (layout >> 7 & 15) != Channels)
        {
            g_Bad = true;
            return;
        }

        rest.assign(b.begin() + static_cast<std::ptrdiff_t>(at), b.end());
    }

    // A joint's translation, turns and scale at a frame
    void At(std::uint32_t joint, std::uint32_t frame, std::int16_t out[Channels]) const
    {
        std::size_t fixed = joints[joint].staticIndex, moving = joints[joint].frameIndex;
        for (std::uint32_t channel = 0; channel < Channels; channel++)
        {
            const bool isStatic = (joints[joint].statics >> channel & 1) != 0;
            const std::vector<std::int16_t>& from = isStatic ? statics : values[frame];
            std::size_t& index = isStatic ? fixed : moving;
            if (index >= from.size())
            {
                g_Bad = true;
                return;
            }

            out[channel] = from[index++];
        }
    }

    Bytes Write() const
    {
        Bytes out;
        Put(out, bits);
        Put(out, static_cast<std::uint32_t>((layout & 0x7FF) | statics.size() << 11 | values[0].size() << 22));
        Put(out, frames);
        for (const Settings& s : joints)
        {
            Put(out, s);
        }

        for (std::int16_t v : statics)
        {
            Put(out, v);
        }

        for (const auto& frame : values)
        {
            for (std::int16_t v : frame)
            {
                Put(out, v);
            }
        }

        out.insert(out.end(), rest.begin(), rest.end());
        return out;
    }
};

// Joint 5's tracks: joint 4's at the frame BEFORE gives for each, at the model's own place
void Follow(Entry* entry, const std::int16_t place[3], std::int16_t restingZ, const std::function<std::uint32_t(std::uint32_t, std::uint32_t)>& before)
{
    if (entry == nullptr || g_Bad)
    {
        return;
    }

    Tracks tracks;
    tracks.Read(entry->data);
    if (g_Bad)
    {
        return;
    }

    std::vector<std::vector<std::int16_t>> added(tracks.frames);
    for (std::uint32_t frame = 0; frame < tracks.frames; frame++)
    {
        std::int16_t c[Tracks::Channels] = {};
        tracks.At(Like, before(frame, tracks.frames), c);
        added[frame] = {static_cast<std::int16_t>(place[2] + c[2] - restingZ), c[3], c[6], c[7], c[8]};
    }

    // (x, y and the turns about y and z stay as they are)
    constexpr std::uint16_t Still = 0b000110011;
    tracks.joints[Joint] = {tracks.joints[Like].flags, Still, static_cast<std::uint16_t>(tracks.statics.size()),
                            static_cast<std::uint16_t>(tracks.values[0].size())};
    tracks.statics.insert(tracks.statics.end(), {place[0], place[1], 0, 0});
    for (std::uint32_t frame = 0; frame < tracks.frames; frame++)
    {
        tracks.values[frame].insert(tracks.values[frame].end(), added[frame].begin(), added[frame].end());
    }

    if (tracks.statics.size() > 2047 || tracks.values[0].size() > 1023)
    {
        g_Bad = true;
        return;
    }

    entry->data = tracks.Write();
}
}

// The beach's RM2 with BEYOND (MODEL: beyond.bin); empty when the file isn't the one expected
std::vector<std::uint8_t> Patch(const std::vector<std::uint8_t>& beach, const std::vector<std::uint8_t>& model)
{
    g_Bad = model.size() < 16 || std::memcmp(model.data(), "BYD1", 4) != 0;
    if (g_Bad)
    {
        return {};
    }

    std::int16_t place[3];
    std::memcpy(place, &model[4], sizeof(place));
    Section file = Parse(beach);
    std::uint32_t firstRigidModel = 0;
    Edit(file, Code, [&](Section& code) {
        Edit(code, Skeletons, [&](Section& skeletons) {
            Entry* logo = skeletons.Find(Logo);
            if (logo == nullptr)
            {
                return;
            }

            Bytes& b = logo->data;
            const std::size_t joints = b.size() > 8 ? b[0] : 0, rigidModels = b.size() > 8 ? b[5] : 0;
            const std::size_t links = SkeletonHead + JointBytes * joints + ExitPointBytes * (b.size() > 8 ? b[1] : 0);
            if (joints <= Joint || rigidModels == 0 || rigidModels > 200 || links + 5 * rigidModels > b.size())
            {
                g_Bad = true;
                return;
            }

            for (std::size_t i = 0; i < rigidModels; i++)
            {
                g_Bad = g_Bad || b[links + i] == Joint;
            }

            firstRigidModel = U32(b, links + rigidModels);
            std::memcpy(&b[SkeletonHead + JointBytes * Joint + JointPoses], &b[SkeletonHead + JointBytes * Like + JointPoses],
                        JointBytes - JointPoses);
            b[5]++;
            Bytes id;
            Put(id, RigidModelId);
            b.insert(b.begin() + static_cast<std::ptrdiff_t>(links + 5 * rigidModels), id.begin(), id.end());
            b.insert(b.begin() + static_cast<std::ptrdiff_t>(links + rigidModels), static_cast<std::uint8_t>(Joint));
        });
        Edit(code, Animations, [&](Section& animations) {
            Entry* rest = animations.Find(Rest);
            Entry* entrance = animations.Find(Entrance);
            if (rest == nullptr || entrance == nullptr)
            {
                return;
            }

            Tracks resting;
            resting.Read(rest->data);
            std::int16_t c[Tracks::Channels] = {};
            if (!g_Bad)
            {
                resting.At(Like, 0, c);
            }

            Follow(entrance, place, c[2], [](std::uint32_t frame, std::uint32_t) { return frame > EntranceDelay ? frame - EntranceDelay : 0; });
            Follow(rest, place, c[2], [](std::uint32_t frame, std::uint32_t frames) { return (frame + frames - RestDelay % frames) % frames; });
        });
    });
    Edit(file, Graphics, [&](Section& graphics) {
        Edit(graphics, RigidModels, [&](Section& rigidModels) {
            const Entry* first = rigidModels.Find(firstRigidModel);
            if (first == nullptr || first->data.size() != RigidModelBytes)
            {
                g_Bad = true;
                return;
            }

            // (Its version, one material, that material, then its model)
            Bytes ours(first->data.begin(), first->data.end() - 4);
            Put(ours, ModelId);
            Add(rigidModels, RigidModelId, std::move(ours));
        });
        Edit(graphics, Models, [&](Section& models) { Add(models, ModelId, Bytes(model.begin() + 12, model.end())); });
    });
    return g_Bad ? Bytes{} : Build(file);
}
}
