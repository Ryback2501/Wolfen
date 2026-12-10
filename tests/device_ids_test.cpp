#include "catch_names.hpp"
#include "render/device_ids.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <vector>

using wolfen::engine::render::DeviceIds;
using wolfen::engine::render::drawsWithCpu;

TEST_CASE("WARP (Microsoft's vendor id 0x1414, device 0x008C) draws with the CPU, whatever devices "
          "are listed",
          "[renderer][software]") {
    const DeviceIds warp{.vendorId = 0x1414, .deviceId = 0x008C};
    const std::vector<DeviceIds> listed =
        GENERATE_COPY(std::vector<DeviceIds>{}, std::vector<DeviceIds>{warp});
    CAPTURE(listed);
    REQUIRE(drawsWithCpu(warp, listed));
}

TEST_CASE("A device with bgfx's software vendor id 0x0001 draws with the CPU, whatever devices are "
          "listed",
          "[renderer][software]") {
    const DeviceIds softwareDevice{.vendorId = 0x0001, .deviceId = 0x1234};
    const std::vector<DeviceIds> listed =
        GENERATE_COPY(std::vector<DeviceIds>{}, std::vector<DeviceIds>{softwareDevice});
    CAPTURE(listed);
    REQUIRE(drawsWithCpu(softwareDevice, listed));
}

TEST_CASE("A device listed as software with its device id, and with no graphics card listed with "
          "both its ids, draws with the CPU (lavapipe)",
          "[renderer][software]") {
    const DeviceIds lavapipe{.vendorId = 0x0005, .deviceId = 0x0042};
    const std::vector<DeviceIds> listed{DeviceIds{.vendorId = 0x0001, .deviceId = 0x0042},
                                        DeviceIds{.vendorId = 0x10DE, .deviceId = 0x2204}};
    REQUIRE(drawsWithCpu(lavapipe, listed));
}

TEST_CASE("A graphics card also listed with both its ids does not draw with the CPU, even when a "
          "software entry has its device id",
          "[renderer][software]") {
    const DeviceIds graphicsCard{.vendorId = 0x10DE, .deviceId = 0x2204};
    const std::vector<DeviceIds> listed{DeviceIds{.vendorId = 0x0001, .deviceId = 0x2204},
                                        graphicsCard};
    REQUIRE_FALSE(drawsWithCpu(graphicsCard, listed));
}

TEST_CASE("An ordinary device, with no devices listed, does not draw with the CPU",
          "[renderer][software]") {
    const DeviceIds graphicsCard{.vendorId = 0x10DE, .deviceId = 0x2204};
    REQUIRE_FALSE(drawsWithCpu(graphicsCard, std::vector<DeviceIds>{}));
}
