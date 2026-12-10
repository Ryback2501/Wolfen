#ifndef WOLFEN_ENGINE_PLATFORM_FULLSCREEN_MEMORY_HPP
#define WOLFEN_ENGINE_PLATFORM_FULLSCREEN_MEMORY_HPP

#include "core/point.hpp"
#include "core/size.hpp"

#include <optional>
#include <variant>

namespace wolfen::engine::platform {

// What a window remembers about going fullscreen, so F11 takes it back out to where it was. It is
// told what happened to the window, and answers the way back; it sends nothing to the system.
class FullscreenMemory {
  public:
    // Where a window was, and how big, before F11 took it to fullscreen.
    struct WindowedPlacement {
        Point position;
        Size size;
        bool isMaximized{};
    };

    // The ways back to a window when F11 leaves fullscreen, one per case of WayBack below.

    // Back to the window's old position and size.
    struct BackToPlace {
        Point position;
        Size size;

        friend bool operator==(const BackToPlace&, const BackToPlace&) = default;
    };
    // Maximized again, as it was.
    struct MaximizeAgain {
        friend bool operator==(const MaximizeAgain&, const MaximizeAgain&) = default;
    };
    // A window that opened in fullscreen: its first windowed size, centred on the same screen.
    struct FirstSizeCentred {
        Size size;

        friend bool operator==(const FirstSizeCentred&, const FirstSizeCentred&) = default;
    };
    // Nothing is remembered: the window keeps the size and place the system gives it.
    struct NothingToRestore {
        friend bool operator==(const NothingToRestore&, const NothingToRestore&) = default;
    };
    using WayBack = std::variant<BackToPlace, MaximizeAgain, FirstSizeCentred, NothingToRestore>;

    // The window opened in fullscreen; this is the size it was asked for as a window.
    void openedInFullscreen(Size firstWindowedSize) noexcept;
    // F11 took the window to fullscreen from this placement.
    void enteredFullscreen(const WindowedPlacement& placement) noexcept;
    // The window left fullscreen, by F11 or by the system (a title bar button, a system shortcut):
    // everything remembered is forgotten, so an old place is never used again.
    void leftFullscreen() noexcept;

    // Where F11 takes the window when it leaves fullscreen now.
    [[nodiscard]] WayBack wayBack() const noexcept;

  private:
    std::optional<Size> firstWindowedSize_;
    std::optional<WindowedPlacement> windowedPlacement_;
};

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_FULLSCREEN_MEMORY_HPP
