#pragma once

// The port (the windmill's bay and the Ostrich Cave, from the disc's concept art 21) in the sea west of the pier: its scenery, ground
// and characters are ours, made of the game's own textures where the pier has them. $TWIN_PORTO is its file (android/porto/porto.bin):
// its models, textures and collision are put in the pier's RM2 (beyondtitle.cpp), its crates and fruit the game's own; DrawWorld draws
// the scenery and moves its characters
#include "common.h"

class CharacterAgent;
struct Box;
class ObjectPlace;

namespace NativePorto
{
void DrawWorld(const ObjectPlace* camera);
// A frame of the player's: what moves moves on (the port's clock), its ground with it, and him on it
void Ride(CharacterAgent* agent, f32 seconds);
// Whether a box round a character has moving ground in it: its cache of the ground is gathered again
bool Stirs(const Box* box);
}
