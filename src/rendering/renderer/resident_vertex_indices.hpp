#pragma once

#include "halo2/cache.hpp"
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace halo2::detail {

// Index the existing expanded resident atlas once at upload. Each original
// first/count still selects the identical ordered triangles. Keep the atlas
// itself available for the non-indexed passes and command observers.
inline std::vector<std::uint32_t> resident_vertex_indices(std::span<const Vertex> vertices) {
    // Respect the portable index limit without requiring fullDrawIndexUint32.
    if(vertices.empty() || vertices.size()>0x1000000u)return {};
    std::vector<std::uint32_t> indices;
    indices.reserve(vertices.size());
    std::unordered_map<std::string_view,std::uint32_t> first;
    first.reserve(vertices.size()/2);
    for(const auto& vertex:vertices) {
        // The entire vertex is significant, including signed zero, UV seams,
        // stipple, lighting and original section/part ownership. A hash hit
        // alone never coalesces two vertices.
        const std::string_view key{reinterpret_cast<const char*>(&vertex),sizeof(vertex)};
        indices.push_back(first.try_emplace(key,std::uint32_t(indices.size())).first->second);
    }
    if(first.size()==vertices.size())return {};
    return indices;
}

}
