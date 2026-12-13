#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <stdexcept>

namespace halo2::detail {

// Vertex fetch and GPU skinning read these buffers many times per upload.
// Prefer a CPU-visible device heap when available, even if the driver lists
// ordinary system RAM first. Small BAR heaps can fill up during a map load.
template<class Allocate>
VkResult allocate_host_buffer(const VkPhysicalDeviceMemoryProperties& properties,
                              std::uint32_t bits, VkBufferUsageFlags usage, Allocate allocate) {
    constexpr auto required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const bool vertex = (usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) != 0;
    const VkMemoryPropertyFlags preferred = vertex ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT :
        usage == VK_BUFFER_USAGE_TRANSFER_DST_BIT ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0;
    const auto none = properties.memoryTypeCount;
    auto first = none, fallback = none;
    for (std::uint32_t i = 0; i < none; ++i) {
        const auto flags = properties.memoryTypes[i].propertyFlags;
        if (!(bits & (1u << i)) || (flags & required) != required) continue;
        if ((flags & preferred) == preferred) {
            if (first == none) first = i;
        } else if (fallback == none) fallback = i;
    }
    if (first == none) {
        if (fallback == none) throw std::runtime_error("no compatible Vulkan memory type");
        return allocate(fallback);
    }
    const auto result = allocate(first);
    if (vertex && fallback != none &&
        (result == VK_ERROR_OUT_OF_DEVICE_MEMORY || result == VK_ERROR_OUT_OF_HOST_MEMORY))
        return allocate(fallback);
    return result;
}

}
