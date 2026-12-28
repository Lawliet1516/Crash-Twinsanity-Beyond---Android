// Android: the settings changed from the app's side panel while the game runs (GameActivity.java's SettingsPanel). They come on the
// UI's thread and are applied on the game's, at its next read of the pads, as the game's own settings screen applies them
#if defined(__ANDROID__)
#include "graphics/resolution.h"
#include "native.h"
#include "ui/nativeui.h"

#include "game/renderer.h"

#include <SDL3/SDL.h>
#include <jni.h>

#include <mutex>
#include <string>
#include <utility>
#include <vector>

void NativeGraphicsSetAspectMode(int mode);
void NativeGraphicsSetFrameSkip(int skip);

namespace NativeUi
{
bool FindOption(const char* name, Option* option);
void SetFrameLimit(s32 rate);
}

namespace
{
std::mutex g_Lock;
std::vector<std::pair<std::string, s32>> g_Asked;

void Apply(const std::string& name, s32 value)
{
    if (name == "scale")
    {
        NativeUi::Resolution resolution = NativeUi::CurrentResolution();
        resolution.scale = NativeUi::ChoiceScale(value);
        NativeUi::SetResolution(resolution);
    }
    else if (name == "live.limit")
    {
        NativeUi::SetFrameLimit(value);
    }
    else if (name == "live.skip")
    {
        NativeGraphicsSetFrameSkip(value);
    }
    else if (name == "live.aspect")
    {
        NativeGraphicsSetAspectMode(value);
    }
    else if (NativeUi::Option option; NativeUi::FindOption(name.c_str(), &option))
    {
        NativeUi::SetOption(option, value);
        if (option == NativeUi::OptionWidescreen)
        {
            g_WidescreenTv = value != 0 ? 1 : 0;
        }
    }
}
}

namespace Native
{
void LiveSettingsFrame()
{
    std::vector<std::pair<std::string, s32>> asked;
    {
        std::lock_guard<std::mutex> lock(g_Lock);
        asked.swap(g_Asked);
    }

    for (const auto& [name, value] : asked)
    {
        Apply(name, value);
    }
}
}

extern "C" JNIEXPORT void JNICALL Java_org_twinsanity_beyond_GameActivity_nativeSetting(JNIEnv* env, jclass, jstring name, jint value)
{
    const char* text = env->GetStringUTFChars(name, nullptr);
    {
        std::lock_guard<std::mutex> lock(g_Lock);
        g_Asked.emplace_back(text, value);
    }

    env->ReleaseStringUTFChars(name, text);
}

// The panel open: the window as if in the background (the game pauses itself and its sound, options.cpp), closed: in front again
extern "C" JNIEXPORT void JNICALL Java_org_twinsanity_beyond_GameActivity_nativePanel(JNIEnv*, jclass, jboolean open)
{
    SDL_Event event = {};
    event.type = open ? SDL_EVENT_WINDOW_FOCUS_LOST : SDL_EVENT_WINDOW_FOCUS_GAINED;
    SDL_PushEvent(&event);
}
#endif
