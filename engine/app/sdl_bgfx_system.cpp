#include "app/sdl_bgfx_system.hpp"

#include "platform/sdl_window.hpp"
#include "platform/window.hpp"
#include "render/bgfx_renderer.hpp"
#include "render/graphics_api.hpp"
#include "render/renderer.hpp"

#include <expected>
#include <memory>
#include <optional>
#include <vector>

namespace wolfen::engine::app {

std::unique_ptr<platform::Window>
SdlBgfxSystem::openWindow(const platform::Window::Request& request) {
    return std::make_unique<platform::SdlWindow>(request);
}

std::vector<render::GraphicsApi> SdlBgfxSystem::availableGraphicsApis() const {
    return render::BgfxRenderer::availableGraphicsApis();
}

std::expected<std::unique_ptr<render::Renderer>, render::Renderer::StartFailure>
SdlBgfxSystem::startRenderer(platform::Window& window,
                             std::optional<render::GraphicsApi> graphicsApi) {
    return render::BgfxRenderer::start(window, graphicsApi, render::BgfxRenderer::Device::Best);
}

std::expected<std::unique_ptr<render::Renderer>, render::Renderer::StartFailure>
SdlBgfxSystem::startCpuRenderer(platform::Window& window, render::GraphicsApi graphicsApi) {
    return render::BgfxRenderer::start(window, graphicsApi, render::BgfxRenderer::Device::Cpu);
}

} // namespace wolfen::engine::app
