#pragma once
#include "halo2/native_tu15_frustum_draw_cull.hpp"
#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/source_bsp_ranges.hpp"
#include <cstring>
#include <utility>
#if defined(__SSE2__) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif

namespace halo2::detail {
// A destination can alias an earlier mask. Compare the entire original
// arena with this entry's private result and publish only changed words,
// in ascending order. A throwing publisher leaves the same prefix.
struct CullMaskBlocks {
    unsigned compared{}, changed{};
};
template<class Write>
CullMaskBlocks publish_cull_mask(const SourceBspRangeArena& before,const SourceBspRangeArena& after,
                                 Write&& write) {
    CullMaskBlocks blocks;
    constexpr unsigned width=16;
    static_assert(std::tuple_size_v<decltype(before.words)>%width==0);
    blocks.compared=before.words.size()/width;
    for(unsigned i=0;i<before.words.size();i+=width) {
        if(!std::memcmp(before.words.data()+i,after.words.data()+i,width*sizeof(std::uint32_t)))continue;
        ++blocks.changed;
        // Recheck each word after a write. An observer of an externally
        // supplied BSP entry may still have a reference to the result.
        for(unsigned j=i;j<i+width;++j)
            if(before.words[j]!=after.words[j])write(j,after.words[j]);
    }
    return blocks;
}

// One immediately preceding successful model entry, local to one 44710
// walk. Each resolver still validates live model resources and obtains
// the current owner and inverse binds. Only 45372's product can be reused.
class ConsecutiveCullMatrices {
    using FP=NativeTu15PhysicsFrameFp;
    SourceCullOwnerPose source_;
    std::vector<Transform> matrices_;
    Transform single_;
    std::uint32_t model_{},after_mxcsr_{};
    FP input_{};
    bool valid_{},reused_{};
    static bool same(const FP& a,const FP& b) {
        return a.control_word==b.control_word && a.status==b.status && a.mxcsr==b.mxcsr;
    }
#if defined(__SSE2__) && !defined(_MSC_VER)
    static FP current() {
        FP fp{};
        asm volatile("fnstcw %0\n\tfnstsw %1\n\tstmxcsr %2"
                     :"=m"(fp.control_word),"=m"(fp.status),"=m"(fp.mxcsr)::"memory");
        return fp;
    }
#endif
public:
    void reset() {valid_=false;reused_=false;}
    bool reused() const {return reused_;}
    const SourceCullOwnerPose& source(const SourceCullOwnerPose& pose) const {
        return matrices_.empty()?pose:source_;
    }

    // Called after both node count checks, inside the exact FP scope.
    // The resolver owns the input vectors, which expire with this entry.
    std::span<const Transform> compose(std::uint32_t model,SourceCullOwnerPose& pose,const FP& fp) {
        const auto count=pose.nodes.size();
        // For a single product even checking the previous input can cost
        // more than computing it directly. No allocation or reuse here.
        if(count<2) {
            reset();
            matrices_.clear();
            if(!count)return {};
            single_=compose_transform(pose.nodes.front(),pose.inverse_bind.front());
            return {&single_,1};
        }
#if defined(__SSE2__) && !defined(_MSC_VER)
        static_assert(sizeof(Transform)==52);
        const auto bytes=count*sizeof(Transform);
        const auto before=current();
        const bool bound=before.control_word==std::uint16_t(fp.control_word|0x40u) &&
                         before.status==fp.status && before.mxcsr==fp.mxcsr;
        if(bound && valid_ && model_==model && source_.owner==pose.owner && count==matrices_.size() &&
           same(input_,fp) && !std::memcmp(source_.nodes.data(),pose.nodes.data(),bytes) &&
           !std::memcmp(source_.inverse_bind.data(),pose.inverse_bind.data(),bytes)) {
            // Preserve sticky SSE exceptions raised by the original
            // product before the first bound, including an all-set mask.
            if(after_mxcsr_!=before.mxcsr)_mm_setcsr(after_mxcsr_);
            reused_=true;
            return matrices_;
        }
#endif
        reset();
        matrices_.clear();
        matrices_.reserve(count);
        for(unsigned i=0;i<count;++i)
            matrices_.push_back(compose_transform(pose.nodes[i],pose.inverse_bind[i]));
#if defined(__SSE2__) && !defined(_MSC_VER)
        const auto after=current();
        valid_=bound && after.control_word==before.control_word && after.status==before.status;
        after_mxcsr_=after.mxcsr;
#endif
        model_=model;
        input_=fp;
        source_=std::move(pose);
        return matrices_;
    }
};

// Both the unit and arena are already private to one main-walk entry.
// The caller discards them and resets the matrices on a failed entry.
void main_linear_cull_entry(SourceCullDrawUnit&,SourceCullDrawBanks&,SourceBspRangeArena&,
    std::uint32_t mask_base,const SourcePortalVisibilitySet&,unsigned entry,
    ConsecutiveCullMatrices&,const NativeTu15PhysicsFrameFp&);
}
