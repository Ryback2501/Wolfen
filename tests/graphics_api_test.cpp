#include "catch_names.hpp"
#include "render/graphics_api.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <optional>
#include <stdexcept>
#include <string_view>

using wolfen::engine::render::displayName;
using wolfen::engine::render::GraphicsApi;
using wolfen::engine::render::graphicsApiNamed;
using wolfen::engine::render::shortName;

TEST_CASE("Graphics API display names", "[graphics-api]") {
    const auto [graphicsApi, name] =
        GENERATE(table<GraphicsApi, std::string_view>({{GraphicsApi::Vulkan, "Vulkan"},
                                                       {GraphicsApi::OpenGL, "OpenGL"},
                                                       {GraphicsApi::Metal, "Metal"},
                                                       {GraphicsApi::Direct3D11, "Direct3D 11"},
                                                       {GraphicsApi::Direct3D12, "Direct3D 12"}}));
    CAPTURE(graphicsApi, name);
    REQUIRE(displayName(graphicsApi) == name);
}

TEST_CASE("Graphics API short names, as typed after --graphics-api", "[graphics-api]") {
    REQUIRE(shortName(GraphicsApi::Vulkan) == "vulkan");
    REQUIRE(shortName(GraphicsApi::OpenGL) == "opengl");
    REQUIRE(shortName(GraphicsApi::Metal) == "metal");
    REQUIRE(shortName(GraphicsApi::Direct3D11) == "d3d11");
    REQUIRE(shortName(GraphicsApi::Direct3D12) == "d3d12");
}

TEST_CASE("The graphics API with a short name, and none for a name Wolfen does not know",
          "[graphics-api]") {
    REQUIRE(graphicsApiNamed("vulkan") == GraphicsApi::Vulkan);
    REQUIRE(graphicsApiNamed("opengl") == GraphicsApi::OpenGL);
    REQUIRE(graphicsApiNamed("metal") == GraphicsApi::Metal);
    REQUIRE(graphicsApiNamed("d3d11") == GraphicsApi::Direct3D11);
    REQUIRE(graphicsApiNamed("d3d12") == GraphicsApi::Direct3D12);
    REQUIRE(graphicsApiNamed("foo") == std::nullopt);
    REQUIRE(graphicsApiNamed("Vulkan") == std::nullopt); // the short name only, as typed
    REQUIRE(graphicsApiNamed("") == std::nullopt);
}

TEST_CASE("A graphics API Wolfen does not name has no name: asking for one is rejected",
          "[graphics-api]") {
    REQUIRE_THROWS_AS(displayName(GraphicsApi::Other), std::invalid_argument);
    REQUIRE_THROWS_AS(shortName(GraphicsApi::Other), std::invalid_argument);
}
