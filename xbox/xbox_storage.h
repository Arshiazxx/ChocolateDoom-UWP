#ifndef CHOCOLATE_DOOM_XBOX_STORAGE_H
#define CHOCOLATE_DOOM_XBOX_STORAGE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Returned strings are allocated with malloc() and must be released with free(). */
char *Xbox_GetLocalStatePath(void);
char *Xbox_GetRoamingStatePath(void);
char *Xbox_GetWadDirectory(void);
int Xbox_EnsureDataDirectories(void);

#ifdef __cplusplus
}
#endif

#endif
