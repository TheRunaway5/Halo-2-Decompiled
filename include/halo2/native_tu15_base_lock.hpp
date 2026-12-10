#pragma once
#include "halo2/physics_contact_runtime.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace halo2 {
struct NativeTu15PhysicsFrameFp;

namespace native_tu15_base_lock_detail {
inline std::uint32_t word(const SourcePhysicsContactMemory& memory,std::uint32_t address) {
    std::array<std::byte,4> raw{};
    memory.read(address,raw);
    std::uint32_t value{};
    for(unsigned n=0;n<4;++n)value|=std::to_integer<unsigned>(raw[n])<<(n*8u);
    return value;
}

inline std::uint32_t home(std::uint32_t key,std::uint32_t mask) {
    return ((key>>4u)*0x9e3779b1u)&mask;
}

// Actual2E33F0/2E3350 over the current2E11E0 registry. This is an owning
// memory query, never a supplied missing-lock or release result. The bounded
// native admission covers constructed power-of-two tables through65536 slots.
inline std::optional<std::uint32_t> find_slot(const SourcePhysicsContactMemory& memory,
    std::uint32_t registry,std::uint32_t object) {
    const auto mask=word(memory,registry+8u),keys=word(memory,registry);
    if(mask>0xffffu || (mask&(mask+1u)))
        throw std::runtime_error("Native TU1.5 base lock requires a qualified registry extent");
    auto slot=home(object,mask);
    for(std::uint32_t count=0;;++count) {
        const auto key=word(memory,keys+slot*4u);
        if(!key){slot=mask+1u;break;}
        if(key==object)break;
        if(count==mask)
            throw std::runtime_error("Native TU1.5 base lock registry has no terminating slot");
        slot=(slot+1u)&mask;
    }
    // Actual2E3350 rereads the signed limit after the lookup, without loading
    // a value or inventing an allocator result for an absent key.
    if(std::bit_cast<std::int32_t>(slot)<=std::bit_cast<std::int32_t>(word(memory,registry+8u)))
        return slot;
    return std::nullopt;
}

inline void clear_flag(SourcePhysicsContactMemory& memory,std::uint32_t object,
    const SourcePhysicsContactRecordObserver& observer) {
    std::array<std::byte,1> before{};memory.read(object+5u,before);
    const std::array written{before[0]&std::byte{0x7f}};
    memory.write(object+5u,written);
    if(observer)observer({0x2e12c2u,object+5u,{before.begin(),before.end()},
        {written.begin(),written.end()}});
}
} // namespace native_tu15_base_lock_detail

inline bool native_tu15_base_lock_registered(const SourcePhysicsContactMemory& memory,
    std::uint32_t object) {
    using namespace native_tu15_base_lock_detail;
    return find_slot(memory,word(memory,0x48c93cu)+8u,object).has_value();
}

inline void native_tu15_release_unregistered_base_lock(SourcePhysicsContactMemory &memory,
    std::uint32_t object,const SourcePhysicsContactRecordObserver &observer={}) {
    if(native_tu15_base_lock_registered(memory,object))
        throw std::runtime_error("Native TU1.5 registered base lock requires its registry/storage release owner");
    native_tu15_base_lock_detail::clear_flag(memory,object,observer);
}

// Typed 2E12A0 with a null name. Registered keys release their name before
// compacting the registry and clearing the object flag.
void native_tu15_release_base_lock(SourcePhysicsContactMemory& memory,std::uint32_t object,
    NativeTu15PhysicsFrameFp& fp,const SourcePhysicsContactRecordObserver& observer={});
} // namespace halo2
