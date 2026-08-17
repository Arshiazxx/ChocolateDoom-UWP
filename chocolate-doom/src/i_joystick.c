//
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//       SDL Joystick code.
//


#include "SDL.h"
#include "SDL_joystick.h"
#include "SDL_gamecontroller.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "doomtype.h"
#include "d_event.h"
#include "i_joystick.h"
#include "i_system.h"

#include "m_config.h"
#include "m_controls.h"
#include "m_fixed.h"
#include "m_misc.h"

#ifdef XBOX_UWP
#include "xbox_logging.h"
#endif

static SDL_GameController *gamepad = NULL;
static SDL_Joystick *joystick = NULL;
#ifdef XBOX_UWP
static int gamepadDeviceAdded = 1;
#endif

void I_InitGamepad(void);

// Configuration variables:

// Standard default.cfg Joystick enable/disable

static int usejoystick =
#ifdef XBOX_UWP
    1;
#else
    0;
#endif

// Use SDL_gamecontroller interface for the selected device
static int use_gamepad =
#ifdef XBOX_UWP
    1;
#else
    0;
#endif

// SDL_GameControllerType of gamepad
static int gamepad_type = 0;

// SDL GUID and index of the joystick to use.
static char *joystick_guid = "";
static int joystick_index = -1;

// Which joystick axis to use for horizontal movement, and whether to
// invert the direction:

static int joystick_x_axis = 0;
static int joystick_x_invert = 0;

// Which joystick axis to use for vertical movement, and whether to
// invert the direction:

static int joystick_y_axis = 1;
static int joystick_y_invert = 0;

// Which joystick axis to use for strafing?

static int joystick_strafe_axis = -1;
static int joystick_strafe_invert = 0;

// Which joystick axis to use for looking?

static int joystick_look_axis = -1;
static int joystick_look_invert = 0;

// Configurable dead zone for each axis, specified as a percentage of the axis
// max value.
static int joystick_x_dead_zone = 33;
static int joystick_y_dead_zone = 33;
static int joystick_strafe_dead_zone = 33;
static int joystick_look_dead_zone = 33;

int use_analog = 0;

int joystick_turn_sensitivity = 10;
int joystick_move_sensitivity = 10;
int joystick_look_sensitivity = 10;

// Virtual to physical button joystick button mapping. By default this
// is a straight mapping.
static int joystick_physical_buttons[NUM_VIRTUAL_BUTTONS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

#ifdef XBOX_UWP
static const char *XboxControllerButtonName(Uint8 button)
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

static void AddXboxFallbackMapping(int index)
{
    const char *name = SDL_JoystickNameForIndex(index);
    Uint16 vendor = SDL_JoystickGetDeviceVendor(index);
    SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(index);
    char guid_string[GUID_STRING_BUF_SIZE];
    char mapping[512];
    int result;

    if (SDL_IsGameController(index) ||
        (vendor != 0x045e && (name == NULL ||
                              strstr(name, "Xbox") == NULL)))
    {
        return;
    }

    SDL_JoystickGetGUIDString(guid, guid_string, sizeof(guid_string));
    snprintf(mapping, sizeof(mapping),
             "%s,Xbox Controller,a:b0,b:b1,x:b2,y:b3,"
             "back:b6,start:b7,leftshoulder:b4,rightshoulder:b5,"
             "leftstick:b8,rightstick:b9,leftx:a0,lefty:a1,"
             "rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5,"
             "platform:Windows",
             guid_string);
    result = SDL_GameControllerAddMapping(mapping);
    Xbox_Log("Xbox fallback mapping: index=%d vendor=0x%04x guid=%s result=%d detail=%s",
             index, vendor, guid_string, result,
             SDL_GetError()[0] != '\0' ? SDL_GetError() : "added or already present");
}
#endif

static void CloseGamepad(const char *reason)
{
    if (gamepad != NULL)
    {
#ifdef XBOX_UWP
        SDL_Joystick *raw = SDL_GameControllerGetJoystick(gamepad);
        int instance = raw != NULL ? (int) SDL_JoystickInstanceID(raw) : -1;
        Xbox_Log("SDL_GameControllerClose owner=gameplay reason=%s instance=%d",
                 reason != NULL ? reason : "unknown", instance);
        Xbox_ControllerRelease("gameplay", instance);
#endif
        SDL_GameControllerClose(gamepad);
        gamepad = NULL;
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
    }
}

void I_ShutdownGamepad(void)
{
    CloseGamepad("engine-shutdown");
}

void I_HandleJoystickDeviceEvent(const SDL_Event *event)
{
#ifdef XBOX_UWP
    if (event == NULL)
    {
        return;
    }

    if (event->type == SDL_APP_WILLENTERBACKGROUND ||
        event->type == SDL_APP_DIDENTERBACKGROUND ||
        event->type == SDL_APP_WILLENTERFOREGROUND ||
        event->type == SDL_APP_DIDENTERFOREGROUND)
    {
        const char *name = event->type == SDL_APP_WILLENTERBACKGROUND
            ? "SDL_APP_WILLENTERBACKGROUND"
            : event->type == SDL_APP_DIDENTERBACKGROUND
                ? "SDL_APP_DIDENTERBACKGROUND"
                : event->type == SDL_APP_WILLENTERFOREGROUND
                    ? "SDL_APP_WILLENTERFOREGROUND"
                    : "SDL_APP_DIDENTERFOREGROUND";
        Xbox_ControllerLogLifecycle(name);
        if (event->type == SDL_APP_DIDENTERFOREGROUND && gamepad != NULL)
        {
            SDL_Joystick *raw = SDL_GameControllerGetJoystick(gamepad);
            int instance = raw != NULL ? (int) SDL_JoystickInstanceID(raw) : -1;
            int attached = SDL_GameControllerGetAttached(gamepad);
            Xbox_ControllerSetRuntimeState("gameplay", instance, instance, attached);
            if (attached)
            {
                Xbox_Log("gameplay resume recovery: existing controller retained instance=%d attached=1",
                         instance);
            }
            else
            {
                Xbox_Log("gameplay resume recovery: controller detached; closing without immediate reopen");
                CloseGamepad("resume-detached");
                gamepadDeviceAdded = 0;
            }
        }
        return;
    }

    if (event->type == SDL_CONTROLLERDEVICEADDED ||
        event->type == SDL_JOYDEVICEADDED)
    {
        gamepadDeviceAdded = 1;
        Xbox_Log("gameplay controller lifecycle: device added type=%u; reopen permitted",
                 event->type);
        if (gamepad == NULL)
        {
            Xbox_Log("gameplay controller lifecycle: reopening only after device-added");
            I_InitGamepad();
        }
    }
    else if (event->type == SDL_CONTROLLERDEVICEREMOVED ||
             event->type == SDL_JOYDEVICEREMOVED)
    {
        SDL_JoystickID removed = event->type == SDL_CONTROLLERDEVICEREMOVED
            ? event->cdevice.which : event->jdevice.which;
        SDL_Joystick *raw = gamepad != NULL ? SDL_GameControllerGetJoystick(gamepad) : NULL;
        SDL_JoystickID current = raw != NULL ? SDL_JoystickInstanceID(raw) : -1;
        Xbox_Log("gameplay controller lifecycle: device removed type=%u removed_instance=%d current_instance=%d",
                 event->type, (int) removed, (int) current);
        if (gamepad != NULL && (current == removed ||
                                !SDL_GameControllerGetAttached(gamepad)))
        {
            Xbox_Log("gameplay controller stale: closing handle before device-added");
            CloseGamepad("device-removed");
        }
        gamepadDeviceAdded = 0;
    }
#else
    (void) event;
#endif
}

static int FindFirstGamepad(void)
{
    int i;
    int gamepadindex = -1;

    for (i = 0; i < SDL_NumJoysticks(); ++i)
    {
        if (SDL_IsGameController(i))
        {
            gamepadindex = i;
            break;
        }
    }

    return gamepadindex;
}

static int FindSpecificGamepad(SDL_JoystickGUID guid)
{
    SDL_JoystickGUID dev_guid;
    int i;
    int gamepadindex = -1;

    for (i = 0; i < SDL_NumJoysticks(); ++i)
    {
        dev_guid = SDL_JoystickGetDeviceGUID(i);
        if (!memcmp(&guid, &dev_guid, sizeof(SDL_JoystickGUID)))
        {
            gamepadindex = i;
            break;
        }
    }

    return gamepadindex;
}

static int DeviceIndexGamepad(void)
{
    SDL_JoystickGUID guid, dev_guid;
    int index = -1;

    if (strcmp(joystick_guid, ""))
    {
        guid = SDL_JoystickGetGUIDFromString(joystick_guid);

        // First, look for the gamepad at the previously-used index.
        if (joystick_index >= 0 && joystick_index < SDL_NumJoysticks())
        {
            dev_guid = SDL_JoystickGetDeviceGUID(joystick_index);
            if (!memcmp(&guid, &dev_guid, sizeof(SDL_JoystickGUID)))
            {
                return joystick_index;
            }
        }

        // Maybe the index has moved?
        index = FindSpecificGamepad(guid);
    }

    // If the previous gamepad isn't present, see if a different one is
    // available.
    if (index < 0)
    {
        index = FindFirstGamepad();
    }

    return index;
}

void I_InitGamepad(void)
{
    SDL_JoystickGUID guid;
    int index;
    int joystick_count;
    int gamecontroller_count = 0;
#ifdef XBOX_UWP
    char guid_string[GUID_STRING_BUF_SIZE];
#endif

    if (!use_gamepad)
    {
#ifdef XBOX_UWP
        Xbox_Log("I_InitGamepad skipped: use_gamepad=0");
#endif
        return;
    }

#ifdef XBOX_UWP
    if (gamepad != NULL)
    {
        SDL_Joystick *raw = SDL_GameControllerGetJoystick(gamepad);
        Xbox_Log("I_InitGamepad skipped: gameplay already owns controller instance=%d",
                 raw != NULL ? (int) SDL_JoystickInstanceID(raw) : -1);
        return;
    }
#endif

#ifdef XBOX_UWP
    if (Xbox_LogIsBackgrounded())
    {
        Xbox_Log("I_InitGamepad deferred: app is backgrounded");
        return;
    }
    Xbox_Log("I_InitGamepad: lifecycle foreground confirmed before controller initialization");

    /*
     * SDL_GameController's Xbox button numbering is stable, while an older
     * default.cfg can contain desktop joystick numbers.  Normalize the
     * Xbox action bindings at the controller boundary so A/B/Start cannot be
     * redirected to quit or another desktop action by stale configuration.
     */
    joybfire = SDL_CONTROLLER_BUTTON_A;
    joybstrafe = SDL_CONTROLLER_BUTTON_X;
    joybuse = SDL_CONTROLLER_BUTTON_B;
    joybspeed = SDL_CONTROLLER_BUTTON_Y;
    joybmenu = SDL_CONTROLLER_BUTTON_START;
    Xbox_Log("Xbox controller actions: A=fire/confirm B=use/back X=strafe Y=run Start=menu");
#endif

    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) < 0)
    {
#ifdef XBOX_UWP
        Xbox_LogError("initialize SDL joystick/gamecontroller", SDL_GetError());
#endif
        return;
    }

    joystick_count = SDL_NumJoysticks();
    for (int i = 0; i < joystick_count; ++i)
    {
#ifdef XBOX_UWP
        AddXboxFallbackMapping(i);
#endif
        if (SDL_IsGameController(i))
        {
            ++gamecontroller_count;
        }
#ifdef XBOX_UWP
        SDL_JoystickGUID device_guid = SDL_JoystickGetDeviceGUID(i);
        SDL_JoystickGetGUIDString(device_guid, guid_string, sizeof(guid_string));
        Xbox_Log("Controller detected: index=%d name=%s guid=%s gamecontroller=%d",
                 i,
                 SDL_JoystickNameForIndex(i) != NULL ? SDL_JoystickNameForIndex(i) : "<unnamed>",
                 guid_string,
                 SDL_IsGameController(i));
#endif
    }
#ifdef XBOX_UWP
    Xbox_Log("Controller inventory: joysticks=%d gamecontrollers=%d",
             joystick_count, gamecontroller_count);
#endif

    index = DeviceIndexGamepad();

    if (index < 0)
    {
#ifdef XBOX_UWP
        Xbox_Log("I_InitGamepad: no gamecontroller selected");
#endif
        printf("I_InitGamepad: No gamepad found.\n");
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
        return;
    }

#ifdef XBOX_UWP
    Xbox_Log("I_InitGamepad: opening controller index=%d", index);
#endif
#ifdef XBOX_UWP
    Xbox_Log("SDL_GameControllerOpen owner=gameplay index=%d", index);
#endif
    gamepad = SDL_GameControllerOpen(index);

    if (gamepad == NULL)
    {
#ifdef XBOX_UWP
        Xbox_LogError("open SDL gamecontroller", SDL_GetError());
#endif
        printf("I_InitGamepad: Failed to open gamepad: %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
        return;
    }

#ifdef XBOX_UWP
    {
        SDL_Joystick *raw = SDL_GameControllerGetJoystick(gamepad);
        Xbox_Log("Controller opened: name=%s instance=%d attached=%d",
                 SDL_GameControllerName(gamepad) != NULL
                     ? SDL_GameControllerName(gamepad) : "<unnamed>",
                 raw != NULL ? (int) SDL_JoystickInstanceID(raw) : -1,
                 SDL_GameControllerGetAttached(gamepad));
        {
            SDL_Joystick *opened_raw = SDL_GameControllerGetJoystick(gamepad);
            int opened_instance = opened_raw != NULL
                ? (int) SDL_JoystickInstanceID(opened_raw) : -1;
            if (!Xbox_ControllerClaim("gameplay", opened_instance))
            {
                CloseGamepad("ownership-denied");
                return;
            }
        }
        gamepadDeviceAdded = 0;
    }
#endif

    joystick_index = index;
    gamepad_type = SDL_GameControllerTypeForIndex(index);

    if (joystick_guid[0] == '\0')
    {
        joystick_guid = malloc(GUID_STRING_BUF_SIZE);
    }
    if (joystick_guid == NULL)
    {
#ifdef XBOX_UWP
        Xbox_LogError("allocate controller GUID", "out of memory");
#endif
        CloseGamepad("guid-allocation-failed");
        return;
    }

    guid = SDL_JoystickGetDeviceGUID(joystick_index);
    SDL_JoystickGetGUIDString(guid, joystick_guid, GUID_STRING_BUF_SIZE);

#ifdef XBOX_UWP
    const char *mapping = SDL_GameControllerMapping(gamepad);
    Xbox_Log("Controller opened: name=%s guid=%s type=%d mapping=%s",
             SDL_GameControllerName(gamepad) != NULL ? SDL_GameControllerName(gamepad) : "<unnamed>",
             joystick_guid,
             gamepad_type,
             mapping != NULL ? mapping : "<missing>");
    if (mapping != NULL)
    {
        SDL_free((void *) mapping);
    }
    SDL_Joystick *gamepad_joystick = SDL_GameControllerGetJoystick(gamepad);
    if (gamepad_joystick != NULL)
    {
        Xbox_Log("Controller raw capabilities: axes=%d buttons=%d hats=%d",
                 SDL_JoystickNumAxes(gamepad_joystick),
                 SDL_JoystickNumButtons(gamepad_joystick),
                 SDL_JoystickNumHats(gamepad_joystick));
    }
#endif

    // GameController events do not fire if Joystick events are disabled.
    int joystick_events = SDL_JoystickEventState(SDL_ENABLE);
    int gamecontroller_events = SDL_GameControllerEventState(SDL_ENABLE);
#ifdef XBOX_UWP
    SDL_PumpEvents();
    {
        SDL_Event queuedEvent;
        int queued = SDL_PeepEvents(&queuedEvent, 1, SDL_PEEKEVENT,
                                    SDL_FIRSTEVENT, SDL_LASTEVENT);
        Xbox_Log("gameplay controller queue probe: joysticks=%d gamecontrollers=%d queued=%d next_type=%u",
                 SDL_NumJoysticks(), gamecontroller_count, queued,
                 queued == 1 ? queuedEvent.type : 0u);
    }
    Xbox_Log("Controller event state: joystick=%d gamecontroller=%d",
             joystick_events, gamecontroller_events);
#endif

    printf("I_InitGamepad: %s\n", SDL_GameControllerName(gamepad));
    I_AtExit(I_ShutdownGamepad, true);
}

static int GetTriggerStateGamepad(SDL_GameControllerAxis trigger)
{
    return (SDL_GameControllerGetAxis(gamepad, trigger) > TRIGGER_THRESHOLD);
}

// Get the state of the given virtual button.

static int ReadButtonStateGamepad(int vbutton)
{
    int physbutton, state;

    // Map from virtual button to physical (SDL) button.
    if (vbutton < NUM_VIRTUAL_BUTTONS)
    {
        physbutton = joystick_physical_buttons[vbutton];
    }
    else
    {
        physbutton = vbutton;
    }

    switch (physbutton)
    {
        case GAMEPAD_BUTTON_TRIGGERLEFT:
            state = GetTriggerStateGamepad(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
            break;

        case GAMEPAD_BUTTON_TRIGGERRIGHT:
            state = GetTriggerStateGamepad(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            break;

        default:
            state = SDL_GameControllerGetButton(gamepad, physbutton);
            break;
    }

    return state;
}

// Get a bitmask of all currently-pressed buttons

static int GetButtonsStateGamepad(void)
{
    int i;
    int result = 0;

    for (i = 0; i < MAX_VIRTUAL_BUTTONS; ++i)
    {
        if (ReadButtonStateGamepad(i))
        {
            result |= 1u << i;
        }
    }

    return result;
}

// Read the state of an axis, inverting if necessary.

static int GetAxisStateGamepad(const int *axis_values, int axis, int invert,
                               int dead_zone)
{
    int result;

    // Axis -1 means disabled.

    if (axis < 0)
    {
        return 0;
    }

    // Dead zone is expressed as percentage of axis max value
    dead_zone = 32768 * dead_zone / 100;

    result = axis_values[axis];

    if (result < dead_zone && result > -dead_zone)
    {
        return 0;
    }

    if (invert)
    {
        result = -result;
    }

    result *= FRACUNIT / 32768; // Want FXP number between -1 and 1

    return result;
}

#define DIRECTION_DEADZONE (50 * 32768 / 100)

static int GetDirectionalInputGamepad(const int *axis_values)
{
    int value;
    int dpad = JOY_DIR_NONE;
    int leftstick = JOY_DIR_NONE;
    int rightstick = JOY_DIR_NONE;

    // Dpad.
    if (SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_DPAD_UP))
    {
        dpad |=  JOY_DIR_UP;
    }

    if (SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_DPAD_DOWN))
    {
        dpad |=  JOY_DIR_DOWN;
    }

    if (SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_DPAD_LEFT))
    {
        dpad |=  JOY_DIR_LEFT;
    }

    if (SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
    {
        dpad |= JOY_DIR_RIGHT;
    }

    // Left stick.
    value = axis_values[SDL_CONTROLLER_AXIS_LEFTY];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            leftstick |= JOY_DIR_DOWN;
        }
        else
        {
            leftstick |= JOY_DIR_UP;
        }
    }

    value = axis_values[SDL_CONTROLLER_AXIS_LEFTX];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            leftstick |= JOY_DIR_RIGHT;
        }
        else
        {
            leftstick |= JOY_DIR_LEFT;
        }
    }

    // Right stick.
    value = axis_values[SDL_CONTROLLER_AXIS_RIGHTX];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            rightstick |= JOY_DIR_RIGHT;
        }
        else
        {
            rightstick |= JOY_DIR_LEFT;
        }
    }

    value = axis_values[SDL_CONTROLLER_AXIS_RIGHTY];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            rightstick |= JOY_DIR_DOWN;
        }
        else
        {
            rightstick |= JOY_DIR_UP;
        }
    }

    return ((dpad << DPAD_SHIFT) | (leftstick << LSTICK_SHIFT) |
            (rightstick << RSTICK_SHIFT));
}

void I_UpdateGamepad(void)
{
    if (gamepad != NULL)
    {
        event_t ev;
        int axis_values[SDL_CONTROLLER_AXIS_MAX];
#ifdef XBOX_UWP
        static int last_b_state = 0;
        static Uint32 last_polled_buttons = 0;
        static Uint32 next_health_log = 0;
        Uint32 now = SDL_GetTicks();
        SDL_Joystick *health_raw = SDL_GameControllerGetJoystick(gamepad);
        int attached = SDL_GameControllerGetAttached(gamepad);
        {
            int health_instance = health_raw != NULL
                ? (int) SDL_JoystickInstanceID(health_raw) : -1;
            Xbox_ControllerSetRuntimeState("gameplay", health_instance,
                                           health_instance, attached);
        }
        if (now >= next_health_log)
        {
            Xbox_Log("controller health: state=gameplay attached=%d raw=%d button_poll=%d axis_poll=%d buttons=%d axes=%d device_added=%d",
                     attached, health_raw != NULL,
                     health_raw != NULL, health_raw != NULL,
                     health_raw != NULL ? SDL_JoystickNumButtons(health_raw) : 0,
                     health_raw != NULL ? SDL_JoystickNumAxes(health_raw) : 0,
                     gamepadDeviceAdded);
            next_health_log = now + 3000;
        }
        if (!attached || health_raw == NULL)
        {
            Xbox_Log("gameplay controller health detected detached handle; closing and waiting for device-added");
            CloseGamepad("health-detached");
            gamepadDeviceAdded = 0;
            return;
        }
#endif

        axis_values[SDL_CONTROLLER_AXIS_LEFTX] =
            SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_LEFTX);

        axis_values[SDL_CONTROLLER_AXIS_LEFTY] =
            SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_LEFTY);

        axis_values[SDL_CONTROLLER_AXIS_RIGHTX] =
            SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_RIGHTX);

        axis_values[SDL_CONTROLLER_AXIS_RIGHTY] =
            SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_RIGHTY);

#ifdef XBOX_UWP
        static int raw_sample_logged = 0;
        if (!raw_sample_logged)
        {
            SDL_Joystick *raw = SDL_GameControllerGetJoystick(gamepad);
            if (raw != NULL)
            {
                Xbox_Log("Controller raw sample: axis0=%d axis1=%d buttonA=%d buttonB=%d",
                         SDL_JoystickGetAxis(raw, 0),
                         SDL_JoystickGetAxis(raw, 1),
                         SDL_JoystickGetButton(raw, SDL_CONTROLLER_BUTTON_A),
                         SDL_JoystickGetButton(raw, SDL_CONTROLLER_BUTTON_B));
            }
            Xbox_Log("Controller mapped sample: leftx=%d lefty=%d rightx=%d righty=%d A=%d B=%d",
                     axis_values[SDL_CONTROLLER_AXIS_LEFTX],
                     axis_values[SDL_CONTROLLER_AXIS_LEFTY],
                     axis_values[SDL_CONTROLLER_AXIS_RIGHTX],
                     axis_values[SDL_CONTROLLER_AXIS_RIGHTY],
                     SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_A),
                     SDL_GameControllerGetButton(gamepad, SDL_CONTROLLER_BUTTON_B));
            raw_sample_logged = 1;
        }
#endif

        ev.type = ev_joystick;
        ev.data1 = GetButtonsStateGamepad();
        ev.data2 = GetAxisStateGamepad(axis_values, joystick_x_axis,
                                       joystick_x_invert, joystick_x_dead_zone);
        ev.data3 = GetAxisStateGamepad(axis_values, joystick_y_axis,
                                       joystick_y_invert, joystick_y_dead_zone);
        ev.data4 = GetAxisStateGamepad(axis_values, joystick_strafe_axis,
                                       joystick_strafe_invert,
                                       joystick_strafe_dead_zone);
        ev.data5 = GetAxisStateGamepad(axis_values, joystick_look_axis,
                                       joystick_look_invert,
                                       joystick_look_dead_zone);
        ev.data6 = GetDirectionalInputGamepad(axis_values);

#ifdef XBOX_UWP
        {
            Uint32 polled_buttons = 0;
            int b_state;
            int button;

            for (button = 0; button < SDL_CONTROLLER_BUTTON_MAX; ++button)
            {
                if (SDL_GameControllerGetButton(gamepad, button))
                {
                    polled_buttons |= 1u << button;
                }
            }

            for (button = 0; button < SDL_CONTROLLER_BUTTON_MAX; ++button)
            {
                Uint32 mask = 1u << button;
                if ((polled_buttons & mask) != (last_polled_buttons & mask))
                {
                    char eventDescription[128];
                    snprintf(eventDescription, sizeof(eventDescription),
                             "SDL_GameController polling %s button %d",
                             XboxControllerButtonName((Uint8) button), button);
                    Xbox_LogSetState("gameplay");
                    Xbox_LogSetControllerEvent(eventDescription);
                    Xbox_Log("Controller polling: %s button=%d state=%s gameplay",
                             XboxControllerButtonName((Uint8) button), button,
                             (polled_buttons & mask) ? "down" : "up");
                }
            }
            last_polled_buttons = polled_buttons;

            b_state = (polled_buttons & (1u << SDL_CONTROLLER_BUTTON_B)) != 0;
            if (b_state != last_b_state)
            {
                if (b_state)
                {
                    Xbox_BTrace("gameplay B joystick polling handler entry: button=1 down");
                }
                Xbox_LogSetControllerEvent("SDL_GameController polling B button 1");
                Xbox_Log("B physical press: SDL_GameControllerGetButton(B) state=%s",
                         b_state ? "down" : "up");
                Xbox_Log("ev_joystick creation: type=ev_joystick data1=0x%08x state=%s",
                         ev.data1, b_state ? "down" : "up");
                Xbox_Log("Doom action mapping: B -> BT_USE; quit/escape path not selected");
                last_b_state = b_state;
            }
        }
#endif

        D_PostEvent(&ev);
    }
}

void I_ShutdownJoystick(void)
{
    if (joystick != NULL)
    {
        SDL_JoystickClose(joystick);
        joystick = NULL;
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    }
}

static boolean IsValidAxis(int axis)
{
    int num_axes;

    if (axis < 0)
    {
        return true;
    }

    if (IS_BUTTON_AXIS(axis))
    {
        return true;
    }

    if (IS_HAT_AXIS(axis))
    {
        return HAT_AXIS_HAT(axis) < SDL_JoystickNumHats(joystick);
    }

    num_axes = SDL_JoystickNumAxes(joystick);

    return axis < num_axes;
}

static int DeviceIndex(void)
{
    SDL_JoystickGUID guid, dev_guid;
    int i;

    guid = SDL_JoystickGetGUIDFromString(joystick_guid);

    // GUID identifies a class of device rather than a specific device.
    // Check if joystick_index has the expected GUID, as this can act
    // as a tie-breaker in case there are multiple identical devices.
    if (joystick_index >= 0 && joystick_index < SDL_NumJoysticks())
    {
        dev_guid = SDL_JoystickGetDeviceGUID(joystick_index);
        if (!memcmp(&guid, &dev_guid, sizeof(SDL_JoystickGUID)))
        {
            return joystick_index;
        }
    }

    // Check all devices to look for one with the expected GUID.
    for (i = 0; i < SDL_NumJoysticks(); ++i)
    {
        dev_guid = SDL_JoystickGetDeviceGUID(i);
        if (!memcmp(&guid, &dev_guid, sizeof(SDL_JoystickGUID)))
        {
            printf("I_InitJoystick: Joystick moved to index %d.\n", i);
            return i;
        }
    }

    // No joystick found with the expected GUID.
    return -1;
}

void I_InitJoystick(void)
{
    int index;

    if (!usejoystick)
    {
#ifdef XBOX_UWP
        Xbox_Log("I_InitJoystick skipped: use_joystick=0");
#endif
        return;
    }

#ifdef XBOX_UWP
    if (Xbox_LogIsBackgrounded())
    {
        Xbox_Log("I_InitJoystick deferred: app is backgrounded");
        return;
    }
    Xbox_Log("I_InitJoystick: lifecycle foreground confirmed before joystick initialization");
#endif

    if (use_gamepad)
    {
#ifdef XBOX_UWP
        Xbox_Log("I_InitJoystick: selecting SDL_GameController path; configured_guid=%s",
                 joystick_guid[0] != '\0' ? joystick_guid : "<any controller>");
#endif
        I_InitGamepad();
        return;
    }

    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) < 0)
    {
        return;
    }

    index = DeviceIndex();

    if (index < 0)
    {
        printf("I_InitJoystick: Couldn't find joystick with GUID \"%s\": "
               "device not found or not connected?\n",
               joystick_guid);
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
        return;
    }

    // Open the joystick

    joystick = SDL_JoystickOpen(index);

    if (joystick == NULL)
    {
        printf("I_InitJoystick: Failed to open joystick #%i: %s\n", index,
               SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
        return;
    }

    if (!IsValidAxis(joystick_x_axis)
     || !IsValidAxis(joystick_y_axis)
     || !IsValidAxis(joystick_strafe_axis)
     || !IsValidAxis(joystick_look_axis))
    {
        printf("I_InitJoystick: Invalid joystick axis for configured joystick "
               "(run joystick setup again)\n");

        SDL_JoystickClose(joystick);
        joystick = NULL;
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    }

    SDL_JoystickEventState(SDL_ENABLE);

    // Initialized okay!

    printf("I_InitJoystick: %s\n", SDL_JoystickName(joystick));

    I_AtExit(I_ShutdownJoystick, true);
}

static boolean IsAxisButton(int physbutton)
{
    if (IS_BUTTON_AXIS(joystick_x_axis))
    {
        if (physbutton == BUTTON_AXIS_NEG(joystick_x_axis)
         || physbutton == BUTTON_AXIS_POS(joystick_x_axis))
        {
            return true;
        }
    }
    if (IS_BUTTON_AXIS(joystick_y_axis))
    {
        if (physbutton == BUTTON_AXIS_NEG(joystick_y_axis)
         || physbutton == BUTTON_AXIS_POS(joystick_y_axis))
        {
            return true;
        }
    }
    if (IS_BUTTON_AXIS(joystick_strafe_axis))
    {
        if (physbutton == BUTTON_AXIS_NEG(joystick_strafe_axis)
         || physbutton == BUTTON_AXIS_POS(joystick_strafe_axis))
        {
            return true;
        }
    }
    if (IS_BUTTON_AXIS(joystick_look_axis))
    {
        if (physbutton == BUTTON_AXIS_NEG(joystick_look_axis)
         || physbutton == BUTTON_AXIS_POS(joystick_look_axis))
        {
            return true;
        }
    }

    return false;
}

// Get the state of the given virtual button.

static int ReadButtonState(int vbutton)
{
    int physbutton;

    // Map from virtual button to physical (SDL) button.
    if (vbutton < NUM_VIRTUAL_BUTTONS)
    {
        physbutton = joystick_physical_buttons[vbutton];
    }
    else
    {
        physbutton = vbutton;
    }

    // Never read axis buttons as buttons.
    if (IsAxisButton(physbutton))
    {
        return 0;
    }

    return SDL_JoystickGetButton(joystick, physbutton);
}

// Get a bitmask of all currently-pressed buttons

static int GetButtonsState(void)
{
    int i;
    int result = 0;

    for (i = 0; i < MAX_VIRTUAL_BUTTONS; ++i)
    {
        if (ReadButtonState(i))
        {
            result |= 1 << i;
        }
    }

    return result;
}

// Read the state of an axis, inverting if necessary.

static int GetAxisState(int axis, int invert, int dead_zone)
{
    int result;

    // Axis -1 means disabled.

    if (axis < 0)
    {
        return 0;
    }

    // Is this a button axis, or a hat axis?
    // If so, we need to handle it specially.

    result = 0;

    if (IS_BUTTON_AXIS(axis))
    {
        if (SDL_JoystickGetButton(joystick, BUTTON_AXIS_NEG(axis)))
        {
            result -= 32767;
        }
        if (SDL_JoystickGetButton(joystick, BUTTON_AXIS_POS(axis)))
        {
            result += 32767;
        }
    }
    else if (IS_HAT_AXIS(axis))
    {
        int direction = HAT_AXIS_DIRECTION(axis);
        int hatval = SDL_JoystickGetHat(joystick, HAT_AXIS_HAT(axis));

        if (direction == HAT_AXIS_HORIZONTAL)
        {
            if ((hatval & SDL_HAT_LEFT) != 0)
            {
                result -= 32767;
            }
            else if ((hatval & SDL_HAT_RIGHT) != 0)
            {
                result += 32767;
            }
        }
        else if (direction == HAT_AXIS_VERTICAL)
        {
            if ((hatval & SDL_HAT_UP) != 0)
            {
                result -= 32767;
            }
            else if ((hatval & SDL_HAT_DOWN) != 0)
            {
                result += 32767;
            }
        }
    }
    else
    {
        result = SDL_JoystickGetAxis(joystick, axis);

        // Dead zone is expressed as percentage of axis max value
        dead_zone = 32768 * dead_zone / 100;

        if (result < dead_zone && result > -dead_zone)
        {
            result = 0;
        }
    }

    if (invert)
    {
        result = -result;
    }

    result *= FRACUNIT / 32768; // Want FXP number between -1 and 1

    return result;
}

static int GetDirectionalInput(int x, int y)
{
    int retval = JOY_DIR_NONE;

    if (x > 0)
    {
        retval |= JOY_DIR_RIGHT;
    }
    else if (x < 0)
    {
        retval |= JOY_DIR_LEFT;
    }

    if (y > 0)
    {
        retval |= JOY_DIR_DOWN;
    }
    else if (y < 0)
    {
        retval |= JOY_DIR_UP;
    }

    return (retval << DPAD_SHIFT);
}

void I_UpdateJoystick(void)
{
    if (use_gamepad)
    {
#ifdef XBOX_UWP
        static unsigned int update_count = 0;
        if (update_count++ == 0)
        {
            Xbox_Log("I_UpdateJoystick: using SDL_GameController polling path");
        }
#endif
        I_UpdateGamepad();
        return;
    }

    if (joystick != NULL)
    {
        event_t ev;

        ev.type = ev_joystick;
        ev.data1 = GetButtonsState();
        ev.data2 = GetAxisState(joystick_x_axis, joystick_x_invert,
                                joystick_x_dead_zone);
        ev.data3 = GetAxisState(joystick_y_axis, joystick_y_invert,
                                joystick_y_dead_zone);
        ev.data4 = GetAxisState(joystick_strafe_axis, joystick_strafe_invert,
                                joystick_strafe_dead_zone);
        ev.data5 = GetAxisState(joystick_look_axis, joystick_look_invert,
                                joystick_look_dead_zone);
        ev.data6 = GetDirectionalInput(ev.data2, ev.data3);
        D_PostEvent(&ev);
    }
}

void I_BindJoystickVariables(void)
{
    int i;

    M_BindIntVariable("use_joystick",          &usejoystick);
    M_BindIntVariable("use_gamepad",           &use_gamepad);
    M_BindIntVariable("gamepad_type",          &gamepad_type);
    M_BindStringVariable("joystick_guid",      &joystick_guid);
    M_BindIntVariable("joystick_index",        &joystick_index);
    M_BindIntVariable("joystick_x_axis",       &joystick_x_axis);
    M_BindIntVariable("joystick_y_axis",       &joystick_y_axis);
    M_BindIntVariable("joystick_strafe_axis",  &joystick_strafe_axis);
    M_BindIntVariable("joystick_x_invert",     &joystick_x_invert);
    M_BindIntVariable("joystick_y_invert",     &joystick_y_invert);
    M_BindIntVariable("joystick_strafe_invert",&joystick_strafe_invert);
    M_BindIntVariable("joystick_look_axis",    &joystick_look_axis);
    M_BindIntVariable("joystick_look_invert",  &joystick_look_invert);
    M_BindIntVariable("joystick_x_dead_zone", &joystick_x_dead_zone);
    M_BindIntVariable("joystick_y_dead_zone", &joystick_y_dead_zone);
    M_BindIntVariable("joystick_strafe_dead_zone", &joystick_strafe_dead_zone);
    M_BindIntVariable("joystick_look_dead_zone", &joystick_look_dead_zone);
    M_BindIntVariable("use_analog", &use_analog);
    M_BindIntVariable("joystick_turn_sensitivity", &joystick_turn_sensitivity);
    M_BindIntVariable("joystick_move_sensitivity", &joystick_move_sensitivity);
    M_BindIntVariable("joystick_look_sensitivity", &joystick_look_sensitivity);

    for (i = 0; i < NUM_VIRTUAL_BUTTONS; ++i)
    {
        char name[32];
        M_snprintf(name, sizeof(name), "joystick_physical_button%i", i);
        M_BindIntVariable(name, &joystick_physical_buttons[i]);
    }
}

