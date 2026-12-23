#pragma once
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/transform.hpp"
#include <bitset>

namespace halo2::detail {
// These controls are sampled once by the presentation owner. A late claim
// only requests observation. The storage owner must still prove eligibility.
struct PresentedNodeClaims {
    using SpherePages=std::bitset<1024>;
    bool preclaim;
    std::size_t minimum;
    constexpr PresentedNodeClaims(const char* reference_preclaim,const char* reference_late,
            const char* requested) noexcept
        :preclaim(!reference_preclaim),minimum(12) {
        if(reference_late)minimum=0;
        else if(requested)minimum=requested[0]=='1' && !requested[1]?2u:0u;
    }

    using Mode=SourceRuntimeRenderFields::NodeClaim::Mode;
    Mode select(bool deferred,const SpherePages& spheres,
               std::uint32_t body,std::uint32_t at,std::uint32_t bytes)const {
        if(deferred && preclaim) {
            const auto last=(at+bytes-1u)>>12;
            if(last!=((body+0x30u)>>12))
                for(auto page=at>>12;page<=last;++page)
                    if(!spheres[page%spheres.size()])return Mode::reserve;
            // The threshold includes the root. Do not arm a one-node bank.
            if(minimum && bytes>=minimum*sizeof(Transform))return Mode::watch;
        }
        return Mode::ordinary;
    }
    void claim(SourceRuntimeRenderFields& fields,bool deferred,const SpherePages& spheres,
               std::uint32_t body,std::uint32_t at,std::uint32_t bytes)const {
        switch(select(deferred,spheres,body,at,bytes)) {
            case Mode::reserve:return fields.reserve_nodes(at,bytes);
            case Mode::watch:return fields.claim_node_output(at,bytes);
            case Mode::ordinary:return fields.claim(at,bytes);
        }
    }
};
} // namespace halo2::detail
