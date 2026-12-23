#pragma once
#include <cstdint>

// Test executable link wrappers observe real Vulkan entry points, without
// replacing their results or adding a production renderer callback. These
// probes own no files or devices; the ordinary CTest scratch/process lifecycle
// owns all actual resources. Observation is local to the caller's executor.
struct VulkanLensRetirementCalls {
    std::uint64_t waits{},buffers{},memory{},pipelines{},layouts{},pools{},query_reads{};
    std::uint64_t fence_checks{},fence_ready{};
    std::uint64_t total()const noexcept{return waits+buffers+memory+pipelines+layouts+pools+query_reads+fence_checks;}
};
void begin_vulkan_lens_retirement_observation() noexcept;
VulkanLensRetirementCalls end_vulkan_lens_retirement_observation() noexcept;

#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
// Independent scheduling control for the query GPU test only. During this
// interval status checks see a real unsignaled test fence. Observe pool reads
// and waits on both the inline executor and the joined overlap worker.
struct VulkanLensDeferredCalls {unsigned not_ready{},reads{},waits{};};
void begin_vulkan_lens_deferred_poll() noexcept;
VulkanLensDeferredCalls end_vulkan_lens_deferred_poll() noexcept;
#endif
