#ifndef WOLFEN_ENGINE_APP_SDL_BGFX_SYSTEM_HPP
#define WOLFEN_ENGINE_APP_SDL_BGFX_SYSTEM_HPP

#include "app/graphics_system.hpp"
#include "platform/sdl_library.hpp"

namespace wolfen::engine::app {

// The real graphics system: windows from SDL3, renderers from bgfx.
class SdlBgfxSystem final : public GraphicsSystem {
  public:
    std::unique_ptr<platform::Window> openWindow(const platform::Window::Request& request) override;
    [[nodiscard]] std::vector<render::GraphicsApi> availableGraphicsApis() const override;
    std::expected<std::unique_ptr<render::Renderer>, render::Renderer::StartFailure>
    startRenderer(platform::Window& window,
                  std::optional<render::GraphicsApi> graphicsApi) override;
    std::expected<std::unique_ptr<render::Renderer>, render::Renderer::StartFailure>
    startCpuRenderer(platform::Window& window, render::GraphicsApi graphicsApi) override;

  private:
    // This system outlives every window and renderer it opens (main() builds it first), and as its
    // first member this is destroyed last, so SDL's last clean-up runs once nothing uses SDL.
    platform::SdlLibrary sdlLibrary_;
};

} // namespace wolfen::engine::app

#endif // WOLFEN_ENGINE_APP_SDL_BGFX_SYSTEM_HPP
