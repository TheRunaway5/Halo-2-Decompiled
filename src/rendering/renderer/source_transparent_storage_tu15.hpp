#pragma once

#include "native_tu15_hash_table_alloc_systems.hpp"
#include "native_tu15_transparent_storage_init_systems.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace halo2::transparent_storage_tu15 {

// 1E0F0 constructs one set of three allocations. Shadow admission and scene
// publication must agree on all three, even when only particles are visible.
namespace init=native_transparent_storage_init;
using Addresses=std::array<std::uint32_t,3>;
inline constexpr Addresses cells{
    init::global_primary_buf,init::global_secondary_buf,init::global_hash_table_ptr};
inline constexpr Addresses storage_sizes{
    init::primary_buffer_bytes,init::secondary_buffer_bytes,
    native_hash_table_alloc::table_header_bytes+4u*init::hash_table_buckets+
    init::hash_table_max_count*(init::hash_table_elem_size+native_hash_table_alloc::entry_header_overhead)};

inline Addresses bindings(auto read) {
    return {read(cells[0]),read(cells[1]),read(cells[2])};
}

inline void validate(const SourceRuntimeMemory& memory,const Addresses& storage) {
    if(std::ranges::any_of(storage,[](auto address){return !address;}))
        throw std::invalid_argument("TU1.5 shadow storage is only partially constructed");
    for(unsigned n=0;n<storage.size();++n) {
        memory.validate_mutable_view(storage[n],storage_sizes[n]);
        for(unsigned other=0;other<n;++other)
            if(std::uint64_t(storage[n])<std::uint64_t(storage[other])+storage_sizes[other] &&
               std::uint64_t(storage[other])<std::uint64_t(storage[n])+storage_sizes[n])
                throw std::invalid_argument("TU1.5 shadow storage allocations overlap");
    }
}

// Before checkpoint export neither 1770C0 nor the shadow collector may
// discover a new allocation on its own. A partially initialized tuple is a
// broken binding, even when the particle catalog is empty at startup.
inline void prepare_for_publication(const SourceRuntimeMemory& memory,auto read,auto construct) {
    auto storage=bindings(read);
    if(std::ranges::all_of(storage,[](auto address){return !address;})) {
        // Original AL reports the first allocation only. Reborrow all the
        // pointers after the native constructor before admitting anything.
        if(!(construct(0x1e0f0u)&0xffu))
            throw std::runtime_error("TU1.5 transparent storage constructor failed");
        storage=bindings(read);
    }
    validate(memory,storage);
}

// Plane and hash contents are private even when a command happens to write
// on the same page. Command visibility explicitly transfers its two counters
// and the fields it produced in the primary queue.
inline void partition(const SourceRuntimeMemory& memory,auto read,auto hold,auto bind) {
    const auto storage=bindings(read);
    validate(memory,storage);
    hold(init::global_count_a,8u);
    for(unsigned n=0;n<storage.size();++n) {
        bind(cells[n],4u);
        hold(cells[n],4u);
        hold(storage[n],storage_sizes[n]);
    }
}
} // namespace halo2::transparent_storage_tu15
