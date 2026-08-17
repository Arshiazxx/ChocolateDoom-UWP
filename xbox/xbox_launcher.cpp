#include "xbox_font.h"
#include "xbox_logging.h"
#include "xbox_storage.h"

#include "config.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

struct WadEntry
{
    std::string label;
    std::string path;
};

static bool HasWadExtension(const std::filesystem::path &path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == ".wad";
}

static std::vector<WadEntry> FindWads()
{
    std::vector<WadEntry> result;
    char *wadDirectory = Xbox_GetWadDirectory();
    if (wadDirectory == nullptr)
    {
        Xbox_LogError("scan WAD directory", "path is unavailable");
        return result;
    }

    Xbox_LogPath("scan WAD directory", wadDirectory);

    try
    {
        for (const auto &entry : std::filesystem::directory_iterator(wadDirectory))
        {
            if (entry.is_regular_file() && HasWadExtension(entry.path()))
            {
                result.push_back({entry.path().filename().string(), entry.path().string()});
                Xbox_Log("WAD found: %s", entry.path().filename().string().c_str());
            }
        }
    }
    catch (const std::exception &error)
    {
        Xbox_LogError("scan WAD directory", error.what());
    }

    std::free(wadDirectory);
    std::sort(result.begin(), result.end(),
              [](const WadEntry &a, const WadEntry &b) { return a.label < b.label; });
    return result;
}

static void DrawErrorScreen(SDL_Renderer *renderer, const char *title,
                            const char *message)
{
    int width = 0;
    int height = 0;
    SDL_GetRendererOutputSize(renderer, &width, &height);
    SDL_SetRenderDrawColor(renderer, 30, 8, 12, 255);
    SDL_RenderClear(renderer);
    SDL_Color white = {255, 240, 240, 255};
    SDL_Color muted = {255, 180, 180, 255};
    Xbox_DrawText(renderer, title, 48, 48, 5, white);
    Xbox_DrawText(renderer, message, 52, 150, 3, muted);
    Xbox_DrawText(renderer, "SEE LOCALSTATE/XBOX.LOG FOR DETAILS", 52, 220, 2, muted);
    Xbox_DrawText(renderer, "PRESS A, START, B, OR ESCAPE", 52, height - 80, 3, white);
    SDL_RenderPresent(renderer);
}

extern "C" void Xbox_ShowErrorScreen(const char *title, const char *message)
{
    Xbox_Log("show error screen: %s - %s", title, message);
    Uint32 initialized = SDL_WasInit(SDL_INIT_VIDEO);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) < 0)
    {
        Xbox_LogError("initialize SDL for error screen", SDL_GetError());
        return;
    }

    SDL_Window *window = SDL_CreateWindow(
        "Chocolate Doom Xbox Edition", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
        1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *renderer = window == nullptr ? nullptr
        : SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr && window != nullptr)
    {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (renderer == nullptr)
    {
        Xbox_LogError("create error screen renderer", SDL_GetError());
        if (window != nullptr) SDL_DestroyWindow(window);
        if (!initialized) SDL_Quit();
        return;
    }

    DrawErrorScreen(renderer, title, message);
    Uint32 deadline = SDL_GetTicks() + 5000;
    bool waiting = true;
    while (waiting && SDL_GetTicks() < deadline)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            Xbox_Log("SDL event received: type=%u state=launcher-error", event.type);
            if (event.type == SDL_QUIT || event.type == SDL_KEYDOWN ||
                (event.type == SDL_CONTROLLERBUTTONDOWN &&
                 (event.cbutton.button == SDL_CONTROLLER_BUTTON_A ||
                  event.cbutton.button == SDL_CONTROLLER_BUTTON_B ||
                  event.cbutton.button == SDL_CONTROLLER_BUTTON_START)))
            {
                if (event.type == SDL_CONTROLLERBUTTONDOWN &&
                    event.cbutton.button == SDL_CONTROLLER_BUTTON_B)
                {
                    Xbox_BTrace("launcher-error B handler entry");
                }
                waiting = false;
            }
        }
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    Xbox_BTrace("launcher-error SDL_DestroyRenderer");
    SDL_DestroyWindow(window);
    Xbox_BTrace("launcher-error SDL_DestroyWindow");
    if (!initialized)
    {
        Xbox_BTrace("launcher-error SDL_Quit");
        SDL_Quit();
    }
}

static char *CopyPath(const std::string &path)
{
    char *result = static_cast<char *>(std::malloc(path.size() + 1));
    if (result != nullptr)
    {
        std::memcpy(result, path.c_str(), path.size() + 1);
    }
    return result;
}

static void AddXboxLauncherFallbackMapping(int index)
{
    const char *name = SDL_JoystickNameForIndex(index);
    Uint16 vendor = SDL_JoystickGetDeviceVendor(index);
    SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(index);
    char guidString[33];
    char mapping[512];

    if (SDL_IsGameController(index) ||
        (vendor != 0x045e && (name == nullptr ||
                              std::strstr(name, "Xbox") == nullptr)))
    {
        return;
    }

    SDL_JoystickGetGUIDString(guid, guidString, sizeof(guidString));
    std::snprintf(mapping, sizeof(mapping),
                  "%s,Xbox Controller,a:b0,b:b1,x:b2,y:b3,"
                  "back:b6,start:b7,leftshoulder:b4,rightshoulder:b5,"
                  "leftstick:b8,rightstick:b9,leftx:a0,lefty:a1,"
                  "rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5,"
                  "platform:Windows",
                  guidString);
    int result = SDL_GameControllerAddMapping(mapping);
    Xbox_Log("launcher Xbox mapping: index=%d guid=%s result=%d",
             index, guidString, result);
}

static const char *LauncherControllerButtonName(Uint8 button)
{
    switch (button)
    {
        case SDL_CONTROLLER_BUTTON_A: return "SDL_CONTROLLER_BUTTON_A";
        case SDL_CONTROLLER_BUTTON_B: return "SDL_CONTROLLER_BUTTON_B";
        case SDL_CONTROLLER_BUTTON_X: return "SDL_CONTROLLER_BUTTON_X";
        case SDL_CONTROLLER_BUTTON_Y: return "SDL_CONTROLLER_BUTTON_Y";
        case SDL_CONTROLLER_BUTTON_START: return "SDL_CONTROLLER_BUTTON_START";
        case SDL_CONTROLLER_BUTTON_BACK: return "SDL_CONTROLLER_BUTTON_BACK";
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return "SDL_CONTROLLER_BUTTON_DPAD_UP";
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "SDL_CONTROLLER_BUTTON_DPAD_DOWN";
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "SDL_CONTROLLER_BUTTON_DPAD_LEFT";
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "SDL_CONTROLLER_BUTTON_DPAD_RIGHT";
        default: return "SDL_CONTROLLER_BUTTON_UNKNOWN";
    }
}

#ifdef XBOX_UWP
static const char *LauncherSDLInputEventName(Uint32 type)
{
    switch (type)
    {
        case SDL_KEYDOWN: return "SDL_KEYDOWN";
        case SDL_KEYUP: return "SDL_KEYUP";
        case SDL_CONTROLLERBUTTONDOWN: return "SDL_CONTROLLERBUTTONDOWN";
        case SDL_CONTROLLERBUTTONUP: return "SDL_CONTROLLERBUTTONUP";
        case SDL_CONTROLLERAXISMOTION: return "SDL_CONTROLLERAXISMOTION";
        case SDL_JOYBUTTONDOWN: return "SDL_JOYBUTTONDOWN";
        case SDL_JOYBUTTONUP: return "SDL_JOYBUTTONUP";
        case SDL_JOYAXISMOTION: return "SDL_JOYAXISMOTION";
        case SDL_JOYHATMOTION: return "SDL_JOYHATMOTION";
        case SDL_WINDOWEVENT: return "SDL_WINDOWEVENT";
        case SDL_APP_WILLENTERBACKGROUND: return "SDL_APP_WILLENTERBACKGROUND";
        case SDL_APP_DIDENTERBACKGROUND: return "SDL_APP_DIDENTERBACKGROUND";
        case SDL_APP_WILLENTERFOREGROUND: return "SDL_APP_WILLENTERFOREGROUND";
        case SDL_APP_DIDENTERFOREGROUND: return "SDL_APP_DIDENTERFOREGROUND";
        case SDL_QUIT: return "SDL_QUIT";
        default: return "SDL_OTHER";
    }
}

static void LauncherLogSDLInputEvent(const SDL_Event &event)
{
    char detail[160] = {0};
    if (event.type == SDL_CONTROLLERBUTTONDOWN || event.type == SDL_CONTROLLERBUTTONUP)
    {
        std::snprintf(detail, sizeof(detail), "button=%u state=%s", event.cbutton.button,
                      event.type == SDL_CONTROLLERBUTTONDOWN ? "down" : "up");
    }
    else if (event.type == SDL_JOYBUTTONDOWN || event.type == SDL_JOYBUTTONUP)
    {
        std::snprintf(detail, sizeof(detail), "button=%u state=%s", event.jbutton.button,
                      event.type == SDL_JOYBUTTONDOWN ? "down" : "up");
    }
    else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)
    {
        std::snprintf(detail, sizeof(detail), "key=%d scancode=%d mod=0x%04x",
                      event.key.keysym.sym, event.key.keysym.scancode, event.key.keysym.mod);
    }
    else if (event.type == SDL_WINDOWEVENT)
    {
        std::snprintf(detail, sizeof(detail), "subtype=%u", event.window.event);
    }

    if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.button == SDL_CONTROLLER_BUTTON_B)
    {
        Xbox_StartBEventCorrelation("SDL_CONTROLLER_BUTTON_B", event.cbutton.timestamp);
    }
    else if (event.type == SDL_JOYBUTTONDOWN && event.jbutton.button == 1)
    {
        Xbox_StartBEventCorrelation("SDL_JOYBUTTONDOWN button=1", event.jbutton.timestamp);
    }
    Xbox_LogInputEvent(event.type, LauncherSDLInputEventName(event.type),
                       event.common.timestamp, detail);
}
#endif

static int CountLauncherGameControllers(void)
{
    int count = 0;
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
    {
        if (SDL_IsGameController(i))
        {
            ++count;
        }
    }
    return count;
}

static SDL_GameController *OpenLauncherController(SDL_Window *window)
{
    Uint32 windowFlags = window != nullptr ? SDL_GetWindowFlags(window) : 0;
    if (Xbox_LogIsBackgrounded() || !(windowFlags & SDL_WINDOW_INPUT_FOCUS))
    {
        Xbox_Log("controller open deferred: backgrounded=%d window_flags=0x%08x",
                 Xbox_LogIsBackgrounded(), windowFlags);
        return nullptr;
    }

    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) < 0)
    {
        Xbox_LogError("initialize launcher controller subsystem", SDL_GetError());
        return nullptr;
    }

    SDL_JoystickEventState(SDL_ENABLE);
    SDL_GameControllerEventState(SDL_ENABLE);
    SDL_PumpEvents();

    {
        SDL_Event queuedEvent;
        int queued = SDL_PeepEvents(&queuedEvent, 1, SDL_PEEKEVENT,
                                    SDL_FIRSTEVENT, SDL_LASTEVENT);
        Xbox_Log("launcher controller queue probe: joysticks=%d gamecontrollers=%d queued=%d next_type=%u",
                 SDL_NumJoysticks(), CountLauncherGameControllers(), queued,
                 queued == 1 ? queuedEvent.type : 0u);
    }

    int joystickCount = SDL_NumJoysticks();
    Xbox_Log("controller initialization timing: window foreground confirmed; scanning %d joystick(s)",
             joystickCount);
    for (int i = 0; i < joystickCount; ++i)
    {
#ifdef XBOX_UWP
        AddXboxLauncherFallbackMapping(i);
#endif
        if (SDL_IsGameController(i))
        {
            Xbox_Log("SDL_GameControllerOpen owner=launcher index=%d", i);
            SDL_GameController *controller = SDL_GameControllerOpen(i);
            if (controller != nullptr)
            {
                SDL_Joystick *raw = SDL_GameControllerGetJoystick(controller);
                int instance = raw != nullptr ? (int) SDL_JoystickInstanceID(raw) : -1;
                Xbox_Log("launcher controller opened after window creation: name=%s instance=%d attached=%d",
                         SDL_GameControllerName(controller) != nullptr
                             ? SDL_GameControllerName(controller) : "<unnamed>",
                         instance,
                         SDL_GameControllerGetAttached(controller));
                if (!Xbox_ControllerClaim("launcher", instance))
                {
                    Xbox_Log("SDL_GameControllerClose owner=launcher reason=ownership-denied instance=%d",
                             instance);
                    SDL_GameControllerClose(controller);
                    continue;
                }
                return controller;
            }
            Xbox_LogError("open controller after window creation", SDL_GetError());
        }
    }

    Xbox_Log("controller scan: no SDL game controller opened while foregrounded");
    return nullptr;
}

static void CloseLauncherController(SDL_GameController *&controller, const char *reason)
{
    if (controller != nullptr)
    {
        SDL_Joystick *raw = SDL_GameControllerGetJoystick(controller);
        int instance = raw != nullptr ? (int) SDL_JoystickInstanceID(raw) : -1;
        Xbox_Log("SDL_GameControllerClose owner=launcher reason=%s instance=%d",
                 reason != nullptr ? reason : "unknown", instance);
        SDL_GameControllerClose(controller);
        Xbox_ControllerRelease("launcher", instance);
        controller = nullptr;
    }
}

extern "C" char *Xbox_LauncherSelectWad(void)
{
    Xbox_LogSetState("launcher");
    if (!Xbox_EnsureDataDirectories())
    {
        Xbox_BTrace("launcher return nullptr: storage failure");
        Xbox_ShowErrorScreen("STORAGE ERROR", "LOCALSTATE/WAD IS NOT AVAILABLE");
        return nullptr;
    }
    std::vector<WadEntry> wads = FindWads();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) < 0)
    {
        Xbox_BTrace("launcher return nullptr: SDL initialization failure");
        Xbox_LogError("initialize SDL launcher", SDL_GetError());
        Xbox_ShowErrorScreen("SDL ERROR", "SDL VIDEO INITIALIZATION FAILED");
        return nullptr;
    }
    Xbox_Log("SDL initialization succeeded");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_GameController *controller = nullptr;
    SDL_Window *window = SDL_CreateWindow(
        "Chocolate Doom Xbox Edition", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
        1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *renderer = window == nullptr ? nullptr
        : SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr && window != nullptr)
    {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }

    if (window == nullptr || renderer == nullptr)
    {
        Xbox_LogError("create launcher window/renderer", SDL_GetError());
        Xbox_ShowErrorScreen("VIDEO ERROR", "LAUNCHER VIDEO INITIALIZATION FAILED");
        if (controller != nullptr)
        {
            CloseLauncherController(controller, "video-initialization-failed");
        }
        if (renderer != nullptr)
        {
            Xbox_BTrace("launcher SDL_DestroyRenderer: video initialization failure");
            SDL_DestroyRenderer(renderer);
        }
        if (window != nullptr)
        {
            Xbox_BTrace("launcher SDL_DestroyWindow: video initialization failure");
            SDL_DestroyWindow(window);
        }
        Xbox_BTrace("launcher SDL_Quit: video initialization failure");
        SDL_Quit();
        Xbox_BTrace("launcher return nullptr: video initialization failure");
        return nullptr;
    }
    Xbox_Log("SDL window created: id=%u flags=0x%08x backgrounded=%d",
             SDL_GetWindowID(window), SDL_GetWindowFlags(window),
             Xbox_LogIsBackgrounded());
    Xbox_Log("renderer initialization succeeded; fullscreen desktop requested");

    controller = OpenLauncherController(window);

    int selected = 0;
    bool running = true;
    bool accepted = false;
    Uint32 nextHeartbeat = 0;
    Uint32 nextControllerScan = 0;
    Uint32 nextControllerHealth = 0;
    bool controllerOpenAttempted = false;
    bool controllerDeviceAdded = true;
    bool resumeRecoveryPending = false;
    while (running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
#ifdef XBOX_UWP
            LauncherLogSDLInputEvent(event);
#endif
            Xbox_Log("SDL event received: type=%u state=launcher", event.type);
            if (event.type == SDL_WINDOWEVENT)
            {
                Xbox_Log("SDL window event: subtype=%u window=%u flags=0x%08x",
                         event.window.event, event.window.windowID,
                         SDL_GetWindowFlags(window));
            }
            else if (event.type == SDL_APP_WILLENTERBACKGROUND ||
                     event.type == SDL_APP_DIDENTERBACKGROUND ||
                     event.type == SDL_APP_WILLENTERFOREGROUND ||
                     event.type == SDL_APP_DIDENTERFOREGROUND)
            {
                Xbox_ControllerLogLifecycle(
                    event.type == SDL_APP_WILLENTERBACKGROUND ? "SDL_APP_WILLENTERBACKGROUND" :
                    event.type == SDL_APP_DIDENTERBACKGROUND ? "SDL_APP_DIDENTERBACKGROUND" :
                    event.type == SDL_APP_WILLENTERFOREGROUND ? "SDL_APP_WILLENTERFOREGROUND" :
                    "SDL_APP_DIDENTERFOREGROUND");
                if (event.type == SDL_APP_DIDENTERFOREGROUND)
                {
                    resumeRecoveryPending = true;
                }
            }
            else if (event.type == SDL_CONTROLLERDEVICEADDED ||
                     event.type == SDL_JOYDEVICEADDED)
            {
                controllerDeviceAdded = true;
                if (controller != nullptr && SDL_GameControllerGetAttached(controller))
                {
                    Xbox_Log("controller lifecycle: duplicate device-added type=%u ignored; existing controller remains valid",
                             event.type);
                }
                else
                {
                    Xbox_Log("controller lifecycle: device added event type=%u; reopen permitted", event.type);
                }
            }
            else if (event.type == SDL_CONTROLLERDEVICEREMOVED ||
                     event.type == SDL_JOYDEVICEREMOVED)
            {
                SDL_JoystickID removed = event.type == SDL_CONTROLLERDEVICEREMOVED
                    ? event.cdevice.which : event.jdevice.which;
                SDL_Joystick *raw = controller != nullptr
                    ? SDL_GameControllerGetJoystick(controller) : nullptr;
                SDL_JoystickID current = raw != nullptr ? SDL_JoystickInstanceID(raw) : -1;
                Xbox_Log("controller lifecycle: device removed event type=%u removed_instance=%d current_instance=%d",
                         event.type, (int) removed, (int) current);
                if (controller != nullptr && (current == removed ||
                                               !SDL_GameControllerGetAttached(controller)))
                {
                    Xbox_Log("launcher controller stale: closing handle before waiting for device-added");
                    CloseLauncherController(controller, "device-removed");
                }
                controllerDeviceAdded = false;
            }
            if (event.type == SDL_CONTROLLERBUTTONDOWN ||
                event.type == SDL_CONTROLLERBUTTONUP)
            {
                char eventDescription[128];
                std::snprintf(eventDescription, sizeof(eventDescription),
                              "%s button %u event %u",
                              LauncherControllerButtonName(event.cbutton.button),
                              event.cbutton.button, event.type);
                Xbox_LogSetControllerEvent(eventDescription);
                Xbox_Log("SDL event type=%u Controller: %s button=%u state=%s launcher",
                         event.type,
                         LauncherControllerButtonName(event.cbutton.button),
                         event.cbutton.button,
                         event.type == SDL_CONTROLLERBUTTONDOWN ? "down" : "up");
            }
            else if (event.type == SDL_CONTROLLERAXISMOTION)
            {
                char eventDescription[128];
                std::snprintf(eventDescription, sizeof(eventDescription),
                              "SDL_CONTROLLERAXISMOTION axis %u value %d event %u",
                              event.caxis.axis, event.caxis.value, event.type);
                Xbox_LogSetControllerEvent(eventDescription);
                Xbox_Log("SDL event type=%u Controller: SDL_CONTROLLERAXISMOTION axis=%u value=%d state=launcher",
                         event.type, event.caxis.axis, event.caxis.value);
            }
            else if (event.type == SDL_JOYAXISMOTION)
            {
                char eventDescription[128];
                std::snprintf(eventDescription, sizeof(eventDescription),
                              "SDL_JOYAXISMOTION axis %u value %d event %u",
                              event.jaxis.axis, event.jaxis.value, event.type);
                Xbox_LogSetControllerEvent(eventDescription);
                Xbox_Log("SDL event type=%u Controller: SDL_JOYAXISMOTION axis=%u value=%d state=launcher",
                         event.type, event.jaxis.axis, event.jaxis.value);
            }

            if (event.type == SDL_QUIT)
            {
                Xbox_BTrace("launcher SDL_QUIT received; assigning running=false");
                running = false;
            }
            else if (event.type == SDL_KEYDOWN)
            {
                switch (event.key.keysym.sym)
                {
                    case SDLK_UP: if (selected > 0) --selected; break;
                    case SDLK_DOWN: if (selected + 1 < static_cast<int>(wads.size())) ++selected; break;
                    case SDLK_RETURN:
                        Xbox_BTrace("launcher keyboard RETURN; assigning running=false");
                        accepted = !wads.empty(); running = false; break;
                    case SDLK_ESCAPE:
                        Xbox_BTrace("launcher keyboard ESCAPE; assigning running=false");
                        running = false; break;
                    default: break;
                }
            }
            else if (event.type == SDL_CONTROLLERBUTTONDOWN)
            {
                switch (event.cbutton.button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        Xbox_Log("Launcher action: Move selection up");
                        if (selected > 0) --selected;
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        Xbox_Log("Launcher action: Move selection down");
                        if (selected + 1 < static_cast<int>(wads.size())) ++selected;
                        break;
                    case SDL_CONTROLLER_BUTTON_A:
                        Xbox_Log("Launcher action: A launch selected WAD");
                        accepted = !wads.empty(); running = false; break;
                    case SDL_CONTROLLER_BUTTON_START:
                        Xbox_Log("Controller: SDL_CONTROLLER_BUTTON_START");
                        Xbox_Log("Launcher action: Start launch selected WAD");
                        accepted = !wads.empty(); running = false; break;
                    case SDL_CONTROLLER_BUTTON_B:
                        Xbox_BTrace("launcher B handler entry; running remains true");
                        /*
                         * B is Back/Cancel, never an application exit.  The
                         * launcher has no parent screen to return to, so keep
                         * it open and leave the current IWAD selection intact.
                         */
                        Xbox_Log("B trace: SDL event received -> launcher Back/Cancel; running remains true");
                        Xbox_Log("Launcher action: B Back/Cancel (root ignored; launcher remains open)");
                        break;
                    default: break;
                }
            }
            else if (controller == nullptr && event.type == SDL_JOYBUTTONDOWN)
            {
                /*
                 * Some WinRT/Xbox SDL backends expose the same controller as
                 * a raw joystick event even after a GameController mapping is
                 * installed.  Handle the canonical Xbox raw button indices
                 * as a compatibility path so A, B, and Start remain usable.
                 */
                char eventDescription[128];
                std::snprintf(eventDescription, sizeof(eventDescription),
                              "SDL_JOYBUTTONDOWN button %u event %u",
                              event.jbutton.button, event.type);
                Xbox_LogSetControllerEvent(eventDescription);
                Xbox_Log("Controller: SDL_JOYBUTTONDOWN button=%u launcher",
                         event.jbutton.button);
                switch (event.jbutton.button)
                {
                    case 0:
                        Xbox_Log("Launcher action: raw A launch selected WAD");
                        Xbox_BTrace("launcher raw A; assigning running=false");
                        accepted = !wads.empty(); running = false; break;
                    case 1:
                        Xbox_BTrace("launcher raw B handler entry; running remains true");
                        Xbox_Log("Launcher action: raw B Back/Cancel (ignored at root)");
                        break;
                    case 7:
                        Xbox_Log("Launcher action: raw Start launch selected WAD");
                        Xbox_BTrace("launcher raw Start; assigning running=false");
                        accepted = !wads.empty(); running = false; break;
                    default:
                        break;
                }
            }
            else if (controller == nullptr && event.type == SDL_JOYHATMOTION)
            {
                char eventDescription[128];
                std::snprintf(eventDescription, sizeof(eventDescription),
                              "SDL_JOYHATMOTION hat %u value 0x%02x event %u",
                              event.jhat.hat, event.jhat.value, event.type);
                Xbox_LogSetControllerEvent(eventDescription);
                Xbox_Log("Controller: SDL_JOYHATMOTION hat=%u value=0x%02x launcher",
                         event.jhat.hat, event.jhat.value);
                if (event.jhat.value & SDL_HAT_UP)
                {
                    Xbox_Log("Launcher action: raw D-pad up / Move selection up");
                    if (selected > 0) --selected;
                }
                if (event.jhat.value & SDL_HAT_DOWN)
                {
                    Xbox_Log("Launcher action: raw D-pad down / Move selection down");
                    if (selected + 1 < static_cast<int>(wads.size())) ++selected;
                }
            }
        }

        if (resumeRecoveryPending)
        {
            if (controller != nullptr)
            {
                SDL_Joystick *raw = SDL_GameControllerGetJoystick(controller);
                int instance = raw != nullptr ? (int) SDL_JoystickInstanceID(raw) : -1;
                int attached = SDL_GameControllerGetAttached(controller);
                Xbox_ControllerSetRuntimeState("launcher", instance, instance, attached);
                if (attached)
                {
                    Xbox_Log("launcher resume recovery: existing controller retained instance=%d attached=1",
                             instance);
                }
                else
                {
                    Xbox_Log("launcher resume recovery: controller detached; closing and waiting for device-added");
                    CloseLauncherController(controller, "resume-detached");
                    controllerDeviceAdded = false;
                }
            }
            else
            {
                Xbox_Log("launcher resume recovery: no existing controller handle; waiting for device-added");
            }
            resumeRecoveryPending = false;
        }

        Uint32 now = SDL_GetTicks();
        if (controller == nullptr && now >= nextControllerScan &&
            (!controllerOpenAttempted || controllerDeviceAdded) &&
            !Xbox_LogIsBackgrounded() &&
            (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
        {
            Xbox_Log("controller rescan after foreground: window_flags=0x%08x",
                     SDL_GetWindowFlags(window));
            controller = OpenLauncherController(window);
            controllerOpenAttempted = true;
            if (controller != nullptr)
            {
                controllerDeviceAdded = false;
            }
            nextControllerScan = now + 1000;
        }

        if (now >= nextControllerHealth)
        {
            SDL_Joystick *raw = controller != nullptr
                ? SDL_GameControllerGetJoystick(controller) : nullptr;
            int attached = controller != nullptr ? SDL_GameControllerGetAttached(controller) : 0;
            if (controller != nullptr)
            {
                SDL_Joystick *stateRaw = SDL_GameControllerGetJoystick(controller);
                int stateInstance = stateRaw != nullptr ? (int) SDL_JoystickInstanceID(stateRaw) : -1;
                Xbox_ControllerSetRuntimeState("launcher", stateInstance, stateInstance, attached);
            }
            Xbox_Log("controller health: state=launcher attached=%d raw=%d buttons=%d axes=%d device_added=%d",
                     attached, raw != nullptr,
                     raw != nullptr ? SDL_JoystickNumButtons(raw) : 0,
                     raw != nullptr ? SDL_JoystickNumAxes(raw) : 0,
                     controllerDeviceAdded);
            if (controller != nullptr && !attached)
            {
                Xbox_Log("launcher controller health detected detached handle; closing and waiting for device-added");
                CloseLauncherController(controller, "health-detached");
                controllerDeviceAdded = false;
            }
            nextControllerHealth = now + 3000;
        }

        if (now >= nextHeartbeat)
        {
            Xbox_Log("SDL event loop heartbeat: state=launcher ticks=%u", now);
            nextHeartbeat = now + 3000;
        }

        int width = 0, height = 0;
        SDL_GetRendererOutputSize(renderer, &width, &height);
        SDL_SetRenderDrawColor(renderer, 8, 12, 22, 255);
        SDL_RenderClear(renderer);

        SDL_Color white = {235, 240, 255, 255};
        SDL_Color blue = {92, 178, 255, 255};
        SDL_Color muted = {145, 160, 185, 255};
        Xbox_DrawText(renderer, "CHOCOLATE DOOM XBOX EDITION", 48, 36, 5, white);
        Xbox_DrawText(renderer, "SELECT AN IWAD FROM LOCALSTATE/WAD", 50, 92, 3, blue);
        Xbox_DrawText(renderer, "VERSION: 1.0.0", 50, 124, 2, muted);
        Xbox_DrawText(renderer, "CONTROLS: A SELECT   B BACK   START LAUNCH", 50, 146, 2, muted);

        if (wads.empty())
        {
            Xbox_DrawText(renderer, "NO WAD FILES FOUND", 64, 190, 5, white);
            Xbox_DrawText(renderer, "COPY DOOM2.WAD OR DOOM.WAD INTO", 64, 250, 3, muted);
            Xbox_DrawText(renderer, "THE APP LOCALSTATE/WAD FOLDER", 64, 278, 3, muted);
            Xbox_DrawText(renderer, "B: CANCEL    START: EXIT", 64, height - 70, 3, blue);
        }
        else
        {
            int y = 184;
            for (int i = 0; i < static_cast<int>(wads.size()) && i < 12; ++i)
            {
                SDL_Color color = i == selected ? blue : white;
                std::string label = (i == selected ? "> " : "  ") + wads[i].label;
                Xbox_DrawText(renderer, label.c_str(), 64, y, 4, color);
                y += 34;
            }
            Xbox_DrawText(renderer, "A: LAUNCH    B: BACK    D-PAD: SELECT", 50, height - 70, 3, muted);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    char *selectedPath = accepted ? CopyPath(wads[selected].path) : nullptr;
    if (selectedPath != nullptr)
    {
        Xbox_Log("selected WAD: %s", selectedPath);
    }
    else
    {
        Xbox_BTrace("launcher exit path: no selected WAD");
        Xbox_Log("launcher closed without selecting a WAD");
        Xbox_LogShutdown("launcher exit");
    }
    if (selectedPath != nullptr)
    {
        Xbox_BTrace("launcher exit path: selected WAD -> gameplay");
        Xbox_LogSetState("gameplay");
        Xbox_Log("launcher exit -> gameplay");
    }
    if (controller != nullptr)
    {
        Xbox_Log("launcher controller released before Doom initialization");
        CloseLauncherController(controller, "launcher-to-gameplay-transfer");
    }
    Xbox_BTrace("launcher SDL_DestroyRenderer");
    SDL_DestroyRenderer(renderer);
    Xbox_BTrace("launcher SDL_DestroyWindow");
    SDL_DestroyWindow(window);
    Xbox_Log("launcher SDL subsystems released before Doom initialization");
    Xbox_BTrace("launcher SDL_Quit");
    SDL_Quit();
    Xbox_BTrace("launcher return selectedPath");
    return selectedPath;
}
