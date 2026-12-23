#pragma once

#include "gameplay/objects/native_tu15_frame_gather.hpp"
#include "physics/runtime/native_tu15_frame_marker_rotation.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_gather {

struct ResetCounts {
    unsigned long long calls{}, inputs{}, stores{}, declined{};
    ~ResetCounts() {
        std::fprintf(stderr,"Native frame attachment resets: calls=%llu inputs=%llu stores=%llu declined=%llu\n",
                     calls,inputs,stores,declined);
    }
};
inline ResetCounts *reset_metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local ResetCounts total;
    return &total;
}

// 16B6B2..16B6D0 constructs two adjacent matrices from the current marker
// records. The two 144CB0 calls reuse their spill addresses, not their data.
// Keep all four CALL words, both sets of temporaries and the three zeroes
// that precede each position copy. Do not carry a borrow into 16B6D1.
inline bool reset_markers(const Owner &owner,State &s,Word *cursor,AttachmentMarkers pair,
                          MarkerPosition &last,bool admitted) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_ATTACHMENT_RESETS") ||
        std::getenv("HALO2_REFERENCE_MATRIX_INPUTS") || std::getenv("HALO2_REFERENCE_MATRIX_RESET") ||
        std::getenv("HALO2_VERIFY_MATRIX_RESET") || std::getenv("HALO2_REFERENCE_WEAPON_MARKER_QUATERNION") ||
        std::getenv("HALO2_REFERENCE_QUATERNION_MATRIX") || std::getenv("HALO2_VERIFY_QUATERNION_MATRIX") ||
        std::getenv("HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT") ||
        std::getenv("HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT") || std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") || std::getenv("HALO2_INSTRUCTION_CENSUS");
    if(reference || !native_quaternion_matrix::sse::available)return false;
    auto *stats=reset_metrics();
    const auto refuse=[&]{if(stats)++stats->declined;return false;};
    const Word sp=pair.stack;
    if(!admitted || *cursor!=0x16b6afu || sp<20u || (sp&3u) || sp-20u<owner.low ||
       std::uint64_t(sp)+0xb0u>owner.high || pair.frame!=sp+0xa0u)return refuse();

    struct Marker { MarkerPosition position; std::array<Word,4> quaternion; };
    static_assert(sizeof(Marker)==28);
    const Word output=pair.frame-0x94u;
    const std::array ranges{Range{sp-20u,20u},Range{output,2u*transform_size}};
    for(auto r:ranges)if(!owner.unwatched(owner.receipts,r.address,r.bytes))return refuse();
    const auto stack=view(owner.bank,sp-20u,20u);
    const auto matrices=view(owner.bank,output,2u*transform_size);
    const auto pc=std::as_bytes(std::span(cursor,1));
    const auto state=std::as_bytes(std::span(&s,1));
    if(stack.empty() || matrices.empty() || overlaps(stack,matrices) ||
       overlaps(pc,stack) || overlaps(pc,matrices) || overlaps(state,stack) || overlaps(state,matrices))
        return refuse();

    namespace constants=native_quaternion_matrix::globals;
    const auto left=view(owner.bank,std::uint64_t(pair.left)+4u,sizeof(Marker));
    const auto right=view(owner.bank,std::uint64_t(pair.right)+4u,sizeof(Marker));
    const auto one=view(owner.bank,constants::one,4u);
    const auto two=view(owner.bank,constants::two,4u);
    const auto least=view(owner.bank,constants::least,4u);
    for(auto source:{left,right,one,two,least}) {
        if(source.empty() || overlaps(stack,source) || overlaps(matrices,source) ||
           overlaps(pc,source) || overlaps(state,source))return refuse();
    }

    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if(!window)return refuse();
    rotation_logic::Registers result;
    Rotation frame{{window},result,sp-20u,load(one.data()),load(two.data()),load(least.data()),{},{}};
    const auto reset=[&](Bytes source,Word target,Word resume) {
        Marker marker;
        std::memcpy(&marker,source.data(),sizeof(marker));
        frame.product.word(sp-4u,resume);
        frame.product.word(sp-8u,0x144cb8u);
        frame.quaternion=marker.quaternion;
        rotation_logic::build(frame,frame,0u,target+4u);
        for(Word offset=40u;offset<=48u;offset+=4u)frame.product.word(target+offset,0u);
        frame.product.word(target,frame.one);
        frame.product.word(target+40u,marker.position.x);
        frame.product.word(target+44u,marker.position.y);
        frame.product.word(target+48u,marker.position.z);
        return marker.position;
    };
    reset(left,output,0x16b6c3u);
    last=reset(right,output+transform_size,0x16b6d1u);
    result.xmm[0]=frame.one;
    for(unsigned i=0;i<8u;++i)s.xmm[i]=_mm_castsi128_ps(_mm_cvtsi32_si128(int(result.xmm[i])));
    s.fp.status=s.fp.word();
    owner.cursor=0x144ce8u;
    if(stats) {
        ++stats->calls;
        stats->inputs+=5u;
        stats->stores+=window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_gather
