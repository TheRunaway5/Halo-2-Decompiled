#pragma once

#include "halo2/physics_world_runtime.hpp"
#include "halo2/source_runtime_host_physical_memory.hpp"
#include <mutex>
#include <thread>

namespace halo2 {
// DirectSound packet and buffer page services. Source CPU code owns queue
// links, buffer slot allocation, completion, and DMA commands.
class SourceRuntimeSoundPacketPages {
public:
    using Retain=std::function<SourceRuntimeHostPhysicalMemory::RetainedRange(std::uint32_t,std::uint32_t)>;
    SourceRuntimeSoundPacketPages(SourceRuntimeMemory &,Retain);
    ~SourceRuntimeSoundPacketPages();
    SourceRuntimeSoundPacketPages(const SourceRuntimeSoundPacketPages&)=delete;
    SourceRuntimeSoundPacketPages& operator=(const SourceRuntimeSoundPacketPages&)=delete;
    bool dispatch(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,SourcePhysicsWorldRuntimeAbi &);
    void read(std::uint32_t packet,std::uint32_t physical,std::span<std::byte>) const;
    bool quiescent() const noexcept;
private:
    friend class SourceRuntimeSoundDmaResources;
    struct Packet {
        std::uint32_t voice,source,bytes;
        std::optional<SourceRuntimeHostPhysicalMemory::RetainedRange> backing;
    };
    struct BufferMapping {
        std::uint32_t apu,source,bytes,first_slot,translated_pages;
        SourceRuntimeHostPhysicalMemory::RetainedRange backing;
    };
    SourceRuntimeMemory &memory_;
    Retain retain_;
    const std::thread::id thread_=std::this_thread::get_id();
    mutable std::mutex mutex_;
    std::map<std::uint32_t,Packet> pins_;
    std::map<std::uint32_t,BufferMapping> buffer_mappings_;
    std::uint64_t revision_{};
    void require_owner() const;
    void validate_topology(std::uint32_t address,std::size_t bytes) const;
    bool dispatch_buffer_mapping(const SourcePhysicsContactRuntimeCall&,SourcePhysicsWorldRuntimeAbi&);
};
} // namespace halo2
