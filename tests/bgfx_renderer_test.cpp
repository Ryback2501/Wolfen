#include "core/size.hpp"
#include "fake_graphics.hpp"
#include "render/bgfx_renderer.hpp"
#include "render/graphics_api.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

using wolfen::engine::Size;
using wolfen::engine::render::BgfxRenderer;
using wolfen::engine::render::GraphicsApi;
using wolfen::tests::FakeWindow;
using wolfen::tests::GraphicsRecord;

TEST_CASE("The renderer refuses a window without a native handle, before starting bgfx, and says "
          "so without a video driver when the system names none",
          "[renderer][startup]") {
    // A window on an unexpected video driver hands out no handle; without this check bgfx would
    // quietly start with no window at all.
    GraphicsRecord record;
    const FakeWindow window{record,
                            {.events = {},
                             .pixelSize = Size{.width = 1280, .height = 720},
                             .sizeAfterResize = Size{.width = 1280, .height = 720},
                             .screen = std::nullopt,
                             .videoDriver = std::nullopt}};
    const auto renderer = BgfxRenderer::start(window, std::nullopt, BgfxRenderer::Device::Best);
    REQUIRE_FALSE(renderer.has_value());
    REQUIRE(renderer.error().reason == "the window has no handle a graphics API can draw into");
}

TEST_CASE("A window without a native handle: the reason names the video driver the system chose",
          "[renderer][startup]") {
    GraphicsRecord record;
    const FakeWindow window{record,
                            {.events = {},
                             .pixelSize = Size{.width = 1280, .height = 720},
                             .sizeAfterResize = Size{.width = 1280, .height = 720},
                             .screen = std::nullopt,
                             .videoDriver = "offscreen"}};
    const auto renderer =
        BgfxRenderer::start(window, GraphicsApi::Vulkan, BgfxRenderer::Device::Best);
    REQUIRE_FALSE(renderer.has_value());
    REQUIRE(renderer.error().reason ==
            "the window has no handle a graphics API can draw into (video driver 'offscreen')");
}

TEST_CASE("Outside Windows, Direct3D is never reported as available", "[renderer]") {
    // Only asks bgfx what it supports: no window, no GPU, bgfx is not started.
    const std::vector<GraphicsApi> graphicsApis = BgfxRenderer::availableGraphicsApis();
#ifdef _WIN32
    SUCCEED("Direct3D belongs on Windows");
#else
    REQUIRE_FALSE(std::ranges::contains(graphicsApis, GraphicsApi::Direct3D11));
    REQUIRE_FALSE(std::ranges::contains(graphicsApis, GraphicsApi::Direct3D12));
#endif
}

TEST_CASE("bgfx reports at least one graphics API Wolfen can name", "[renderer]") {
    // Every platform Wolfen builds for has at least Vulkan, OpenGL, Metal or Direct3D compiled in.
    REQUIRE_FALSE(BgfxRenderer::availableGraphicsApis().empty());
}

TEST_CASE(
    "The renderer's title shows Wolfen's name for a graphics API Wolfen names, and bgfx's own "
    "name for any other",
    "[renderer][graphics-api]") {
    REQUIRE(BgfxRenderer::displayNameOf(GraphicsApi::OpenGL, "OpenGL 2.1") == "OpenGL");
    REQUIRE(BgfxRenderer::displayNameOf(GraphicsApi::Direct3D11, "Direct3D 11") == "Direct3D 11");
    REQUIRE(BgfxRenderer::displayNameOf(GraphicsApi::Other, "Noop") == "Noop");
}

TEST_CASE("bgfx's renderer gives its graphics API's name and whether it draws with the CPU without "
          "ever throwing",
          "[renderer]") {
    STATIC_REQUIRE(noexcept(std::declval<const BgfxRenderer&>().displayName()));
    STATIC_REQUIRE(noexcept(std::declval<const BgfxRenderer&>().drawsWithCpu()));
}
