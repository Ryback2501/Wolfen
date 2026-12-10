#include "render/device_ids.hpp"

#include <algorithm>
#include <span>

namespace wolfen::engine::render {

bool drawsWithCpu(DeviceIds inUse, std::span<const DeviceIds> listed) noexcept {
    const bool hasCpuDeviceIds =
        inUse.vendorId == softwareRasterizerVendorId ||
        inUse == DeviceIds{.vendorId = microsoftVendorId, .deviceId = warpDeviceId};
    if (hasCpuDeviceIds) {
        return true;
    }
    const bool isListedAsCpu = std::ranges::contains(
        listed, DeviceIds{.vendorId = softwareRasterizerVendorId, .deviceId = inUse.deviceId});
    const bool isListedAsGraphicsCard = std::ranges::contains(listed, inUse);
    return isListedAsCpu && !isListedAsGraphicsCard;
}

} // namespace wolfen::engine::render
