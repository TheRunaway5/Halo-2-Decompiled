#pragma once
#include "halo2/model.hpp"
#include <algorithm>
#include <bit>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <exception>
#include <span>
#include <vector>
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace halo2 {
// The six immutable resident unions cover every section a live permutation
// can select. Empty means the original posing path must handle this model.
// R[i] is measured about bone i's origin, before its WORLD transform.
// The caller bounds each WORLD operator A_i = scale_i * basis_i and uses
// max_i(|position_i - C| + ||A_i|| R[i]) + 2^-16 (1 + max_i|position_i| + |C|).
// This requires |scale| and each |basis| <= 2 and world coordinates <= 65536.
inline std::vector<double> local_vehicle_skin_radii(std::span<const RenderModel> lods) {
    struct Environment {
        int error=errno;
#if defined(__x86_64__) || defined(_M_X64)
        unsigned csr=_mm_getcsr();
#endif
        std::fenv_t saved{};
        bool available=std::fegetenv(&saved)==0;
        ~Environment() {
            if(available && std::fesetenv(&saved)!=0)std::terminate();
#if defined(__x86_64__) || defined(_M_X64)
            _mm_setcsr(csr);
#endif
            errno=error;
        }
    } restore;
    std::fenv_t held{};
    if(!restore.available || std::feholdexcept(&held)!=0 || std::fesetround(FE_TONEAREST)!=0)return {};
    if(lods.size()!=6 || lods.front().bones.empty() || lods.front().bones.size()>256)return {};
    const auto& skeleton=lods.front().bones;
    std::vector<double> radii(skeleton.size());
    const auto bounded=[](float x) {
        const auto bits=std::bit_cast<std::uint32_t>(x)&0x7fffffffu;
        return !bits || (bits>=0x00800000u && bits<=0x42800000u); // normal, |x| <= 64
    };
    const auto valid=[&](Vec3 v){return bounded(v.x) && bounded(v.y) && bounded(v.z);};
    bool geometry=false;
    for(const auto& model:lods) {
        if(model.bones.size()!=skeleton.size() || !model.compound_nodes.empty() ||
           model.mesh.vertices.size()!=model.skin.size() ||
           model.vertex_origins.size()!=model.skin.size())return {};
        for(std::size_t i=0;i<skeleton.size();++i) {
            const auto& b=model.bones[i];
            if(b.name!=skeleton[i].name || b.parent!=skeleton[i].parent ||
               b.parent < -1 || b.parent>=int(i) || !bounded(b.inverse_scale) || b.inverse_scale<=0 ||
               !std::ranges::all_of(b.inverse,bounded))return {};
        }
        for(std::size_t i=0;i<model.skin.size();++i) {
            const auto& vertex=model.mesh.vertices[i];
            const auto p=vertex.position;
            if(!valid(p) || !valid(vertex.normal) || !valid(vertex.tangent) || !valid(vertex.binormal))return {};
            const auto& row=model.skin[i];
            double sum=0;
            for(int j=3;j>=0;--j) {
                const auto weight=row.weights[unsigned(j)];
                const auto index=row.bones[unsigned(j)];
                // The descending kernel reads intervening zero-weight
                // indices too. It ignores only trailing zeros.
                if(!(std::bit_cast<std::uint32_t>(weight)&0x7fffffffu)) {
                    if(sum && index>=skeleton.size())return {};
                    continue;
                }
                // Each nonzero weight is a multiple of 2^-43 or larger.
                // Their sum is exact in binary64. Never renormalize here.
                if(!bounded(weight) || weight<0x1p-20f || weight>1 || index>=skeleton.size())return {};
                sum+=weight;
                const auto& bone=model.bones[index];
                const auto& b=bone.inverse;
                const double s=bone.inverse_scale;
                double squared=0,absolute=0;
                for(unsigned k=0;k<3;++k) {
                    // 1376C0 stores the inverse basis by column and the
                    // translation separately. The scale multiplies XYZ only.
                    const double x=double(b[k])*p.x,y=double(b[3+k])*p.y,z=double(b[6+k])*p.z;
                    const double local=((x+y)+z)*s+double(b[9+k]);
                    squared+=local*local;
                    absolute+=(std::abs(x)+std::abs(y)+std::abs(z))*s+std::abs(double(b[9+k]));
                }
                // compose_transform, scaled palette rows, <=4 descending
                // weighted products and DPH put <=16 binary32 roundings on
                // each product path. Even directed rounding gives gamma16
                // < 2^-18. The termwise absolute sum above bounds local
                // cancellation. ||abs(A)|| <= sqrt(3)||A||, and 2^-16 also
                // covers weight drift, binary64 error and tiny flushed terms.
                // The caller separately covers the WORLD translation terms.
                const double radius=std::sqrt(squared)+0x1p-16*(1+absolute);
                radii[index]=std::max(radii[index],radius);
            }
            if(std::abs(sum-1)>0x1p-20)return {};
            geometry=true;
        }
    }
    if(!geometry)return {};
    return radii;
}
} // namespace halo2
