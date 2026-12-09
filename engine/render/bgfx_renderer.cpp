#include "render/bgfx_renderer.hpp"

#include "core/colour.hpp"
#include "core/first_match.hpp"
#include "core/size.hpp"
#include "platform/window.hpp"
#include "render/graphics_api.hpp"
#include "render/renderer.hpp"

#include <bgfx/bgfx.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace wolfen::engine::render {

namespace {

constexpr bgfx::ViewId mainView = 0;
constexpr std::uint32_t resetFlags = BGFX_RESET_VSYNC; // one frame per screen refresh

// A graphics API Wolfen names, and bgfx's renderer type for it.
struct BgfxTypeRow {
    GraphicsApi graphicsApi;
    bgfx::RendererType::Enum bgfxType;
};

// In the order of GraphicsApi, one row for every value before Other.
constexpr std::array bgfxTypes{
    BgfxTypeRow{.graphicsApi = GraphicsApi::Vulkan, .bgfxType = bgfx::RendererType::Vulkan},
    BgfxTypeRow{.graphicsApi = GraphicsApi::OpenGL, .bgfxType = bgfx::RendererType::OpenGL},
    BgfxTypeRow{.graphicsApi = GraphicsApi::Metal, .bgfxType = bgfx::RendererType::Metal},
    BgfxTypeRow{.graphicsApi = GraphicsApi::Direct3D11, .bgfxType = bgfx::RendererType::Direct3D11},
    BgfxTypeRow{.graphicsApi = GraphicsApi::Direct3D12, .bgfxType = bgfx::RendererType::Direct3D12},
};

// A GraphicsApi value added before Other without its row (or rows out of order) stops the build.
static_assert(
    [] {
        if (bgfxTypes.size() != static_cast<std::size_t>(GraphicsApi::Other)) {
            return false;
        }
        for (std::size_t i = 0; i < bgfxTypes.size(); ++i) {
            if (static_cast<std::size_t>(bgfxTypes.at(i).graphicsApi) != i) {
                return false;
            }
        }
        return true;
    }(),
    "bgfxTypes needs one row for every GraphicsApi value before Other, in GraphicsApi's order "
    "(engine/render/bgfx_renderer.cpp)");

// The graphics API for a bgfx renderer type; GraphicsApi::Other for a type Wolfen does not name.
GraphicsApi graphicsApiOf(bgfx::RendererType::Enum bgfxType) {
    const BgfxTypeRow* row = firstMatch(bgfxTypes, [bgfxType](const BgfxTypeRow& candidate) {
        return candidate.bgfxType == bgfxType;
    });
    return row != nullptr ? row->graphicsApi : GraphicsApi::Other;
}

// The bgfx renderer type for a graphics API Wolfen names. The rows are in GraphicsApi's order, so
// its value is its place in the table.
bgfx::RendererType::Enum bgfxTypeOf(GraphicsApi graphicsApi) {
    if (graphicsApi == GraphicsApi::Other) {
        throw std::invalid_argument{"GraphicsApi::Other has no bgfx type"};
    }
    return bgfxTypes.at(static_cast<std::size_t>(graphicsApi)).bgfxType;
}

// Whether the graphics API is a version of Direct3D.
bool isDirect3D(GraphicsApi graphicsApi) {
    return graphicsApi == GraphicsApi::Direct3D11 || graphicsApi == GraphicsApi::Direct3D12;
}

// Makes the main view cover the whole window. bgfx works out a view's size only when it is set, so
// this is needed again after every resize.
void fitMainViewToWindow() {
    bgfx::setViewRect(mainView, 0, 0, bgfx::BackbufferRatio::Equal);
}

void setSwapChainSize(bgfx::SwapChain& swapChain, Size pixelSize) {
    swapChain.width = static_cast<std::uint32_t>(pixelSize.width);
    swapChain.height = static_cast<std::uint32_t>(pixelSize.height);
}

// Windows' software rasterizer (WARP) as Direct3D lists it: the "Microsoft Basic Render Driver",
// with Microsoft's vendor id.
constexpr std::uint16_t warpDeviceId = 0x008C;

// Whether the device bgfx runs on has a CPU device's ids: bgfx's software id, or WARP's.
bool hasCpuDeviceIds(const bgfx::Caps& caps) {
    return caps.vendorId == BGFX_PCI_ID_SOFTWARE_RASTERIZER ||
           (caps.vendorId == BGFX_PCI_ID_MICROSOFT && caps.deviceId == warpDeviceId);
}

// Whether bgfx draws on a CPU device.
// - Direct3D: on the WARP adapter, or on an adapter with no vendor id, which bgfx reports with its
//   software id.
// - Vulkan: bgfx keeps the device's own vendor id, but its list of devices marks CPU devices with
//   its software id. The device in use is a CPU one when the list has a software entry with its
//   device id, and no graphics card with both its vendor and device ids.
// WARP that bgfx falls back to by itself (Direct3D 11 retrying on a graphics card's adapter) is
// not recognised.
bool deviceDrawsWithCpu(const bgfx::Caps& caps) {
    if (hasCpuDeviceIds(caps)) {
        return true;
    }
    const std::span<const bgfx::Caps::GPU> devices{caps.gpu};
    const auto listedDevices = devices.first(std::min<std::size_t>(caps.numGPUs, devices.size()));
    const bool isListedAsCpu =
        std::ranges::any_of(listedDevices, [&caps](const bgfx::Caps::GPU& gpu) {
            return gpu.vendorId == BGFX_PCI_ID_SOFTWARE_RASTERIZER && gpu.deviceId == caps.deviceId;
        });
    const bool isListedAsGraphicsCard =
        std::ranges::any_of(listedDevices, [&caps](const bgfx::Caps::GPU& gpu) {
            return gpu.vendorId == caps.vendorId && gpu.deviceId == caps.deviceId;
        });
    return isListedAsCpu && !isListedAsGraphicsCard;
}

// Why a renderer cannot start in a window with no handle, naming the video driver when there is
// one.
std::string noWindowHandleReason(const std::optional<std::string>& videoDriver) {
    std::string reason{"the window has no handle a graphics API can draw into"};
    if (videoDriver) {
        reason += " (video driver '" + *videoDriver + "')";
    }
    return reason;
}

// bgfx's 0xRRGGBBAA form of a colour.
std::uint32_t packedColour(Colour colour) {
    return (std::uint32_t{colour.red} << 24U) | (std::uint32_t{colour.green} << 16U) |
           (std::uint32_t{colour.blue} << 8U) | std::uint32_t{colour.alpha};
}

} // namespace

std::vector<GraphicsApi> BgfxRenderer::availableGraphicsApis() {
    std::array<bgfx::RendererType::Enum, bgfx::RendererType::Count> supportedBgfxTypes{};
    const std::uint8_t supportedBgfxTypeCount = bgfx::getSupportedRenderers(
        static_cast<std::uint8_t>(supportedBgfxTypes.size()), supportedBgfxTypes.data());
    std::vector<GraphicsApi> graphicsApis;
    for (const bgfx::RendererType::Enum bgfxType :
         std::span{supportedBgfxTypes}.first(supportedBgfxTypeCount)) {
        const GraphicsApi graphicsApi = graphicsApiOf(bgfxType);
#ifndef _WIN32
        // bgfx also builds Direct3D outside Windows (for layers such as DXVK) and reports it as
        // supported, although it cannot start on a normal Linux desktop.
        if (isDirect3D(graphicsApi)) {
            continue;
        }
#endif
        if (graphicsApi != GraphicsApi::Other &&
            !std::ranges::contains(graphicsApis, graphicsApi)) {
            graphicsApis.push_back(graphicsApi);
        }
    }
    return graphicsApis;
}

std::expected<std::unique_ptr<BgfxRenderer>, Renderer::StartFailure>
BgfxRenderer::start(const platform::Window& window, std::optional<GraphicsApi> graphicsApi,
                    Device device) {
    const platform::Window::NativeHandles nativeHandles = window.nativeHandles();
    if (nativeHandles.windowHandle == nullptr) {
        // bgfx would quietly start with no window at all, so stop before touching it.
        return std::unexpected{
            StartFailure{.reason = noWindowHandleReason(nativeHandles.videoDriver)}};
    }

    // Calling renderFrame() before init() makes bgfx render on this thread, with no render
    // thread of its own (needed on macOS, where drawing must happen on the main thread).
    bgfx::renderFrame();

    bgfx::Init init;
    // The chosen graphics API and nothing else, or the best one for this computer with fallback.
    init.type = graphicsApi ? bgfxTypeOf(*graphicsApi) : bgfx::RendererType::Count;
    init.fallback = !graphicsApi;
    if (device == Device::Cpu) {
        // Direct3D picks the adapter with these ids: WARP's, as other Microsoft adapters (a virtual
        // machine's or a remote session's display) may come first. bgfx looks only at the first
        // four adapters and WARP is listed last, so a computer with more misses it; this is
        // accepted. Vulkan picks the device bgfx marks with its software id: a device of type CPU.
        if (graphicsApi && isDirect3D(*graphicsApi)) {
            init.vendorId = BGFX_PCI_ID_MICROSOFT;
            init.deviceId = warpDeviceId;
        } else {
            init.vendorId = BGFX_PCI_ID_SOFTWARE_RASTERIZER;
        }
    }
    init.platformData.type = nativeHandles.kind == platform::Window::NativeHandles::Kind::Wayland
                                 ? bgfx::NativeWindowHandleType::Wayland
                                 : bgfx::NativeWindowHandleType::Default;
    init.swapChain.nwh = nativeHandles.windowHandle;
    init.swapChain.ndt = nativeHandles.displayConnection;
    setSwapChainSize(init.swapChain, window.pixelSize());
    init.reset = resetFlags;
    if (!bgfx::init(init)) {
        return std::unexpected{StartFailure{}}; // bgfx gives no reason
    }

    // From here bgfx is running. The RunningBgfx made here exists before the renderer is
    // allocated, so if that allocation fails, it shuts bgfx down; once the renderer exists, the
    // renderer owns bgfx, and shuts it down if anything below fails.
    auto renderer = std::make_unique<BgfxRenderer>(Key{}, RunningBgfx{});
    const bgfx::RendererType::Enum bgfxType = bgfx::getRendererType();
    renderer->displayName_ =
        displayNameOf(graphicsApiOf(bgfxType), bgfx::getRendererName(bgfxType));
    renderer->drawsWithCpu_ = deviceDrawsWithCpu(*bgfx::getCaps());
    if (device == Device::Cpu && !renderer->drawsWithCpu_) {
        // bgfx falls back to a graphics card when it finds no CPU device.
        return std::unexpected{StartFailure{
            .reason =
                "it started on the graphics card, and this computer has no CPU device for it"}};
    }
    fitMainViewToWindow();
    return renderer;
}

std::string_view BgfxRenderer::displayNameOf(GraphicsApi graphicsApi, std::string_view bgfxName) {
    // Qualified: inside BgfxRenderer, the plain name would be its own displayName().
    return graphicsApi == GraphicsApi::Other ? bgfxName : render::displayName(graphicsApi);
}

BgfxRenderer::RunningBgfx::RunningBgfx(RunningBgfx&& other) noexcept
    : isOwner_{std::exchange(other.isOwner_, false)} {}

BgfxRenderer::RunningBgfx::~RunningBgfx() {
    if (isOwner_) {
        bgfx::shutdown();
    }
}

BgfxRenderer::BgfxRenderer(Key /*key*/, RunningBgfx&& runningBgfx) noexcept
    : runningBgfx_{std::move(runningBgfx)} {}

std::string_view BgfxRenderer::displayName() const noexcept {
    return displayName_;
}

bool BgfxRenderer::drawsWithCpu() const noexcept {
    return drawsWithCpu_;
}

void BgfxRenderer::resize(Size pixelSize) {
    bgfx::SwapChain swapChain;
    setSwapChainSize(swapChain, pixelSize);
    bgfx::reset(resetFlags, &swapChain);
    fitMainViewToWindow();
}

void BgfxRenderer::drawFrame(Colour backgroundColour) {
    bgfx::setViewClear(mainView, BGFX_CLEAR_COLOR, packedColour(backgroundColour));
    bgfx::touch(mainView); // the view is drawn (cleared) even with nothing submitted to it
    bgfx::frame();
}

} // namespace wolfen::engine::render
