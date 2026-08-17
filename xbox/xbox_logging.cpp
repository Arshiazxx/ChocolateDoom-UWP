#include "xbox_logging.h"

#include "xbox_storage.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef XBOX_UWP
#include <windows.h>
#endif

static std::string currentState = "startup";
static std::string lastControllerEvent = "none";
static bool appBackgrounded = false;
static std::string controllerOwner = "none";
static int controllerOwnerInstance = -1;
static int controllerJoystickInstance = -1;
static int controllerAttached = 0;
static bool bTraceActive = false;
static unsigned int bTraceSequence = 0;
static bool bCorrelationActive = false;
static unsigned int bCorrelationStart = 0;

extern "C" void Xbox_LogDebug(const char *format, ...)
{
    char message[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);

#ifdef XBOX_UWP
    char line[1120];
    std::snprintf(line, sizeof(line), "[ChocolateDoomXbox][early] %s\n", message);
    OutputDebugStringA(line);
#else
    std::fprintf(stderr, "[ChocolateDoomXbox][early] %s\n", message);
#endif
}

extern "C" void Xbox_Log(const char *format, ...)
{
    char message[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    char line[2112];
    std::snprintf(line, sizeof(line), "[ChocolateDoomXbox] %s\n", message);

#ifdef XBOX_UWP
    OutputDebugStringA(line);
#else
    std::fputs(line, stderr);
#endif

    char *localState = Xbox_GetLocalStatePath();
    if (localState == nullptr)
    {
        return;
    }

    std::string logPath(localState);
    std::free(localState);
    logPath += "/xbox.log";

    FILE *logFile = std::fopen(logPath.c_str(), "ab");
    if (logFile != nullptr)
    {
        std::fputs(line, logFile);
        std::fflush(logFile);
        std::fclose(logFile);
    }
}

extern "C" void Xbox_LogSetState(const char *state)
{
    currentState = state != nullptr ? state : "unknown";
}

extern "C" void Xbox_LogSetControllerEvent(const char *event)
{
    lastControllerEvent = event != nullptr ? event : "none";
}

extern "C" void Xbox_LogShutdown(const char *reason)
{
    Xbox_Log("Application shutdown: Reason=%s State=%s LastControllerEvent=%s",
             reason != nullptr ? reason : "unknown",
             currentState.c_str(), lastControllerEvent.c_str());
}

extern "C" void Xbox_LogSetBackgrounded(int backgrounded)
{
    appBackgrounded = backgrounded != 0;
}

extern "C" int Xbox_LogIsBackgrounded(void)
{
    return appBackgrounded ? 1 : 0;
}

extern "C" int Xbox_ControllerClaim(const char *owner, int instance_id)
{
    const char *requested = owner != nullptr ? owner : "unknown";
    if (controllerOwner != "none")
    {
        Xbox_Log("controller ownership denied: requested_owner=%s current_owner=%s current_instance=%d",
                 requested, controllerOwner.c_str(), controllerOwnerInstance);
        return 0;
    }

    controllerOwner = requested;
    controllerOwnerInstance = instance_id;
    controllerJoystickInstance = instance_id;
    controllerAttached = 1;
    Xbox_Log("controller ownership claimed: owner=%s instance=%d",
             controllerOwner.c_str(), controllerOwnerInstance);
    return 1;
}

extern "C" void Xbox_ControllerRelease(const char *owner, int instance_id)
{
    const char *requested = owner != nullptr ? owner : "unknown";
    Xbox_Log("controller ownership release: owner=%s instance=%d current_owner=%s current_instance=%d",
             requested, instance_id, controllerOwner.c_str(), controllerOwnerInstance);
    if (controllerOwner == requested &&
        (controllerOwnerInstance == instance_id || instance_id < 0))
    {
        controllerOwner = "none";
        controllerOwnerInstance = -1;
        controllerJoystickInstance = -1;
        controllerAttached = 0;
    }
}

extern "C" void Xbox_ControllerSetRuntimeState(const char *owner,
                                                   int controller_instance,
                                                   int joystick_instance,
                                                   int attached)
{
    const char *requested = owner != nullptr ? owner : "unknown";
    controllerOwner = requested;
    controllerOwnerInstance = controller_instance;
    controllerJoystickInstance = joystick_instance;
    controllerAttached = attached != 0;
    Xbox_Log("controller runtime state: owner=%s controller_instance=%d joystick_instance=%d attached=%d",
             controllerOwner.c_str(), controllerOwnerInstance,
             controllerJoystickInstance, controllerAttached);
}

extern "C" void Xbox_ControllerLogLifecycle(const char *event_name)
{
    Xbox_Log("lifecycle controller state: event=%s owner=%s controller_instance=%d joystick_instance=%d attached_before_after=%d",
             event_name != nullptr ? event_name : "unknown",
             controllerOwner.c_str(), controllerOwnerInstance,
             controllerJoystickInstance, controllerAttached);
}

extern "C" void Xbox_BTraceReset(const char *stage)
{
    bTraceActive = true;
    bTraceSequence = 0;
    Xbox_Log("[BTRACE 0] %s", stage != nullptr ? stage : "B trace start");
}

extern "C" void Xbox_BTrace(const char *stage)
{
    if (bTraceActive)
    {
        Xbox_Log("[BTRACE %u] %s", ++bTraceSequence,
                 stage != nullptr ? stage : "unnamed stage");
    }
}

extern "C" void Xbox_StartBEventCorrelation(const char *source,
                                               unsigned int timestamp)
{
    bCorrelationActive = true;
    bCorrelationStart = timestamp;
    Xbox_Log("B correlation: +0ms start source=%s timestamp=%u",
             source != nullptr ? source : "unknown", timestamp);
}

extern "C" void Xbox_LogInputEvent(unsigned int type, const char *name,
                                    unsigned int timestamp,
                                    const char *detail)
{
    Xbox_Log("SDL event before Chocolate Doom: type=%u name=%s timestamp=%u%s%s",
             type, name != nullptr ? name : "unknown", timestamp,
             detail != nullptr && detail[0] != '\0' ? " detail=" : "",
             detail != nullptr && detail[0] != '\0' ? detail : "");

    if (bCorrelationActive)
    {
        unsigned int delta = timestamp - bCorrelationStart;
        if (delta <= 500)
        {
            Xbox_Log("B correlation: +%ums type=%u name=%s%s%s",
                     delta, type, name != nullptr ? name : "unknown",
                     detail != nullptr && detail[0] != '\0' ? " detail=" : "",
                     detail != nullptr && detail[0] != '\0' ? detail : "");
        }
        else
        {
            bCorrelationActive = false;
        }
    }
}

extern "C" void Xbox_LogError(const char *operation, const char *detail)
{
    Xbox_Log("ERROR: %s: %s", operation != nullptr ? operation : "operation",
             detail != nullptr ? detail : "unknown error");
}

extern "C" void Xbox_LogPath(const char *label, const char *path)
{
    Xbox_Log("PATH: %s = %s", label != nullptr ? label : "path",
             path != nullptr ? path : "<unavailable>");
}
