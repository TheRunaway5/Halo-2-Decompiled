#pragma once

#include "physics/runtime/native_tu15_frame_marker_product.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "rendering/renderer/native_tu15_quaternion_matrix_systems.hpp"

namespace halo2::native_frame_gather {
namespace rotation_logic=native_quaternion_matrix::quaternion_matrix;
// The ordered scalar SSE owner consumes four quaternion words, the TU1.5
// constants and its three private scratch values. Only the original writes
// go through the source window. No private value is read back from it.
struct Rotation {
    using Access=rotation_logic::Access;
    Product product;
    rotation_logic::Registers &result;
    Word stack;
    Word one,two,least;
    std::array<Word,4> quaternion;
    std::array<Word,3> temporary;
    void framing() {}
    Word local(std::int32_t offset) const {return stack+12u+Word(offset);}
    // The shared body issues COMISS to choose the scale. Its flags are
    // dead after the ADD ESP,12 which closes the call.
    void compared(Word,Word) {}
    void finished(const rotation_logic::Registers &r) { result=r; }
    Word load32(Access role,Word address) const {
        switch(role) {
        case Access::component:return quaternion[address/4u];
        case Access::one:return one;
        case Access::two:return two;
        case Access::least:return least;
        case Access::local_load:return temporary[(address-stack)/4u];
        default:std::terminate();
        }
    }
    void store32(Access role,Word address,Word value) {
        if(role==Access::local_store)temporary[(address-stack)/4u]=value;
        product.word(address,value);
    }
};

// Both grants enter the same 1E12A6 child with ECX = authored quaternion,
// EAX = destination. Never move a read across an overlapping CALL or store.
// A refusal leaves all stack, register and instruction state untouched.
template<class Stats>
inline std::size_t marker_rotation(const Owner& owner,SourcePhysicsContactRuntimeAbi& a,Stats *stats) {
    static const bool reference=std::getenv("HALO2_REFERENCE_WEAPON_MARKER_QUATERNION") ||
        std::getenv("HALO2_REFERENCE_QUATERNION_MATRIX") || std::getenv("HALO2_VERIFY_QUATERNION_MATRIX");
    const auto refuse=[stats](auto reason) {
        if(stats)++(stats->*reason);
        return std::size_t{0};
    };
    if(reference || !native_quaternion_matrix::sse::available)return refuse(&Stats::policy);
    const Word sp=a.gp[4], out=a.gp[0];
    if(sp<16u || sp-16u<owner.low || sp>owner.high)return refuse(&Stats::bounds);
    const auto stack=view(owner.bank,sp-16u,16u);
    const auto input=view(owner.bank,a.gp[1],16u);
    const auto output=view(owner.bank,out,36u);
    namespace constants=native_quaternion_matrix::globals;
    const auto one=view(owner.bank,constants::one,4u);
    const auto two=view(owner.bank,constants::two,4u);
    const auto least=view(owner.bank,constants::least,4u);
    if(stack.empty() || output.empty())return refuse(&Stats::bounds);
    const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
    if(overlaps(stack,output) || overlaps(stack,cursor) || overlaps(output,cursor))return refuse(&Stats::aliases);
    for(auto source:{input,one,two,least}) {
        if(source.empty())return refuse(&Stats::bounds);
        if(overlaps(stack,source) || overlaps(output,source) || overlaps(cursor,source))
            return refuse(&Stats::aliases);
    }
    const std::array ranges{Range{out,36u},Range{sp-16u,16u}};
    for(auto range:ranges)if(!owner.unwatched(owner.receipts,range.address,range.bytes))return refuse(&Stats::policy);
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if(!window)return refuse(&Stats::writes);
    rotation_logic::Registers result;
    Rotation frame{{window},result,sp-16u,load(one.data()),load(two.data()),load(least.data()),{},{}};
    std::memcpy(frame.quaternion.data(),input.data(),16u);
    frame.product.word(sp-4u,0x1e12abu);
    const auto host=_mm_getcsr();
    _mm_setcsr(a.floating_point->mxcsr);
    rotation_logic::build(frame,frame,0u,out);
    for(unsigned i=0;i<8u;++i)a.xmm[i]={result.xmm[i],0u,0u,0u};
    a.floating_point->mxcsr=_mm_getcsr();
    _mm_setcsr(host);
    physics_contact_runtime_detail::Flags flags{};
    flags.plus(sp-16u,12u,4);
    a.eflags=(a.eflags&~0x8d5u)|flags.bits();
    owner.cursor=0x144a5cu;
    if(auto *total=metrics())++total->rotations;
    return window.writes();
}

inline bool world_marker_rotation(const Owner& owner,SourcePhysicsContactRuntimeAbi& a) {
    auto *stats=native_frame_marker::rotation_metrics();
    if(gather_reference() || !owner.receipts || !owner.unwatched ||
       std::endian::native!=std::endian::little || owner.cursor!=0x1e129au) {
        if(stats)++stats->policy;
        return false;
    }
    const auto stores=marker_rotation(owner,a,stats);
    if(stores && stats) {
        ++stats->calls;
        stats->inputs+=4u; // one quaternion and three TU1.5 constants
        stats->stores+=stores;
    }
    return stores!=0;
}
} // namespace halo2::native_frame_gather
