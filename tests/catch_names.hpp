#ifndef WOLFEN_TESTS_CATCH_NAMES_HPP
#define WOLFEN_TESTS_CATCH_NAMES_HPP

// A test that includes this header names nothing from it: Catch2 picks the specialisations below
// up by itself. The include check cannot see that use and would ask to remove the include, which
// would bring the numbers back, so every file that includes it keeps it.
// IWYU pragma: always_keep

#include "platform/window.hpp"
#include "render/graphics_api.hpp"

#include <catch2/catch_tostring.hpp>

#include <string>
#include <utility>

// Readable names in Catch2's reports, so a failed check or a captured value prints OpenGL or
// EscapePressed instead of a number. Catch2 looks for them as specialisations of its StringMaker.
namespace Catch {

template <> struct StringMaker<wolfen::engine::render::GraphicsApi> {
    static std::string convert(wolfen::engine::render::GraphicsApi graphicsApi) {
        using wolfen::engine::render::GraphicsApi;
        switch (graphicsApi) {
        case GraphicsApi::Vulkan:
            return "Vulkan";
        case GraphicsApi::OpenGL:
            return "OpenGL";
        case GraphicsApi::Metal:
            return "Metal";
        case GraphicsApi::Direct3D11:
            return "Direct3D11";
        case GraphicsApi::Direct3D12:
            return "Direct3D12";
        case GraphicsApi::Other:
            return "Other";
        }
        // A value outside the enum, which only a broken cast can make: shown as its number.
        return "GraphicsApi " + std::to_string(std::to_underlying(graphicsApi));
    }
};

template <> struct StringMaker<wolfen::engine::platform::Window::Event> {
    static std::string convert(wolfen::engine::platform::Window::Event event) {
        using wolfen::engine::platform::Window;
        switch (event) {
        case Window::Event::CloseRequested:
            return "CloseRequested";
        case Window::Event::EscapePressed:
            return "EscapePressed";
        case Window::Event::Resized:
            return "Resized";
        case Window::Event::Hidden:
            return "Hidden";
        case Window::Event::Shown:
            return "Shown";
        case Window::Event::FullscreenKeyPressed:
            return "FullscreenKeyPressed";
        }
        // A value outside the enum, which only a broken cast can make: shown as its number.
        return "Window::Event " + std::to_string(std::to_underlying(event));
    }
};

} // namespace Catch

#endif // WOLFEN_TESTS_CATCH_NAMES_HPP
