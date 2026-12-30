#pragma once
#include "../../../platforms/tab5/lv_conf.h"

// Use the same software renderer with a real window or SDL's dummy driver.
#undef LV_SDL_INCLUDE_PATH
#define LV_SDL_INCLUDE_PATH <SDL.h>
#undef LV_SDL_ACCELERATED
#define LV_SDL_ACCELERATED 0
#undef LV_SDL_DIRECT_EXIT
#define LV_SDL_DIRECT_EXIT 0
