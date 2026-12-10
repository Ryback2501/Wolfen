#include "platform/sdl_window.hpp"

#include "core/point.hpp"
#include "core/startup_error.hpp"
#include "platform/fullscreen_memory.hpp"
#include "platform/screen.hpp"
#include "platform/screen_list.hpp"
#include "platform/window.hpp"
#include "platform/window_mode.hpp"

#include <SDL3/SDL.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace wolfen::engine::platform {

namespace {

std::string sdlError(std::string_view whatFailed) {
    return std::string{whatFailed} + ": " + SDL_GetError();
}

// The video driver SDL chose (for example "x11"), or nullopt when SDL gives no name.
std::optional<std::string> currentVideoDriver() {
    const char* const videoDriver = SDL_GetCurrentVideoDriver();
    if (videoDriver == nullptr) {
        return std::nullopt;
    }
    return std::string{videoDriver};
}

// The Window::Event an SDL event stands for, or nullopt when it stands for none.
std::optional<Window::Event> windowEventFor(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return Window::Event::CloseRequested;
    case SDL_EVENT_KEY_DOWN:
        // A key held down repeats; only the first press counts.
        if (event.key.repeat) {
            return std::nullopt;
        }
        if (event.key.key == SDLK_ESCAPE) {
            return Window::Event::EscapePressed;
        }
        if (event.key.key == SDLK_F11) {
            return Window::Event::FullscreenKeyPressed;
        }
        return std::nullopt;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        return Window::Event::Resized;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_OCCLUDED:
    case SDL_EVENT_WINDOW_HIDDEN:
        return Window::Event::Hidden;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_MAXIMIZED:
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_SHOWN:
        return Window::Event::Shown;
    default:
        return std::nullopt;
    }
}

// The screen as the system knows it: its name and its top-left corner on the desktop (unknown
// when the system cannot say). nullopt when the system gives it no name, or an empty one, which
// SDL only does when it cannot read the screen at all.
std::optional<Screen> screenOf(SDL_DisplayID display) {
    const char* name = SDL_GetDisplayName(display);
    if (name == nullptr || std::string_view{name}.empty()) {
        return std::nullopt;
    }
    Screen screen{.name = name, .position = std::nullopt};
    if (SDL_Rect bounds{}; SDL_GetDisplayBounds(display, &bounds)) {
        screen.position = Point{.x = bounds.x, .y = bounds.y};
    }
    return screen;
}

// The connected screen that matches the saved one (see ScreenList), or the primary screen when
// there is no saved screen or none matches.
SDL_DisplayID displayFor(const std::optional<Screen>& savedScreen) {
    if (!savedScreen) {
        return SDL_GetPrimaryDisplay();
    }
    int displayCount = 0;
    const std::unique_ptr<SDL_DisplayID, decltype(&SDL_free)> displays{
        SDL_GetDisplays(&displayCount), &SDL_free};
    if (displays == nullptr) {
        return SDL_GetPrimaryDisplay();
    }
    const std::span<const SDL_DisplayID> connectedDisplays{displays.get(),
                                                           static_cast<std::size_t>(displayCount)};
    // The screens the system can name, each next to its display.
    std::vector<SDL_DisplayID> namedDisplays;
    std::vector<Screen> screens;
    for (const SDL_DisplayID display : connectedDisplays) {
        if (std::optional<Screen> screen = screenOf(display)) {
            namedDisplays.push_back(display);
            screens.push_back(std::move(*screen));
        }
    }
    const std::optional<std::size_t> index = ScreenList{std::move(screens)}.indexOf(*savedScreen);
    return index ? namedDisplays[*index] : SDL_GetPrimaryDisplay();
}

// A set of SDL properties, released when this object is destroyed.
class Properties {
  public:
    // Throws StartupError when SDL cannot make one.
    Properties() : id_{SDL_CreateProperties()} {
        if (id_ == 0) {
            throw StartupError{sdlError("could not prepare the window")};
        }
    }
    Properties(const Properties&) = delete;
    Properties& operator=(const Properties&) = delete;
    // Moving leaves the moved-from object empty (0), which SDL_DestroyProperties ignores.
    Properties(Properties&& other) noexcept : id_{std::exchange(other.id_, 0)} {}
    Properties& operator=(Properties&&) = delete;
    ~Properties() {
        SDL_DestroyProperties(id_);
    }

    [[nodiscard]] SDL_PropertiesID id() const {
        return id_;
    }

  private:
    SDL_PropertiesID id_;
};

// What SDL needs to open the window the request asks for, on the screen it names.
Properties windowCreationProperties(const Window::Request& request) {
    Properties properties;
    const auto centredPosition = static_cast<std::int64_t>(
        SDL_WINDOWPOS_CENTERED_DISPLAY(displayFor(request.placement.screen)));
    // Setting a property fails only when SDL runs out of memory. The window then opens with SDL's
    // default for it (an untitled or fixed-size window, for example), which the player sees.
    static_cast<void>(SDL_SetStringProperty(properties.id(), SDL_PROP_WINDOW_CREATE_TITLE_STRING,
                                            request.title.c_str()));
    static_cast<void>(SDL_SetNumberProperty(properties.id(), SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER,
                                            request.windowedSize.width));
    static_cast<void>(SDL_SetNumberProperty(properties.id(), SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER,
                                            request.windowedSize.height));
    static_cast<void>(
        SDL_SetNumberProperty(properties.id(), SDL_PROP_WINDOW_CREATE_X_NUMBER, centredPosition));
    static_cast<void>(
        SDL_SetNumberProperty(properties.id(), SDL_PROP_WINDOW_CREATE_Y_NUMBER, centredPosition));
    static_cast<void>(SDL_SetBooleanProperty(
        properties.id(), SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, request.isResizable));
    static_cast<void>(SDL_SetBooleanProperty(
        properties.id(), SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true));
    // Fullscreen covers the screen that holds the window's centre: the chosen one, as the window
    // is centred there. No fullscreen mode is ever set, so it is borderless at the screen's own
    // resolution and the screen's mode never changes.
    static_cast<void>(
        SDL_SetBooleanProperty(properties.id(), SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN,
                               request.placement.windowMode == WindowMode::Fullscreen));
    return properties;
}

// Asks the system to take a window that has just left fullscreen the way back, on the screen it was
// on. The system may refuse or ignore a request (Wayland always ignores a position): the window
// then keeps the size and place the system gave it, which the player sees, and nothing is reported
// or retried.
struct WayBackRequests {
    SDL_Window* sdlWindow{};
    SDL_DisplayID display{};

    void operator()(const FullscreenMemory::BackToPlace& backToPlace) const {
        static_cast<void>(
            SDL_SetWindowSize(sdlWindow, backToPlace.size.width, backToPlace.size.height));
        static_cast<void>(
            SDL_SetWindowPosition(sdlWindow, backToPlace.position.x, backToPlace.position.y));
    }
    void operator()(const FullscreenMemory::MaximizeAgain& /*maximizeAgain*/) const {
        static_cast<void>(SDL_MaximizeWindow(sdlWindow));
    }
    void operator()(const FullscreenMemory::FirstSizeCentred& firstSizeCentred) const {
        const auto centredPosition = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(display));
        static_cast<void>(SDL_SetWindowSize(sdlWindow, firstSizeCentred.size.width,
                                            firstSizeCentred.size.height));
        static_cast<void>(SDL_SetWindowPosition(sdlWindow, centredPosition, centredPosition));
    }
    void operator()(const FullscreenMemory::NothingToRestore& /*nothingToRestore*/) const {}
};

} // namespace

SdlWindow::VideoSystem::VideoSystem() {
#ifdef __linux__
    // Wayland first, X11 as the fallback. On a Wayland desktop the X11 route (through XWayland)
    // crashes bgfx's OpenGL renderer: EGL has to guess the display type and guesses Wayland. SDL
    // reads this when the video system starts, so it is set right before. Setting it fails when
    // the player set SDL_VIDEO_DRIVER themselves, which then wins, or when SDL runs out of memory,
    // and then SDL tries the video drivers in its own order: either way the game still starts.
    static_cast<void>(SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11"));
#endif
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        throw StartupError{sdlError("could not start the video system")};
    }
}

SdlWindow::VideoSystem::~VideoSystem() {
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void SdlWindow::SdlWindowDeleter::operator()(SDL_Window* sdlWindow) const {
    SDL_DestroyWindow(sdlWindow);
}

SdlWindow::SdlWindow(const Window::Request& request)
    : sdlWindow_{SDL_CreateWindowWithProperties(windowCreationProperties(request).id())} {
    if (sdlWindow_ == nullptr) {
        throw StartupError{sdlError("could not open the window")};
    }
    if (request.placement.windowMode == WindowMode::Fullscreen) {
        fullscreenMemory_.openedInFullscreen(request.windowedSize);
    }
}

std::vector<Window::Event> SdlWindow::pollEvents() {
    std::vector<Window::Event> events;
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) {
            fullscreenMemory_.leftFullscreen();
        }
        if (const std::optional<Window::Event> windowEvent = windowEventFor(event)) {
            events.push_back(*windowEvent);
        }
    }
    return events;
}

std::vector<Window::Event> SdlWindow::waitEvents() {
    // Sleeps until there is an event and leaves it in the queue, so pollEvents() takes it with the
    // rest. If waiting fails, the queue is polled as it is.
    static_cast<void>(SDL_WaitEvent(nullptr));
    return pollEvents();
}

Size SdlWindow::pixelSize() const {
    Size size;
    // It fails only for a window that does not exist, and this one exists as long as the object.
    static_cast<void>(SDL_GetWindowSizeInPixels(sdlWindow_.get(), &size.width, &size.height));
    return size;
}

void SdlWindow::setTitle(std::string_view title) {
    // It fails only for a window that does not exist, and this one exists as long as the object.
    static_cast<void>(SDL_SetWindowTitle(sdlWindow_.get(), std::string{title}.c_str()));
}

void SdlWindow::switchFullscreen() {
    if ((SDL_GetWindowFlags(sdlWindow_.get()) & SDL_WINDOW_FULLSCREEN) != 0) {
        leaveFullscreen();
    } else {
        enterFullscreen();
    }
}

void SdlWindow::enterFullscreen() {
    FullscreenMemory::WindowedPlacement placement;
    // Both fail only for a window that does not exist, and this one exists as long as the object.
    static_cast<void>(
        SDL_GetWindowPosition(sdlWindow_.get(), &placement.position.x, &placement.position.y));
    static_cast<void>(
        SDL_GetWindowSize(sdlWindow_.get(), &placement.size.width, &placement.size.height));
    placement.isMaximized = (SDL_GetWindowFlags(sdlWindow_.get()) & SDL_WINDOW_MAXIMIZED) != 0;
    fullscreenMemory_.enteredFullscreen(placement);

    // Borderless, on the screen that holds the window's centre (see windowCreationProperties). If
    // it fails, the window stays as it is, and the player sees that F11 did nothing.
    static_cast<void>(SDL_SetWindowFullscreen(sdlWindow_.get(), true));
    // Some systems switch a moment later; waiting keeps the window's state up to date for the next
    // switch. If the system takes too long, SDL stops waiting; the next switch reads the window's
    // state again anyway.
    static_cast<void>(SDL_SyncWindow(sdlWindow_.get()));
}

void SdlWindow::leaveFullscreen() {
    const SDL_DisplayID display = SDL_GetDisplayForWindow(sdlWindow_.get());
    // If it fails, the window stays fullscreen, and the player sees that F11 did nothing.
    static_cast<void>(SDL_SetWindowFullscreen(sdlWindow_.get(), false));
    // Wait until the window has left fullscreen, so the requests below apply to the window. If the
    // system takes too long, SDL stops waiting, and the requests below are sent anyway.
    static_cast<void>(SDL_SyncWindow(sdlWindow_.get()));

    std::visit(WayBackRequests{.sdlWindow = sdlWindow_.get(), .display = display},
               fullscreenMemory_.wayBack());
    // Waits for the requests above, as when entering fullscreen; a timeout changes nothing.
    static_cast<void>(SDL_SyncWindow(sdlWindow_.get()));
}

std::optional<Screen> SdlWindow::screen() const {
    const SDL_DisplayID display = SDL_GetDisplayForWindow(sdlWindow_.get());
    if (display == 0) {
        return std::nullopt; // the system cannot say which screen holds the window
    }
    return screenOf(display);
}

Window::NativeHandles SdlWindow::nativeHandles() const {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(sdlWindow_.get());
    std::optional<std::string> videoDriver = currentVideoDriver();
#ifdef _WIN32
    return {.kind = Window::NativeHandles::Kind::Windows,
            .windowHandle =
                SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr),
            .displayConnection = nullptr,
            .videoDriver = std::move(videoDriver)};
#elifdef __APPLE__
    return {.kind = Window::NativeHandles::Kind::Cocoa,
            .windowHandle =
                SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr),
            .displayConnection = nullptr,
            .videoDriver = std::move(videoDriver)};
#else
    if (videoDriver == "wayland") {
        return {.kind = Window::NativeHandles::Kind::Wayland,
                .windowHandle = SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr),
                .displayConnection = SDL_GetPointerProperty(
                    properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr),
                .videoDriver = std::move(videoDriver)};
    }
    if (videoDriver != "x11") {
        // An unexpected video driver: no handle a renderer could use.
        return {.videoDriver = std::move(videoDriver)};
    }
    // An X11 window is a number, which the renderer expects in a pointer-sized handle.
    const auto x11Window = static_cast<std::uintptr_t>(
        SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
    return {.kind = Window::NativeHandles::Kind::X11,
            .windowHandle = std::bit_cast<void*>(x11Window),
            .displayConnection =
                SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr),
            .videoDriver = std::move(videoDriver)};
#endif
}

} // namespace wolfen::engine::platform
