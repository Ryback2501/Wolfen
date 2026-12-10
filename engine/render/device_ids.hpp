#ifndef WOLFEN_ENGINE_RENDER_DEVICE_IDS_HPP
#define WOLFEN_ENGINE_RENDER_DEVICE_IDS_HPP

#include <cstdint>
#include <span>

namespace wolfen::engine::render {

// A device's PCI ids, as the rendering library reports them: who made it, and which device it is.
struct DeviceIds {
    std::uint16_t vendorId{};
    std::uint16_t deviceId{};

    friend bool operator==(const DeviceIds&, const DeviceIds&) = default;
};

// The vendor id the rendering library gives a device that draws with the CPU, or one with no
// vendor id.
inline constexpr std::uint16_t softwareRasterizerVendorId = 0x0001;
// Microsoft's vendor id.
inline constexpr std::uint16_t microsoftVendorId = 0x1414;
// Windows' software rasterizer (WARP) as Direct3D lists it: the "Microsoft Basic Render Driver",
// with Microsoft's vendor id.
inline constexpr std::uint16_t warpDeviceId = 0x008C;

// Whether the device in use draws with the CPU, given the devices the rendering library lists.
// - Direct3D: the WARP adapter, or an adapter with no vendor id, which is reported with the
//   software id.
// - Vulkan: the device keeps its own vendor id, but the list marks CPU devices with the software
//   id. The device in use is a CPU one when the list has a software entry with its device id, and
//   no graphics card with both its vendor and device ids.
// WARP that Direct3D 11 falls back to by itself (retrying on a graphics card's adapter) is not
// recognised.
[[nodiscard]] bool drawsWithCpu(DeviceIds inUse, std::span<const DeviceIds> listed) noexcept;

} // namespace wolfen::engine::render

#endif // WOLFEN_ENGINE_RENDER_DEVICE_IDS_HPP
