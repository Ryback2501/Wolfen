#include "render/graphics_api.hpp"

#include "core/first_match.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace wolfen::engine::render {

namespace {

// One graphics API Wolfen names, with its two names.
struct NamesRow {
    GraphicsApi graphicsApi;
    std::string_view displayName;
    std::string_view shortName;
};

// In the order of GraphicsApi, one row for every value before Other; also the order the
// graphics APIs are listed in wherever a list is shown.
constexpr std::array graphicsApiNames{
    NamesRow{.graphicsApi = GraphicsApi::Vulkan, .displayName = "Vulkan", .shortName = "vulkan"},
    NamesRow{.graphicsApi = GraphicsApi::OpenGL, .displayName = "OpenGL", .shortName = "opengl"},
    NamesRow{.graphicsApi = GraphicsApi::Metal, .displayName = "Metal", .shortName = "metal"},
    NamesRow{
        .graphicsApi = GraphicsApi::Direct3D11, .displayName = "Direct3D 11", .shortName = "d3d11"},
    NamesRow{
        .graphicsApi = GraphicsApi::Direct3D12, .displayName = "Direct3D 12", .shortName = "d3d12"},
};

// A GraphicsApi value added before Other without its row (or rows out of order) stops the build.
static_assert(
    [] {
        if (graphicsApiNames.size() != static_cast<std::size_t>(GraphicsApi::Other)) {
            return false;
        }
        for (std::size_t i = 0; i < graphicsApiNames.size(); ++i) {
            if (static_cast<std::size_t>(graphicsApiNames.at(i).graphicsApi) != i) {
                return false;
            }
        }
        return true;
    }(),
    "graphicsApiNames needs one row for every GraphicsApi value before Other, in GraphicsApi's "
    "order (engine/render/graphics_api.cpp)");

// The row of a graphics API Wolfen names. The rows are in GraphicsApi's order, so its value is its
// place in the table.
const NamesRow& namesOf(GraphicsApi graphicsApi) {
    if (graphicsApi == GraphicsApi::Other) {
        throw std::invalid_argument{"GraphicsApi::Other has no name"};
    }
    return graphicsApiNames.at(static_cast<std::size_t>(graphicsApi));
}

} // namespace

std::string_view displayName(GraphicsApi graphicsApi) {
    return namesOf(graphicsApi).displayName;
}

std::string_view shortName(GraphicsApi graphicsApi) {
    return namesOf(graphicsApi).shortName;
}

std::optional<GraphicsApi> graphicsApiNamed(std::string_view name) {
    const NamesRow* row = firstMatch(graphicsApiNames, [name](const NamesRow& candidate) {
        return candidate.shortName == name;
    });
    return row != nullptr ? std::optional{row->graphicsApi} : std::nullopt;
}

} // namespace wolfen::engine::render
