#include "platform/sdl_library.hpp"

#include <SDL3/SDL.h>

namespace wolfen::engine::platform {

SdlLibrary::~SdlLibrary() {
    // Frees what SDL keeps for itself (its settings, its connections to the system). Safe even
    // when no part of SDL was ever started, as with --help.
    SDL_Quit();
}

} // namespace wolfen::engine::platform
