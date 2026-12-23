#pragma once
#include "halo2/model.hpp"
#include <cstring>
#if defined(__x86_64__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace halo2 {
inline void skin_model_vertices_scalar(std::span<Vertex> vertices,
    std::span<const SkinBinding> bindings,std::span<const std::array<float,12>> skin) {
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    int last = 3;
    while (last >= 0 && bindings[i].weights[unsigned(last)] == 0)
      --last;
    if (last < 0)
      continue; // Authored world-space geometry has no palette influences.
    std::array<float,12> blended{};
    // Source skinned VPs blend matrix rows, highest influence down to x,
    // then perform DPH/DP3, with separately rounded MUL/ADD.
    for (int j = last; j >= 0; --j) {
      const auto bone = bindings[i].bones[unsigned(j)];
      if (bone >= skin.size())
        throw FormatError("pose skin bone outside skeleton");
      const auto weight = bindings[i].weights[unsigned(j)];
      for (unsigned k=0;k<12;++k) {
        const volatile float product=skin[bone][k]*weight;
        blended[k]=j==last?product:blended[k]+product;
      }
    }
    const auto rotate = [&](Vec3 v, bool position) {
      std::array<float, 3> result;
      for (unsigned axis = 0; axis < 3; ++axis) {
        const auto row=axis*4;
        const volatile float x = blended[row] * v.x;
        const volatile float y = blended[row+1] * v.y;
        const volatile float z = blended[row+2] * v.z;
        const float dot = (x + y) + z;
        result[axis] = position ? dot + blended[row+3] : dot;
      }
      return Vec3{result[0], result[1], result[2]};
    };
    vertices[i].position = rotate(vertices[i].position, true);
    vertices[i].normal = rotate(vertices[i].normal, false);
    vertices[i].tangent = rotate(vertices[i].tangent, false);
    vertices[i].binormal = rotate(vertices[i].binormal, false);
  }
}

#if defined(__x86_64__) || defined(_M_X64)
namespace model_skin_detail {
inline void blend_skin_matrix(__m128 (&rows)[3],const SkinBinding &binding,int last,
                             std::span<const std::array<float,12>> skin) {
    for(int j=last;j>=0;--j) {
        const auto bone=binding.bones[unsigned(j)];
        if(bone>=skin.size())throw FormatError("pose skin bone outside skeleton");
        const auto weight=_mm_set1_ps(binding.weights[unsigned(j)]);
        for(unsigned r=0;r<3;++r) {
            const auto product=_mm_mul_ps(_mm_loadu_ps(skin[bone].data()+r*4),weight);
            rows[r]=j==last?product:_mm_add_ps(rows[r],product);
        }
    }
}
inline void transform_skin_attributes(__m128 (&result)[4],const __m128 (&rows)[3],__m128 x,__m128 y,__m128 z) {
    for(unsigned r=0;r<3;++r) {
        const auto a=_mm_mul_ps(_mm_shuffle_ps(rows[r],rows[r],_MM_SHUFFLE(0,0,0,0)),x);
        const auto b=_mm_mul_ps(_mm_shuffle_ps(rows[r],rows[r],_MM_SHUFFLE(1,1,1,1)),y);
        const auto c=_mm_mul_ps(_mm_shuffle_ps(rows[r],rows[r],_MM_SHUFFLE(2,2,2,2)),z);
        const auto dot=_mm_add_ps(_mm_add_ps(a,b),c);
        // Only position receives the translation. ADDSS leaves the
        // normal/tangent/binormal lanes, including signed zero, alone.
        result[r]=_mm_add_ss(dot,_mm_shuffle_ps(rows[r],rows[r],_MM_SHUFFLE(3,3,3,3)));
    }
}
} // namespace model_skin_detail
#endif
// The scalar control above preserves the source VP's descending influence
// order and separately rounded MUL/ADD. SSE processes independent rows and
// attributes in parallel; no horizontal sum, reassociation or FMA is used.
inline void skin_model_vertices(std::span<Vertex> vertices,
    std::span<const SkinBinding> bindings,std::span<const std::array<float,12>> skin,bool vectorized=true) {
    if(vertices.size()!=bindings.size())throw FormatError("invalid model skin mapping");
#if defined(__x86_64__) || defined(_M_X64)
    if(vectorized) {
        for(std::size_t i=0;i<vertices.size();++i) {
            const auto &binding=bindings[i];int last=3;
            while(last>=0 && binding.weights[unsigned(last)]==0)--last;
            if(last<0)continue;
            __m128 rows[3];model_skin_detail::blend_skin_matrix(rows,binding,last,skin);
            auto &v=vertices[i];
            const auto x=_mm_set_ps(v.binormal.x,v.tangent.x,v.normal.x,v.position.x);
            const auto y=_mm_set_ps(v.binormal.y,v.tangent.y,v.normal.y,v.position.y);
            const auto z=_mm_set_ps(v.binormal.z,v.tangent.z,v.normal.z,v.position.z);
            __m128 result[4];model_skin_detail::transform_skin_attributes(result,rows,x,y,z);
            result[3]=_mm_setzero_ps();
            _MM_TRANSPOSE4_PS(result[0],result[1],result[2],result[3]);
            Vec3 *attributes[]{&v.position,&v.normal,&v.tangent,&v.binormal};
            for(unsigned a=0;a<4;++a) {
                alignas(16) float words[4];_mm_store_ps(words,result[a]);
                static_assert(sizeof(Vec3)==3*sizeof(float));
                std::memcpy(attributes[a],words,sizeof(Vec3));
            }
        }
        return;
    }
#else
    (void)vectorized;
#endif
    skin_model_vertices_scalar(vertices,bindings,skin);
}
// A CPU pose owns its output. Stream the source into that bank while its
// attributes are hot, avoiding a separate whole-mesh copy pass.
inline std::vector<Vertex> skin_model_vertices_copy(const std::vector<Vertex> &source,
    std::span<const SkinBinding> bindings,std::span<const std::array<float,12>> skin,
    bool vectorized=true,bool fused=true,std::span<const std::uint32_t> prior={},
    std::size_t* repeated=nullptr) {
    if(source.size()!=bindings.size())throw FormatError("invalid model skin mapping");
    if(repeated)*repeated=0;
    std::vector<Vertex> output;
#if defined(__x86_64__) || defined(_M_X64)
    // Leave traps to the original in-place implementation. With exceptions
    // masked the same arithmetic can be replayed without changing sticky flags.
    if(vectorized && fused && (_mm_getcsr()&0x1f80u)==0x1f80u) {
        // Unweighted world-space geometry needs a plain copy. Test the
        // binding bits so +/-zero compare alike and no FP flags are raised.
        bool weighted=false;
        for(const auto &binding:bindings) {
            __m128i words;
            std::memcpy(&words,binding.weights.data(),sizeof(words));
            const auto zero=_mm_cmpeq_epi32(_mm_slli_epi32(words,1),_mm_setzero_si128());
            if(_mm_movemask_epi8(zero)!=0xffff) {weighted=true;break;}
        }
        if(!weighted)return source;
        output.reserve(source.size());
        auto max_exponents=_mm_setzero_si128();
        std::size_t copies=0;
        if(prior.size()!=source.size())prior={};
        for(std::size_t i=0;i<source.size();++i) {
            // A triangle corner may share a prior corner's deformation in
            // this invocation only. Check all live operands, including signed
            // zeros and inactive skin lanes. The prior arithmetic has already
            // raised the same masked flags. Keep the current corner's shader,
            // section, color, PRT and every other untransformed field.
            if(!prior.empty() && prior[i]<i) {
                const auto j=prior[i];
                const auto directions=[](const Vertex& v) {
                    return reinterpret_cast<const std::byte*>(&v)+offsetof(Vertex,normal);
                };
                if(!std::memcmp(&source[i].position,&source[j].position,sizeof(Vec3)) &&
                   !std::memcmp(directions(source[i]),directions(source[j]),3*sizeof(Vec3)) &&
                   !std::memcmp(&bindings[i],&bindings[j],sizeof(SkinBinding))) {
                    const auto& prior_pose=output[j];
                    auto& dst=output.emplace_back(source[i]);
                    dst.position=prior_pose.position;
                    dst.normal=prior_pose.normal;
                    dst.tangent=prior_pose.tangent;
                    dst.binormal=prior_pose.binormal;
                    ++copies;
                    continue;
                }
            }
            const auto &binding=bindings[i];int last=3;
            while(last>=0 && binding.weights[unsigned(last)]==0)--last;
            if(last<0) {output.emplace_back(source[i]);continue;}
            __m128 rows[3];model_skin_detail::blend_skin_matrix(rows,binding,last,skin);
            const auto &v=source[i];
            // Four unaligned loads and a transpose gather x/y/z. Their extra
            // lanes are inside Vertex and are discarded without FP operations.
            static_assert(offsetof(Vertex,binormal)+sizeof(__m128)<=sizeof(Vertex));
            auto attr=[&](std::size_t off) {
                __m128 value;
                std::memcpy(&value,reinterpret_cast<const std::byte*>(&v)+off,sizeof(value));
                return value;
            };
            auto x=attr(offsetof(Vertex,position)),y=attr(offsetof(Vertex,normal));
            auto z=attr(offsetof(Vertex,tangent)),unused=attr(offsetof(Vertex,binormal));
            _MM_TRANSPOSE4_PS(x,y,z,unused);
            __m128 result[4];model_skin_detail::transform_skin_attributes(result,rows,x,y,z);
            // Shift away sign bits and take the unsigned byte maxima.
            // Each high byte now tracks a lane's largest exponent.
            for(unsigned r=0;r<3;++r)
                max_exponents=_mm_max_epu8(max_exponents,_mm_slli_epi32(_mm_castps_si128(result[r]),1));
            result[3]=_mm_setzero_ps();
            _MM_TRANSPOSE4_PS(result[0],result[1],result[2],result[3]);
            auto &dst=output.emplace_back(source[i]);
            // Store the three contiguous directions with two full-width
            // writes. Each following store replaces the previous spare lane.
            static_assert(sizeof(Vec3)==3*sizeof(float));
            static_assert(offsetof(Vertex,tangent)==offsetof(Vertex,normal)+sizeof(Vec3));
            static_assert(offsetof(Vertex,binormal)==offsetof(Vertex,tangent)+sizeof(Vec3));
            auto *dst_bytes=reinterpret_cast<std::byte*>(&dst);
            std::memcpy(dst_bytes+offsetof(Vertex,position),&result[0],sizeof(Vec3));
            std::memcpy(dst_bytes+offsetof(Vertex,normal),&result[1],sizeof(__m128));
            std::memcpy(dst_bytes+offsetof(Vertex,tangent),&result[2],sizeof(__m128));
            std::memcpy(dst_bytes+offsetof(Vertex,binormal),&result[3],sizeof(Vec3));
        }
        // Compiler operand choices can change the payload when multiple
        // NaNs meet. Replay nonfinite output through the in-place control.
        const auto full=_mm_cmpeq_epi8(max_exponents,_mm_set1_epi8(-1));
        if(!(_mm_movemask_epi8(full)&0x8888)) {
            if(repeated)*repeated=copies;
            return output;
        }
    }
#else
    (void)fused;
    (void)prior;
#endif
    output=source;
    skin_model_vertices(output,bindings,skin,vectorized);
    return output;
}
}
