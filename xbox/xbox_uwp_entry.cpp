#include "xbox_logging.h"

#include <SDL_main.h>

#include <windows.h>

int CALLBACK WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    Xbox_LogDebug("process startup");
    Xbox_LogDebug("WinMain entry reached");
    int result = SDL_WinRTRunApp(SDL_main, nullptr);
    Xbox_LogDebug("SDL WinRT application returned: %d", result);
    return result;
}
