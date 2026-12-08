#ifndef WOLFEN_ENGINE_RENDER_GRAPHICS_API_HPP
#define WOLFEN_ENGINE_RENDER_GRAPHICS_API_HPP

#include <cstdint>
#include <optional>
#include <string_view>

namespace wolfen::engine::render {

// The graphics APIs Wolfen names itself; every other one is Other. A new one goes before Other,
// with a row in the names table (graphics_api.cpp) and in the bgfx table (bgfx_renderer.cpp).
enum class GraphicsApi : std::uint8_t { Vulkan, OpenGL, Metal, Direct3D11, Direct3D12, Other };

// The name shown to people, for example "Direct3D 11". Other has none: it throws
// std::invalid_argument.
[[nodiscard]] std::string_view displayName(GraphicsApi graphicsApi);
// The name typed after --graphics-api, for example "d3d11". Other has none: it throws
// std::invalid_argument.
[[nodiscard]] std::string_view shortName(GraphicsApi graphicsApi);
// The graphics API with this short name, or nullopt when Wolfen names none so.
[[nodiscard]] std::optional<GraphicsApi> graphicsApiNamed(std::string_view name);

} // namespace wolfen::engine::render

#endif // WOLFEN_ENGINE_RENDER_GRAPHICS_API_HPP
