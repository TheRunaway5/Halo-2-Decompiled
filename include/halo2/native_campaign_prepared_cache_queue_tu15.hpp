#pragma once

#include "halo2/physics_world_runtime.hpp"
#include <memory>
#include <span>

namespace halo2 {

class SourceRuntimeMemory;
class SourceRuntimePreparedCacheTagFile;

struct NativeCampaignPreparedCacheFileTu15 {
    SourceRuntimePreparedCacheTagFile *file;
    std::uint32_t handle, slot;
};

// Takes exclusive use of the retired startup queue for the selected prepared
// file. World keeps its bank and file alive until the worker has joined.
class NativeCampaignPreparedCacheQueueTu15 {
public:
    NativeCampaignPreparedCacheQueueTu15(SourceRuntimeMemory &, SourceRuntimePreparedCacheTagFile &,
        std::uint32_t handle, std::uint32_t slot, SourcePhysicsWorldRuntimeAbi &startup,
        SourcePhysicsFactoryFloatingPoint, std::uint32_t active_slot=UINT32_MAX);
    NativeCampaignPreparedCacheQueueTu15(SourceRuntimeMemory &,
        std::span<const NativeCampaignPreparedCacheFileTu15>, std::uint32_t active_slot,
        SourcePhysicsWorldRuntimeAbi &startup, SourcePhysicsFactoryFloatingPoint);
    ~NativeCampaignPreparedCacheQueueTu15();
    NativeCampaignPreparedCacheQueueTu15(const NativeCampaignPreparedCacheQueueTu15 &)=delete;
    NativeCampaignPreparedCacheQueueTu15 &operator=(const NativeCampaignPreparedCacheQueueTu15 &)=delete;

    void submit(SourcePhysicsWorldRuntimeAbi &);
    void wait_for_pass(SourcePhysicsWorldRuntimeAbi &);
    void drain(SourcePhysicsWorldRuntimeAbi &);
    void finish(unsigned expected_requests);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace halo2
