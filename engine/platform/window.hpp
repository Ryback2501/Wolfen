#ifndef WOLFEN_ENGINE_PLATFORM_WINDOW_HPP
#define WOLFEN_ENGINE_PLATFORM_WINDOW_HPP

#include "core/size.hpp"
#include "platform/screen.hpp"
#include "platform/window_mode.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wolfen::engine::platform {

// A window on the screen. The window is open for as long as the object lives.
class Window {
  public:
    // Where a window opens: as a normal window or covering its screen, and on which screen.
    struct Placement {
        WindowMode windowMode{WindowMode::Windowed};
        // The screen to open on, centred there or covering it: the connected screen with this name
        // and position, or else the first one with this name; no screen (nullopt), or a name no
        // connected screen has, means the primary screen. Where the system places windows itself
        // (Linux under Wayland), a window may open elsewhere, and nothing is reported.
        std::optional<Screen> screen;
    };

    // Everything the game asks for when it opens a window.
    struct Request {
        std::string title;
        Size windowedSize; // for Fullscreen, the size it gets when it first leaves fullscreen
        bool isResizable{true};
        Placement placement;
    };

    // Something that happened to the window since the last poll.
    enum class Event : std::uint8_t {
        CloseRequested, // the window's close button
        EscapePressed,
        Resized,              // the size in pixels changed; read it with pixelSize()
        Hidden,               // minimized or fully covered: nothing drawn would be seen
        Shown,                // visible again after Hidden
        FullscreenKeyPressed, // F11, once per press: holding it down does not repeat it
    };

    // The operating system's handles for a window, which a renderer needs to draw into it. A null
    // window handle means the window has none a renderer could use.
    struct NativeHandles {
        enum class Kind : std::uint8_t { Windows, Cocoa, X11, Wayland };

        Kind kind{};
        void* windowHandle{};      // HWND, NSWindow*, X11 Window id, or wl_surface*
        void* displayConnection{}; // X11 Display* or wl_display*; null elsewhere
        // The video driver the window is on (for example "x11" or "offscreen"), which explains a
        // missing window handle; nullopt when the system gives it no name.
        std::optional<std::string> videoDriver;
    };

    Window() = default;
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;
    virtual ~Window() = default;

    // Everything that happened since the last call, oldest first.
    virtual std::vector<Event> pollEvents() = 0;
    // Like pollEvents(), but first sleeps until something happens (for a hidden window).
    virtual std::vector<Event> waitEvents() = 0;
    [[nodiscard]] virtual Size pixelSize() const = 0;
    virtual void setTitle(std::string_view title) = 0;
    // Goes from a window to fullscreen on the screen that holds the window's centre, or from
    // fullscreen back to a window with the size, position and maximized state it had before. A
    // window that opened in fullscreen goes back to its requested windowed size, centred on its
    // screen.
    virtual void switchFullscreen() = 0;
    // The screen that holds the window's centre (in fullscreen, the screen it covers), or nullopt
    // when the system cannot say which one it is or gives it no name.
    [[nodiscard]] virtual std::optional<Screen> screen() const = 0;
    [[nodiscard]] virtual NativeHandles nativeHandles() const = 0;
};

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_WINDOW_HPP
