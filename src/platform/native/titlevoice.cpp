// A voice as the title's logo comes in ($TWIN_TITLE_VOICE: a WAV file; the Android app's option), every time it does: on a stream of its
// own over the game's sound, at the voices' volume
#include "titlevoice.h"

#include "native.h"
#include "ui/nativeui.h"

#include <SDL3/SDL.h>
#include <cstdlib>

namespace
{
SDL_AudioStream* g_Voice = nullptr;
Uint8* g_Sound = nullptr;
Uint32 g_Bytes = 0;
}

// (Read and its device opened while the title loads: opening one takes a moment, which would put the voice behind the logo)
void Native::PrepareTitleVoice()
{
    static bool tried = false;
    const char* path = std::getenv("TWIN_TITLE_VOICE");
    if (tried || path == nullptr || path[0] == '\0')
    {
        return;
    }

    tried = true;
    SDL_AudioSpec spec = {};
    if (SDL_LoadWAV(path, &spec, &g_Sound, &g_Bytes))
    {
        g_Voice = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    }

    if (g_Voice == nullptr)
    {
        Native::Log("title: no voice: %s", SDL_GetError());
        return;
    }

    SDL_ResumeAudioStreamDevice(g_Voice);
}

void Native::PlayTitleVoice()
{
    PrepareTitleVoice();
    if (g_Voice == nullptr)
    {
        return;
    }

    SDL_ClearAudioStream(g_Voice);
    SDL_SetAudioStreamGain(g_Voice, static_cast<float>(NativeUi::GetOption(NativeUi::OptionVoiceVolume)) / 10.0f);
    SDL_PutAudioStreamData(g_Voice, g_Sound, static_cast<int>(g_Bytes));
    SDL_FlushAudioStream(g_Voice);
    Native::Log("title: the logo comes in, the voice");
}
