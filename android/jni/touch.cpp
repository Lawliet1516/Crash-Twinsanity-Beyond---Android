// O controle na tela (TouchPad.java) como um controle virtual do SDL: pads.cpp o abre como outro qualquer
#include <SDL3/SDL.h>
#include <jni.h>

extern "C" JNIEXPORT void JNICALL Java_org_twinsanity_beyond_TouchPad_nativePad(JNIEnv*, jclass, jint buttons, jfloat lx,
                                                                                 jfloat ly, jfloat rx, jfloat ry, jint triggers)
{
    static SDL_Joystick* pad = nullptr;
    if (pad == nullptr)
    {
        if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        {
            return;
        }

        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Controle na tela";
        SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        pad = id != 0 ? SDL_OpenJoystick(id) : nullptr;
        if (pad == nullptr)
        {
            return;
        }
    }

    for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; button++)
    {
        SDL_SetJoystickVirtualButton(pad, button, (buttons >> button) & 1);
    }

    const float sticks[4] = {lx, ly, rx, ry};
    for (int axis = 0; axis < 4; axis++)
    {
        SDL_SetJoystickVirtualAxis(pad, axis, static_cast<Sint16>(sticks[axis] * 32767.0f));
    }

    // Um gatilho solto é o mínimo do eixo
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, (triggers & 1) ? 32767 : -32768);
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, (triggers & 2) ? 32767 : -32768);
}
