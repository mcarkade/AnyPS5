#include "SDL_gamecontroller.h"
#include "SDL_filesystem.h"
#include "SDL_keyboard.h"

#include <cstdlib>

SDL_GameControllerButton SDL_GameControllerGetButtonFromString(const char*) { std::abort(); }
char* SDL_GetBasePath() { std::abort(); }
SDL_Scancode SDL_GetScancodeFromName(const char*) { std::abort(); }
void SDL_free(void*) { std::abort(); }
