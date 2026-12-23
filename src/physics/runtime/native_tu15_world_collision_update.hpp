#pragma once
#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_world_collision_update {
namespace world = native_world_leaves_detail;
using world::eax;
using world::ecx;
using world::edx;
using world::ebx;
using world::esp;
using world::ebp;
using world::esi;
using world::edi;

inline constexpr std::uint32_t image_offset=0x3ab0u;
inline constexpr world::Function group_sites[]{{0x2e98d0u,0x2e9916u,image_offset,image_offset}};

// 2E98D0. The upper 16 bits hold a nonzero exclusion group. Otherwise the
// low five bits select the row and bit in this world's collision matrix.
// Retain the actual scratch word and result address reads, including aliases.
template<class State>
void filter_groups(world::Port<State>& p) {
    auto& r=p.gp;
    auto& flags=p.flags;
    r[eax]=p.read(0x2e98d0u,r[esp]+8,4);
    p.push(0x2e98d4u,r[esi]);
    r[edx]=r[ecx];
    r[ecx]=p.read(0x2e98d7u,r[esp]+16,4);
    r[esi]=flags.logic(r[eax]^r[ecx],4);
    flags.logic(r[esi]&0xffff0000u,4);
    if(flags.zf) {
        flags.logic(r[eax]&0xffff0000u,4);
        if(!flags.zf) {
            r[eax]=p.read(0x2e98eeu,r[esp]+8,4);
            p.store(0x2e98f2u,r[eax],1,0);
            r[esi]=p.pop(0x2e98f5u);
            p.ret(0x2e98f6u,12);
            p.publish(0x2e98f6u);
            return;
        }
    }
    r[ecx]=flags.logic(r[ecx]&31u,4);
    r[esi]=flags.shift(1u,r[ecx],4);
    r[eax]=flags.logic(r[eax]&31u,4);
    r[ecx]=p.read(0x2e9906u,r[edx]+r[eax]*4u+0x1cu,4);
    r[eax]=p.read(0x2e990au,r[esp]+8,4);
    flags.logic(r[ecx]&r[esi],4);
    r[ecx]=(r[ecx]&0xffffff00u)|std::uint32_t(!flags.zf);
    p.store(0x2e9913u,r[eax],1,r[ecx]&0xffu);
    r[esi]=p.pop(0x2e9915u);
    p.ret(0x2e9916u,12);
    p.publish(0x2e9916u);
}

template<class State,class Reference,class Kernel>
bool update(State& s,std::span<const world::Function> sites,std::span<const std::uint32_t> canonical,
            Reference reference,Kernel kernel) {
    static const bool disabled=[]{
        const char* v=std::getenv("HALO2_REFERENCE_WORLD_COLLISION_UPDATE");
        return v && *v;
    }();
    world::Publication publication;
    if(disabled || s.active_mmx || (s.instruction_cursor && !s.live_instruction_cursor()) ||
       !world::admitted(s,sites,publication))return false;
    // The adapter may have a sparse or replaced instruction table. Check
    // interior branches too before publishing even the first stack write.
    if(!publication.remapped.empty()) {
        const auto* remap=s.services.instruction.template target<PhysicsInstructionRemapTu15>();
        if(!remap || !remap->covers(canonical,image_offset))return false;
    }
    if(world::verify_mode()) {
        static std::atomic<std::uint64_t> calls{};
        world::execute(s,publication,calls,reference,kernel);
    } else {
        world::Port<State> port(s,publication,nullptr);
        try {kernel(port);}
        catch(...) {port.abandon();throw;}
    }
    return true;
}

template<class State,class Reference>
bool groups(State& s,std::span<const std::uint32_t> canonical,Reference reference) {
    return update(s,group_sites,canonical,reference,filter_groups<State>);
}
} // namespace halo2::native_world_collision_update
