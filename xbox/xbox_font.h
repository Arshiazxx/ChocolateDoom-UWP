#ifndef CHOCOLATE_DOOM_XBOX_FONT_H
#define CHOCOLATE_DOOM_XBOX_FONT_H

#include "SDL.h"

#ifdef __cplusplus
extern "C" {
#endif

void Xbox_DrawText(SDL_Renderer *renderer, const char *text,
                   int x, int y, int scale, SDL_Color color);

#ifdef __cplusplus
}
#endif

#endif
