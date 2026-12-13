#pragma once
#include "halo2/render_program.hpp"
#include <functional>
#include <memory>
#include <span>
#include <vulkan/vulkan.h>

namespace halo2 {
struct ResidentDrawUpload {
    VkDescriptorSet resident{};
    std::span<const std::byte> material;
    // Both the material and optional vertex constants are borrowed only
    // until the synchronous upload returns. Descriptors name GPU storage.
    const PackedVertexProgramBank* vertex_bank{};
};
// Native resource ownership only: share the resident authored image/sampler
// descriptors, retaining distinct material and optional vertex UBOs per draw.
// upload must follow the previous frame's fence. No gameplay capacity or
// original visibility/admission policy is imposed by this storage.
using ResidentDescriptorObserver=std::function<void(std::span<const VkWriteDescriptorSet>,std::span<const VkCopyDescriptorSet>)>;
class ResidentDrawStorage {
public:
    // Tracked callers report every external change to a source or returned
    // set, including overrides after upload, and retire this storage before
    // rebuilding the source pool. Other callers always refresh every set.
    enum class DescriptorUpdates { always, tracked };
    ResidentDrawStorage(VkDevice,VkPhysicalDevice,VkDescriptorSetLayout,VkDeviceSize uniform_size,
                        DescriptorUpdates = DescriptorUpdates::always);
    ~ResidentDrawStorage();
    void descriptors_written(std::span<const VkWriteDescriptorSet>) noexcept;
    void descriptors_copied(std::span<const VkCopyDescriptorSet>) noexcept;
    std::span<const VkDescriptorSet> upload(std::span<const ResidentDrawUpload>,const ResidentDescriptorObserver& = {});
    std::size_t allocated_bytes()const noexcept;
    std::size_t cpu_bytes()const noexcept;
    std::size_t requested_bytes()const noexcept;
    std::size_t uploaded_bytes()const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
