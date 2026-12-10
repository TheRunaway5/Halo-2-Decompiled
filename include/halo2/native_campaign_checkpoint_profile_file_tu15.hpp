#pragma once

#include "halo2/physics_world_runtime.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace halo2 {
class SourceRuntimeMemory;

// The profile selector supplies this exact original directory and its
// corresponding persistent host directory. The file stays in the profile
// after this executor's source handle retires.
class NativeCampaignCheckpointProfileFileTu15 final {
public:
    NativeCampaignCheckpointProfileFileTu15(SourceRuntimeMemory &, std::string source_directory,
        const std::filesystem::path &host_directory);
    ~NativeCampaignCheckpointProfileFileTu15();

    bool try_call(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
        SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver & = {});
    bool quiescent() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace halo2
