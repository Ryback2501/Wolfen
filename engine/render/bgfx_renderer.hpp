#ifndef WOLFEN_ENGINE_RENDER_BGFX_RENDERER_HPP
#define WOLFEN_ENGINE_RENDER_BGFX_RENDERER_HPP

#include "core/colour.hpp"
#include "core/size.hpp"
#include "platform/window.hpp"
#include "render/graphics_api.hpp"
#include "render/renderer.hpp"

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wolfen::engine::render {

// A renderer built on bgfx, drawing into one window on the calling thread. bgfx is a single
// global system that refuses to start while it is running (bgfx::init returns false), so only one
// BgfxRenderer can exist at a time. Never call start() while one exists: before bgfx refuses,
// start() would already have made the running renderer draw a frame.
class BgfxRenderer final : public Renderer {
    // The passkey: only BgfxRenderer can make a Key, so only start() can call the constructor,
    // while std::make_unique can still call it on start()'s behalf.
    class Key {
        Key() = default;
        friend class BgfxRenderer;
    };

    // bgfx, running from when this is made (right after bgfx::init succeeds) until it is destroyed,
    // which shuts bgfx down. Moving it hands that on: the object moved from no longer shuts bgfx
    // down, so start() can own bgfx before the renderer exists and then give it to the renderer.
    class RunningBgfx {
      public:
        RunningBgfx() = default;
        RunningBgfx(const RunningBgfx&) = delete;
        RunningBgfx& operator=(const RunningBgfx&) = delete;
        RunningBgfx(RunningBgfx&& other) noexcept;
        RunningBgfx& operator=(RunningBgfx&&) = delete;
        ~RunningBgfx();

      private:
        bool isOwner_{true};
    };

  public:
    // Which device a renderer draws on.
    enum class Device : std::uint8_t {
        Best, // the one bgfx picks, usually the graphics card
        Cpu,  // a CPU device (a software rasterizer) and nothing else
    };

    // The graphics APIs bgfx supports on this computer, among the ones Wolfen names. Needs no
    // window and does not start bgfx.
    static std::vector<GraphicsApi> availableGraphicsApis();

    // Starts on the given graphics API and no other one; without one, lets bgfx pick the best one
    // for this computer, falling back to another if it fails. The given one must be one Wolfen
    // names: Other is a programming error, and throws std::invalid_argument. On Device::Cpu, a
    // start on anything but a CPU device counts as failed. Returns the renderer, or why it could
    // not start: the window has no handle, or it started on a graphics card; no reason when bgfx
    // said no.
    [[nodiscard]] static std::expected<std::unique_ptr<BgfxRenderer>, StartFailure>
    start(const platform::Window& window, std::optional<GraphicsApi> graphicsApi, Device device);

    // The name a renderer shows for the graphics API bgfx runs: Wolfen's display name, or
    // bgfxName, bgfx's own name, for a graphics API Wolfen does not name.
    [[nodiscard]] static std::string_view displayNameOf(GraphicsApi graphicsApi,
                                                        std::string_view bgfxName);

    // Only start() can call it (see Key), once bgfx is running. The renderer then owns bgfx, and
    // shuts it down when it is destroyed.
    BgfxRenderer(Key /*key*/, RunningBgfx&& runningBgfx) noexcept;

    [[nodiscard]] std::string_view displayName() const noexcept override;
    [[nodiscard]] bool drawsWithCpu() const noexcept override;
    void resize(Size pixelSize) override;
    void drawFrame(Colour backgroundColour) override;

  private:
    // The first member, so bgfx is shut down after everything else the renderer holds.
    RunningBgfx runningBgfx_;
    std::string displayName_;
    bool drawsWithCpu_{};
};

} // namespace wolfen::engine::render

#endif // WOLFEN_ENGINE_RENDER_BGFX_RENDERER_HPP
