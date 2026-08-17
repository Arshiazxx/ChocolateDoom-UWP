#ifndef CHOCOLATE_DOOM_XBOX_LOGGING_H
#define CHOCOLATE_DOOM_XBOX_LOGGING_H

#ifdef __cplusplus
extern "C" {
#endif

/* Writes to the debugger and appends to LocalState/xbox.log on UWP. */
void Xbox_LogDebug(const char *format, ...);
void Xbox_Log(const char *format, ...);
void Xbox_LogError(const char *operation, const char *detail);
void Xbox_LogPath(const char *label, const char *path);
void Xbox_LogSetState(const char *state);
void Xbox_LogSetControllerEvent(const char *event);
void Xbox_LogShutdown(const char *reason);
void Xbox_LogSetBackgrounded(int backgrounded);
int Xbox_LogIsBackgrounded(void);
int Xbox_ControllerClaim(const char *owner, int instance_id);
void Xbox_ControllerRelease(const char *owner, int instance_id);
void Xbox_ControllerSetRuntimeState(const char *owner, int controller_instance,
                                    int joystick_instance, int attached);
void Xbox_ControllerLogLifecycle(const char *event_name);
void Xbox_BTraceReset(const char *stage);
void Xbox_BTrace(const char *stage);
void Xbox_LogInputEvent(unsigned int type, const char *name,
                        unsigned int timestamp, const char *detail);
void Xbox_StartBEventCorrelation(const char *source, unsigned int timestamp);

#ifdef __cplusplus
}
#endif

#endif
