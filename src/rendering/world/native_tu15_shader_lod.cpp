#include "halo2/native_tu15_shader_lod.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "native_tu15_command_arithmetic.hpp"
#include <bit>
#include <stdexcept>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <emmintrin.h>
#endif

namespace halo2 {
namespace {
std::uint32_t word(const SourcePhysicsContactMemory& m,std::uint32_t at,unsigned size=4) {
    return physics_step_detail::r(m,at,size);
}
std::int32_t signed_word(std::uint32_t v){return std::bit_cast<std::int32_t>(v);}
void ordinary(std::uint32_t group) {
    if(group==0x5052544du||group==0x70727433u)
        throw std::invalid_argument("Native1BF30 dynamic shader requires its original service owner");
}
std::uint32_t definition_block(const SourcePhysicsContactMemory& m,std::uint32_t tags,std::uint32_t definition) {
    const auto template_id=word(m,word(m,definition+0x24u));
    const auto template_definition=word(m,tags+16u*(template_id&65535u)+8u);
    return word(m,template_definition+0x5cu);
}
std::uint32_t lod_block(const SourcePhysicsContactMemory& m,std::uint32_t tags,std::uint32_t shader) {
    return definition_block(m,tags,word(m,tags+16u*(shader&65535u)+8u));
}
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using Scalar=__m128;
Scalar scalar(std::uint32_t v){return _mm_castsi128_ps(_mm_cvtsi32_si128(signed_word(v)));}
Scalar mul(Scalar a,Scalar b){asm volatile("mulss %1,%0":"+x"(a):"x"(b):"memory");return a;}
bool at_least(Scalar metric,Scalar threshold) {
    unsigned char result;
    asm volatile("comiss %2,%1\n\tsetae %0":"=qm"(result):"x"(metric),"x"(threshold):"cc","memory");
    return result;
}
#endif
}
NativeTu15ShaderLod1bf30 detail::command_shader_lod(const SourcePhysicsContactMemory& m,
    std::uint32_t bias,std::uint32_t shader,std::uint32_t metric_bits,NativeTu15PhysicsFrameFp& fp,
    CommandArithmeticPolicy policy,std::uint32_t* selected_block) {
    return command_shader_lod(m,bias,shader,metric_bits,fp,policy,selected_block,nullptr);
}
NativeTu15ShaderLod1bf30 detail::command_shader_lod(const SourcePhysicsContactMemory& m,
    std::uint32_t bias,std::uint32_t shader,std::uint32_t metric_bits,NativeTu15PhysicsFrameFp& fp,
    CommandArithmeticPolicy policy,std::uint32_t* selected_block,ResolvedCommandLod* resolved) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(policy!=CommandArithmeticPolicy::RetainedSse)resolved=nullptr;
    const auto tags=resolved?resolved->tags:word(m,0x4f0414u);
    // The group index is signed even though the definition index is unsigned.
    const auto group_at=tags+16u*std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(shader))));
    ordinary(word(m,group_at));
    const auto block=resolved?definition_block(m,tags,resolved->definition):lod_block(m,tags,shader);
    const auto count=word(m,block);
    auto arithmetic=fp;std::uint32_t index{},rows{};
    {
        CommandArithmeticScope environment(arithmetic,policy);
        auto metric=scalar(metric_bits);
        if(word(m,0x4c6839u,1))metric=mul(metric,scalar(word(m,0x46a11cu)));
        if(bias!=5u) {
            //1BFB8 loads the bias factor into the MULSS destination. Preserve
            // its operand order when both inputs are NaNs.
            metric=mul(scalar(word(m,0x492348u+4u*bias)),metric);
            // The retained bank has no callbacks or stores during the scan.
            // Do not fetch the row pointer for an empty or bias-free scan.
            while(signed_word(index)<signed_word(count)) {
                if(policy==CommandArithmeticPolicy::Full) {
                    ordinary(word(m,group_at));
                    rows=word(m,lod_block(m,tags,shader)+4u);
                } else if(index==0)rows=word(m,block+4u);
                if(at_least(metric,scalar(word(m,rows+10u*index+6u))))break;
                ++index;
            }
        }
    }
    const auto upper=signed_word(count-1u),scan=signed_word(index);
    const auto final=scan>upper?upper:scan;
    if(selected_block)*selected_block=block;
    if(resolved) {
        resolved->count=count;
        if(bias!=5u && signed_word(count)>0)resolved->rows=rows;
        else resolved->rows.reset();
    }
    arithmetic.control_word=fp.control_word;fp=arithmetic;
    return {final,final<signed_word(count),{scan,final}};
#else
    (void)m;(void)bias;(void)shader;(void)metric_bits;(void)fp;(void)policy;(void)selected_block;(void)resolved;
    throw std::invalid_argument("Exact native1BF30 arithmetic backend unavailable");
#endif
}

NativeTu15ShaderLod1bf30 native_tu15_shader_lod_1bf30(const SourcePhysicsContactMemory& m,
    std::uint32_t bias,std::uint32_t shader,std::uint32_t metric_bits,NativeTu15PhysicsFrameFp& fp) {
    return detail::command_shader_lod(m,bias,shader,metric_bits,fp,detail::CommandArithmeticPolicy::Full);
}
}
