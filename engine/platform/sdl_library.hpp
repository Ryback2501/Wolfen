#ifndef WOLFEN_ENGINE_PLATFORM_SDL_LIBRARY_HPP
#define WOLFEN_ENGINE_PLATFORM_SDL_LIBRARY_HPP

namespace wolfen::engine::platform {

// SDL as a whole, for as long as the program uses it. Each part of SDL (the video system, for
// example) is started and stopped by the object that needs it; SDL's documentation still asks for
// one last clean-up once nothing uses SDL any more, which this object does when it is destroyed.
// Hold it in an object that outlives every SDL window.
class SdlLibrary {
  public:
    SdlLibrary() = default;
    SdlLibrary(const SdlLibrary&) = delete;
    SdlLibrary& operator=(const SdlLibrary&) = delete;
    SdlLibrary(SdlLibrary&&) = delete;
    SdlLibrary& operator=(SdlLibrary&&) = delete;
    ~SdlLibrary();
};

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_SDL_LIBRARY_HPP
