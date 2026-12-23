#pragma once

#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace halo2 {
class Cache;

// Owned command or completed-view fields. A packet never retains a pointer
// into either native executor. All destinations are checked before the first
// write, including backing-specific permissions on the actual recipient.
class LocalSceneFields {
    struct Field {std::uint32_t address;std::size_t offset,size;};
    std::vector<Field> fields_;
    std::vector<std::byte> storage_;
public:
    void add(std::uint32_t,std::span<const std::byte>);
    void apply(SourceRuntimeMemory&) const;
    std::size_t size() const {return storage_.size();}
    template<class Visit> void visit(Visit process) const {
        for(const auto& field:fields_)
            process(field.address,std::span(storage_).subspan(field.offset,field.size));
    }
};

// One immutable address schema per native activation. Only committed,
// writable command storage present in the admitted checkpoint can be
// published. In particular, a later bitmap allocation cannot nominate a
// region just because the other world happens to use the same address.
class LocalSceneProjection {
public:
    using Range=detail::SourceRuntimeExcludedWrites::Range;
    using RequiredBits=std::map<std::uint32_t,std::uint32_t>;
    // Both activations must independently authenticate the same structural
    // bindings. A local allocation cannot opt in by matching an address.
    static std::unique_ptr<LocalSceneProjection> activate(const Cache&,SourceRuntimeMemory& command,
        const SourceRuntimeMemory& display,const SourceRuntimeMemory::Checkpoint&);
    LocalSceneProjection(SourceRuntimeMemory& command,const SourceRuntimeMemory& display,
        const SourceRuntimeMemory::Checkpoint&,std::vector<Range> private_regions,
        std::vector<Range> bindings={},RequiredBits occupied={});
    LocalSceneProjection(const LocalSceneProjection&)=delete;
    LocalSceneProjection& operator=(const LocalSceneProjection&)=delete;
    ~LocalSceneProjection();
    LocalSceneFields publish(bool verify_all=false);
    void accept(const LocalSceneFields&);
    void require_bindings(bool verify_all=false);
    bool admits_geometry(std::uint32_t header) const;
private:
    // Only a LocalPresentationWorld can pair a display seal with its
    // matching command generation. All other callers audit both banks.
    friend class LocalPresentationWorld;
    void require_bank(const SourceRuntimeMemory&,bool verify_all);
    void apply_validated(const LocalSceneFields&);
    struct Region {
        std::uint32_t address;
        std::vector<std::byte> previous;
        std::uint64_t end() const {return std::uint64_t(address)+previous.size();}
    };
    SourceRuntimeMemory& command_;
    const SourceRuntimeMemory& display_;
    // One observer per bank. Binding checks can run several times between
    // publications. Retain only command pages for the next generation.
    detail::SourceRuntimeDirtyPages command_writes_,display_writes_;
    std::vector<std::uint32_t> pending_command_pages_;
    std::vector<Region> regions_,bindings_;
    std::vector<std::uint32_t> geometry_headers_;
    RequiredBits occupied_;
    std::vector<Range> owners_;
    // A private shader query can still hold a display bank while gameplay
    // updates the command bank. Either topology observer may retire the pair.
    std::atomic<bool> retired_{};
    void topology(std::uint32_t,std::size_t) noexcept;
};
} // namespace halo2
