#include "config.h"

#include <SDL.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "doomtype.h"
#include "m_argv.h"
#include "m_misc.h"
#include "xbox_logging.h"
#include "xbox_storage.h"

void D_DoomMain(void);
char *Xbox_LauncherSelectWad(void);
void Xbox_ShowErrorScreen(const char *title, const char *message);

static int Xbox_LogLifecycleEvent(void *userdata, SDL_Event *event)
{
    (void) userdata;
    Xbox_Log("SDL event watch: type=%u", event->type);
    switch (event->type)
    {
        case SDL_CONTROLLERDEVICEADDED:
            Xbox_Log("controller connected: device_index=%d", event->cdevice.which);
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            Xbox_Log("controller disconnected: instance=%d", event->cdevice.which);
            break;
        case SDL_JOYDEVICEADDED:
            Xbox_Log("joystick connected: device_index=%d", event->jdevice.which);
            break;
        case SDL_JOYDEVICEREMOVED:
            Xbox_Log("joystick disconnected: instance=%d", event->jdevice.which);
            break;
        case SDL_CONTROLLERDEVICEREMAPPED:
            Xbox_Log("controller remapped: instance=%d", event->cdevice.which);
            break;
        case SDL_CONTROLLERBUTTONDOWN:
            if (event->cbutton.button == SDL_CONTROLLER_BUTTON_B)
            {
                Xbox_BTraceReset("SDL_CONTROLLERBUTTONDOWN button=1");
            }
            Xbox_LogSetControllerEvent("SDL_CONTROLLERBUTTONDOWN button");
            Xbox_Log("controller button down: instance=%u button=%u",
                     event->cbutton.which, event->cbutton.button);
            break;
        case SDL_JOYBUTTONDOWN:
            if (event->jbutton.button == 1)
            {
                Xbox_BTraceReset("SDL_JOYBUTTONDOWN raw button=1");
            }
            Xbox_Log("joystick button down: instance=%u button=%u",
                     event->jbutton.which, event->jbutton.button);
            break;
        case SDL_CONTROLLERBUTTONUP:
            Xbox_LogSetControllerEvent("SDL_CONTROLLERBUTTONUP button");
            Xbox_Log("controller button up: instance=%u button=%u",
                     event->cbutton.which, event->cbutton.button);
            break;
        case SDL_CONTROLLERAXISMOTION:
            Xbox_LogSetControllerEvent("SDL_CONTROLLERAXISMOTION axis");
            Xbox_Log("controller axis motion: instance=%u axis=%u value=%d",
                     event->caxis.which, event->caxis.axis, event->caxis.value);
            break;
        case SDL_WINDOWEVENT:
            Xbox_Log("SDL window event: subtype=%u window=%u",
                     event->window.event, event->window.windowID);
            break;
        case SDL_APP_WILLENTERBACKGROUND:
            Xbox_BTrace("app lifecycle callback: SDL_APP_WILLENTERBACKGROUND");
            Xbox_ControllerLogLifecycle("SDL_APP_WILLENTERBACKGROUND");
            Xbox_LogSetBackgrounded(1);
            Xbox_Log("lifecycle: app will enter background");
            break;
        case SDL_APP_DIDENTERBACKGROUND:
            Xbox_BTrace("app lifecycle callback: SDL_APP_DIDENTERBACKGROUND");
            Xbox_ControllerLogLifecycle("SDL_APP_DIDENTERBACKGROUND");
            Xbox_LogSetBackgrounded(1);
            Xbox_Log("lifecycle: app entered background");
            break;
        case SDL_APP_WILLENTERFOREGROUND:
            Xbox_BTrace("app lifecycle callback: SDL_APP_WILLENTERFOREGROUND");
            Xbox_ControllerLogLifecycle("SDL_APP_WILLENTERFOREGROUND");
            Xbox_Log("lifecycle: app will enter foreground");
            break;
        case SDL_APP_DIDENTERFOREGROUND:
            Xbox_BTrace("app lifecycle callback: SDL_APP_DIDENTERFOREGROUND");
            Xbox_LogSetBackgrounded(0);
            Xbox_ControllerLogLifecycle("SDL_APP_DIDENTERFOREGROUND");
            Xbox_Log("lifecycle: app entered foreground");
            break;
        case SDL_QUIT:
            Xbox_Log("lifecycle: SDL quit event");
            Xbox_LogShutdown("SDL_QUIT received");
            break;
        default:
            break;
    }
    return 0;
}

static int AddSelectedWad(char *path)
{
    char **newargv = malloc((myargc + 3) * sizeof(*newargv));
    if (newargv == NULL)
    {
        free(path);
        Xbox_LogError("allocate selected WAD arguments", "out of memory");
        return 0;
    }

    for (int i = 0; i < myargc; ++i)
    {
        newargv[i] = myargv[i];
    }
    newargv[myargc] = M_StringDuplicate("-iwad");
    if (newargv[myargc] == NULL)
    {
        free(path);
        free(newargv);
        Xbox_LogError("copy selected WAD option", "out of memory");
        return 0;
    }
    newargv[myargc + 1] = path;
    newargv[myargc + 2] = NULL;
    free(myargv);
    myargv = newargv;
    myargc += 2;
    return 1;
}

int main(int argc, char **argv)
{
    Xbox_LogSetState("startup");
    Xbox_Log("================================");
    Xbox_Log("Chocolate Doom Xbox Controller Test");
    Xbox_Log("Build: %s", PACKAGE_STRING);
    Xbox_Log("Controller diagnostics enabled");
    Xbox_Log("================================");
    Xbox_Log("application startup; argc=%d", argc);
    myargc = argc;
    myargv = malloc((argc + 1) * sizeof(*myargv));
    if (myargv == NULL)
    {
        Xbox_LogError("allocate command line", "out of memory");
        Xbox_ShowErrorScreen("STARTUP ERROR", "NOT ENOUGH MEMORY");
        return 1;
    }

    for (int i = 0; i < argc; ++i)
    {
        myargv[i] = M_StringDuplicate(argv[i]);
    }
    myargv[argc] = NULL;

    if (M_ParmExists("-version") || M_ParmExists("--version"))
    {
        Xbox_Log("version request handled");
        puts(PACKAGE_STRING);
        return 0;
    }

    M_FindResponseFile();
    M_SetExeDir();
    char *localState = Xbox_GetLocalStatePath();
    char *roamingState = Xbox_GetRoamingStatePath();
    char *wadDirectory = Xbox_GetWadDirectory();
    Xbox_LogPath("LocalState", localState);
    Xbox_LogPath("RoamingState", roamingState);
    Xbox_LogPath("WAD directory", wadDirectory);
    free(localState);
    free(roamingState);
    free(wadDirectory);
    if (!Xbox_EnsureDataDirectories())
    {
        Xbox_Log("filesystem initialization failed");
        Xbox_ShowErrorScreen("STORAGE ERROR", "LOCALSTATE/WAD IS NOT AVAILABLE");
        return 1;
    }
    Xbox_Log("filesystem initialization succeeded");

#ifdef SDL_HINT_NO_SIGNAL_HANDLERS
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#endif
    SDL_AddEventWatch(Xbox_LogLifecycleEvent, NULL);

    if (!M_ParmExists("-iwad") && !M_ParmExists("-nolauncher"))
    {
        Xbox_LogSetState("launcher");
        Xbox_Log("SDL initialization begin");
        Xbox_BTrace("xbox_main launcher entry: Xbox_LauncherSelectWad");
        char *selected = Xbox_LauncherSelectWad();
        if (selected == NULL)
        {
            Xbox_BTrace("xbox_main launcher exit handling: selected=NULL");
            Xbox_Log("launcher returned without a selected WAD");
            Xbox_LogShutdown("launcher exit");
            puts("No IWAD selected. Place a legally obtained WAD in LocalState/WAD.");
            Xbox_BTrace("xbox_main launcher exit handling: return 1");
            return 1;
        }
        Xbox_BTrace("xbox_main launcher exit handling: selected WAD returned");
        if (!AddSelectedWad(selected))
        {
            Xbox_ShowErrorScreen("STARTUP ERROR", "COULD NOT SELECT THE WAD");
            return 1;
        }
    }

    Xbox_LogSetState("gameplay");
    Xbox_Log("starting Chocolate Doom engine");
    D_DoomMain();
    SDL_DelEventWatch(Xbox_LogLifecycleEvent, NULL);
    Xbox_LogShutdown("normal application shutdown");
    return 0;
}
