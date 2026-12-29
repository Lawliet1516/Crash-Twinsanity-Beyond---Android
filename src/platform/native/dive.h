#pragma once

// The dive (a test level of our own in the beach's sea): Crash with a diving suit swims under the water, over a sea floor of ours.
// $TWIN_DIVE is its file (android/mergulho/mergulho.bin: our models, the floor's heights, where things stand, our animations);
// its models are put in the beach's RM2 as BEYOND is (beyondtitle.cpp), rigid models more of Crash's skeleton: the suit's on their
// joints, the sea floor's on the root's, which only DrawWorld draws
#include "common.h"

#include <vector>

class CharacterAgent;
struct ChunkData;
struct ChunkLights;
struct GameOGI;
struct InstanceContext;
struct JointAnimator;
struct Matrix4x4;
struct Vector4;
class ObjectPlace;

namespace NativeDive
{
// Whether the character's frame is the dive's: moved by it, faster while he spins (then only his spin, his hits, his touches and
// his hurt are the game's)
// LOOK: the camera's stick, which turns the view about him and his head the same way
bool Swims(CharacterAgent* agent, f32 seconds, bool spins, f32 lookX, f32 lookY);
// The joints of an animator's model about to be worked out, and after; a joint's own animation changed to the dive's
void BeginPose(const void* animator);
void EndPose();
bool Poses();
// (The tests': where a joint came out)
void JointMade(u32 joint, const Matrix4x4* matrix);
void PoseJoint(JointAnimator* animator);
// A model's rigid model, whether it's drawn now (the suit's only while it's worn, the sea floor's never with Crash)
bool Draws(const GameOGI* ogi, u32 index);
// Crash's face and shoes while he wears the suit: the shape the mouth takes (-1: his own) and the joints left out of his skin
s32 Mouth(const GameOGI* ogi);
bool HidesJoint(const GameOGI* ogi, u32 joint);
// The sea floor and what lives there
void DrawWorld(const ObjectPlace* camera);
// Whether he swims; a place for the camera kept between the sea floor and the surface while he does: whether it changed
bool Swimming();
// Whether the camera's the dive's: under the sea, or as he falls down a hole of the cave
bool HoldsCamera();
// A place of the camera in the cave he walks kept off its roof and walls
void KeepsUnderRoof(Vector4* place);
// The camera's place behind him and what it looks at, and its angles (radians)
void Camera(Vector4* point, Vector4* place, f32* pitch, f32* yaw);
bool KeepsCamera(Vector4* place);
// The keys he carries, while he swims (-1: not shown), and whether he's being told a chest is locked
s32 KeysShown();
bool LockedShown();
// (By the guardian, not a lock)
bool GuardedShown();
// A crate his spin hit: the suit's, and he has it on
void CrateSpun(InstanceContext* crate);
// Pieces of a level's scenery as they're read: the two palms and the rock where the cave's mouth is put out of sight
void ClearsMouth(Matrix4x4* matrices, u32 count);
// Whether he was just put elsewhere (told once): his camera starts again
bool Moved();
// Whether he was just carried from one of the cave's two entrances to the other, the same (told once): by how much
bool Carried(Vector4* by);
// How deep the camera is under the water, 0 above it
f32 CameraDepth();
}
