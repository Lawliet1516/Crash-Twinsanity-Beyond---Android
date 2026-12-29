#pragma once

// The calling thread is one of the few a frame waits for (the game's, the render thread's, Vulkan's): on Android it's given the
// display's priority and kept off the small cores, where the system puts it when it has slept for a moment and a frame then takes
// twice as long. $TWIN_BIG_CORES=0 leaves it to the system. Nothing elsewhere
void NativeHeavyThread(const char* name);
