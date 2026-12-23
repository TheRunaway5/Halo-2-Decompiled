#pragma once
#include "halo2/model.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <vector>
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif
namespace halo2 {
namespace model_skin_admission_detail {
inline std::uint32_t absolute_bits(float value)noexcept {
    return std::bit_cast<std::uint32_t>(value)&0x7fffffffu;
}
inline bool bounded(float value,std::uint32_t low,std::uint32_t high)noexcept {
    const auto bits=absolute_bits(value);
    return bits==0 || (bits>=low && bits<=high);
}
inline bool finite_bounded(float value,std::uint32_t high)noexcept {
    return absolute_bits(value)<=high;
}
inline bool normal_bounded(std::uint32_t bits,std::uint32_t high)noexcept {
    return bits==0 || (bits>=0x00800000u && bits<=high);
}
// Only called for a nonzero normal absolute encoding. Integer classification
// must not raise floating-point exceptions on rejected NaNs or denormals.
inline int exponent(std::uint32_t bits)noexcept {return int(bits>>23)-127;}
}
inline bool model_skin_gpu_host_effects_admitted()noexcept {
#if defined(__x86_64__) || defined(_M_X64)
    const auto csr=_mm_getcsr();
    // The SSE kernel can raise only precision for the bounded domain below.
    // Require that sticky flag already set, all exceptions masked and RTE.
    return (csr&0x7f80u)==0x1f80u && (csr&0x20u);
#else
    return false;
#endif
}
inline bool model_skin_gpu_arithmetic_admitted(std::span<const Vertex> vertices,
    std::span<const SkinBinding> bindings,std::span<const std::array<float,12>> palette)noexcept {
    if(vertices.size()!=bindings.size())return false;
    // Every row retains the original finite/upper gate, including unused
    // rows. Small palettes also summarize each row once; their normal-domain
    // check still applies only when the descending kernel references that row.
    constexpr int absent=128;
    struct RowSummary {int coefficient_exponent,translation_exponent;bool normal_valid;};
    std::array<RowSummary,256> summaries;
    const bool summarized=palette.size()<=summaries.size();
    for(std::size_t row_index=0;row_index<palette.size();++row_index) {
        if(summarized) {
            auto &summary=summaries[row_index];summary={absent,absent,true};
            for(unsigned k=0;k<12;++k) {
                const auto bits=model_skin_admission_detail::absolute_bits(palette[row_index][k]);
                if(bits>0x49800000u)return false;
                if(!model_skin_admission_detail::normal_bounded(bits,0x49800000u))summary.normal_valid=false;
                if(bits>=0x00800000u) {
                    const auto exponent=model_skin_admission_detail::exponent(bits);
                    summary.coefficient_exponent=std::min(summary.coefficient_exponent,exponent);
                    if(k%4==3)summary.translation_exponent=std::min(summary.translation_exponent,exponent);
                }
            }
        } else for(auto value:palette[row_index])
            if(!model_skin_admission_detail::finite_bounded(value,0x49800000u))return false;
    }
    for(std::size_t i=0;i<vertices.size();++i) {
        const auto &v=vertices[i];
        int attribute_exponent=absent;
        for(const auto *attribute:{&v.position,&v.normal,&v.tangent,&v.binormal})
            for(auto value:{attribute->x,attribute->y,attribute->z}) {
                const auto bits=model_skin_admission_detail::absolute_bits(value);
                if(!model_skin_admission_detail::normal_bounded(bits,0x49800000u))return false;
                if(bits)attribute_exponent=std::min(attribute_exponent,model_skin_admission_detail::exponent(bits));
            }
        int last=-1,nonzero=0,weight_exponent=absent;
        for(unsigned j=0;j<4;++j) {
            const auto bits=model_skin_admission_detail::absolute_bits(bindings[i].weights[j]);
            if(!model_skin_admission_detail::normal_bounded(bits,0x3f800000u))return false;
            if(bits) {
                last=int(j);++nonzero;
                weight_exponent=std::min(weight_exponent,model_skin_admission_detail::exponent(bits));
            }
        }
        if(last<0)continue;
        int palette_exponent=absent,translation_exponent=absent;
        for(int j=last;j>=0;--j) {
            const auto bone=bindings[i].bones[unsigned(j)];if(bone>=palette.size())return false;
            const bool contributes=model_skin_admission_detail::absolute_bits(bindings[i].weights[unsigned(j)])!=0;
            if(summarized) {
                const auto &summary=summaries[bone];
                if(!summary.normal_valid)return false;
                if(contributes) {
                    palette_exponent=std::min(palette_exponent,summary.coefficient_exponent);
                    translation_exponent=std::min(translation_exponent,summary.translation_exponent);
                }
            } else for(unsigned k=0;k<12;++k) {
                const auto bits=model_skin_admission_detail::absolute_bits(palette[bone][k]);
                if(!model_skin_admission_detail::normal_bounded(bits,0x49800000u))return false;
                if(contributes && bits) {
                    palette_exponent=std::min(palette_exponent,model_skin_admission_detail::exponent(bits));
                    if(k%4==3)translation_exponent=std::min(translation_exponent,model_skin_admission_detail::exponent(bits));
                }
            }
        }
        if(palette_exponent==absent)continue; // Every evaluated row product is signed zero.
        // Products are RTE binary32. With one nonzero influence no nonzero
        // row cancellation occurs. Otherwise their p+w-23 lattice also bounds
        // every descending row sum. DP3/DPH cancellation uses b+a-23.
        const auto blend_exponent=palette_exponent+weight_exponent-(nonzero>1?23:0);
        if(blend_exponent<-126 ||
           (attribute_exponent!=absent && blend_exponent+attribute_exponent-23<-126))return false;
        // With one nonzero influence b is only a row magnitude bound. Its
        // translation can have finer spacing than the DP3 result and cancel
        // that result into a subnormal; retain the translation's own lattice.
        if(nonzero==1 && translation_exponent!=absent &&
           (model_skin_admission_detail::absolute_bits(v.position.x) ||
            model_skin_admission_detail::absolute_bits(v.position.y) ||
            model_skin_admission_detail::absolute_bits(v.position.z)) &&
           translation_exponent+weight_exponent-23<-126)return false;
    }
    return true;
}
// For an immutable vertex bank each referenced bone only needs the strongest
// lower bounds imposed on its coefficients and translations. The upper bound
// still applies to the entire live palette. A zero value is always permitted.
struct ModelSkinAdmissionStatic {
    // Minimum nonzero binary32 exponent fields. Zero means an unreferenced
    // row, one requires a normal value, and 148 excludes all nonzero values
    // under the common 2^20 upper bound. Bone IDs are unsigned 16-bit.
    struct RowLimits {
        std::uint8_t coefficient{},translation{};
    };
    bool rejected=false;
    std::vector<RowLimits> rows;
};
inline ModelSkinAdmissionStatic model_skin_gpu_admission_static(std::span<const Vertex> vertices,
    std::span<const SkinBinding> bindings) {
    using namespace model_skin_admission_detail;
    ModelSkinAdmissionStatic out;
    if(vertices.size()!=bindings.size()){out.rejected=true;return out;}
    constexpr int absent=128;
    const auto field=[](int exponent_min) {return std::uint8_t(std::min(exponent_min+127,148));};
    for(std::size_t i=0;i<vertices.size();++i) {
        const auto &v=vertices[i];
        int attribute_exponent=absent;
        for(const auto *attribute:{&v.position,&v.normal,&v.tangent,&v.binormal})
            for(auto value:{attribute->x,attribute->y,attribute->z}) {
                const auto bits=absolute_bits(value);
                if(!normal_bounded(bits,0x49800000u)){out.rejected=true;return out;}
                if(bits)attribute_exponent=std::min(attribute_exponent,exponent(bits));
            }
        int last=-1,nonzero=0,weight_exponent=absent;
        for(unsigned j=0;j<4;++j) {
            const auto bits=absolute_bits(bindings[i].weights[j]);
            if(!normal_bounded(bits,0x3f800000u)){out.rejected=true;return out;}
            if(bits) {
                last=int(j);
                ++nonzero;
                weight_exponent=std::min(weight_exponent,exponent(bits));
            }
        }
        if(last<0)continue;

        // The smallest contributing palette exponent p must satisfy
        // p + w - m >= -126 and p + w - m + a - 23 >= -126.
        // Since p is a minimum, each contributor must meet both bounds.
        // A single influence can also require a tighter DPH translation.
        const int margin=nonzero>1 ? 23 : 0;
        int minimum=-126-weight_exponent+margin;
        if(attribute_exponent!=absent)
            minimum=std::max(minimum,-103-weight_exponent+margin-attribute_exponent);
        const bool single_position=nonzero==1 &&
            (absolute_bits(v.position.x) || absolute_bits(v.position.y) || absolute_bits(v.position.z));
        const auto coefficient=field(minimum);
        const auto translation=single_position ? field(std::max(minimum,-103-weight_exponent)) : coefficient;
        for(int j=last;j>=0;--j) {
            const auto bone=bindings[i].bones[unsigned(j)];
            if(bone>=out.rows.size())out.rows.resize(std::size_t(bone)+1);
            auto &row=out.rows[bone];
            // The descending kernel still loads intervening zero-weight
            // lanes. Their rows need valid indices and normal inputs.
            const bool used=absolute_bits(bindings[i].weights[unsigned(j)])!=0;
            row.coefficient=std::max(row.coefficient,used ? coefficient : std::uint8_t{1});
            row.translation=std::max(row.translation,used ? translation : std::uint8_t{1});
        }
    }
    return out;
}
inline bool model_skin_gpu_arithmetic_admitted(const ModelSkinAdmissionStatic &summary,
    std::span<const std::array<float,12>> palette)noexcept {
    if(summary.rejected || palette.size()<summary.rows.size())return false;
    for(std::size_t i=0;i<summary.rows.size();++i) {
        const auto row=summary.rows[i];
        const auto coefficient=std::uint32_t(row.coefficient)<<23;
        const auto translation=std::uint32_t(row.translation)<<23;
        for(unsigned k=0;k<12;++k) {
            const auto bits=model_skin_admission_detail::absolute_bits(palette[i][k]);
            if(bits>0x49800000u || (bits && bits<(k%4==3 ? translation : coefficient)))return false;
        }
    }
    for(const auto &row:palette.subspan(summary.rows.size()))
        for(auto value:row)if(!model_skin_admission_detail::finite_bounded(value,0x49800000u))return false;
    return true;
}
}
