#ifndef WOLFEN_ENGINE_PLATFORM_SDL_WINDOW_HPP
#define WOLFEN_ENGINE_PLATFORM_SDL_WINDOW_HPP

#include "core/size.hpp"
#include "platform/fullscreen_memory.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

struct SDL_Window;

namespace wolfen::engine::platform {

// A window opened with SDL3. It keeps SDL's video system running for as long as it is open.
class SdlWindow final : public Window {
  public:
    // Throws StartupError when SDL cannot start or the window cannot be opened.
    explicit SdlWindow(const Window::Request& request);

    std::vector<Window::Event> pollEvents() override;
    std::vector<Window::Event> waitEvents() override;
    [[nodiscard]] Size pixelSize() const override;
    void setTitle(std::string_view title) override;
    void switchFullscreen() override;
    [[nodiscard]] std::optional<Screen> screen() const override;
    [[nodiscard]] Window::NativeHandles nativeHandles() const override;

  private:
    // SDL's video system, started when this object is built and stopped when it is destroyed. SDL
    // counts the starts and stops, so it keeps running while any window still uses it.
    class VideoSystem {
      public:
        // Throws StartupError when the video system cannot start.
        VideoSystem();
        VideoSystem(const VideoSystem&) = delete;
        VideoSystem& operator=(const VideoSystem&) = delete;
        VideoSystem(VideoSystem&&) = delete;
        VideoSystem& operator=(VideoSystem&&) = delete;
        ~VideoSystem();
    };

    // Closes an SDL window.
    struct SdlWindowDeleter {
        void operator()(SDL_Window* sdlWindow) const;
    };

    // Saves where the window is, then covers the screen that holds its centre.
    void enterFullscreen();
    // Back to a window, where and how big it was before (where the system allows).
    void leaveFullscreen();

    // The first member, so the video system starts before the window opens and stops after it
    // closes.
    VideoSystem videoSystem_;
    std::unique_ptr<SDL_Window, SdlWindowDeleter> sdlWindow_;
    // How the window got to fullscreen, and so where F11 takes it back. A window the system put in
    // fullscreen is put back by SDL itself.
    FullscreenMemory fullscreenMemory_;
};

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_SDL_WINDOW_HPP
