#pragma once
#include "halo2/effect_light.hpp"
#include "halo2/resident_sphere_pass.hpp"
#include <array>
#include <cerrno>
#include <cstdlib>
#include <memory>
#include <new>
#include <optional>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif

namespace halo2::detail {
// Owned by one BSP definition / shader / LOD / pass slot. The initial
// descriptors and authored material live for that slot's entire lifetime.
// Only the pre-light pixel permutation can be retained. Every C31..39 and
// pixel extern binding is still evaluated with the current receiver.
class BspSphereVariants {
    struct Context {
        int error=errno;
        unsigned sse{};
        std::uint16_t control{},status{};
        Context() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
            asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(control),"=m"(status)::"memory");
            sse=_mm_getcsr();
#endif
        }
        bool masked()const {
            return (sse&0x1f80u)==0x1f80u && (control&0x3fu)==0x3fu;
        }
        // All effects of the completed cold pass must already be present.
        // This deliberately declines a cleared sticky bit, different errno,
        // rounding, precision, denormal controls or an unmasked exception.
        bool covers(const Context& previous)const {
            return error==previous.error && control==previous.control &&
                ((sse^previous.sse)&~0x3fu)==0 && !(previous.sse&~sse&0x3fu) &&
                !(previous.status&~status&0x3fu);
        }
    };
    struct Variant {
        Context completed;
        ResidentSpherePass pass;
    };
    struct Bank {
        const Cache* cache;
        std::weak_ptr<const ShaderFunctionTables> generation;
        std::array<std::optional<Variant>,3> choices{};
    };
    Material authored_;
    ResidentSpherePass original_;
    bool single_;
    std::unique_ptr<Bank> bank_;
public:
    BspSphereVariants(const Material& authored,const ResidentSpherePass& original,bool single)
        :authored_(authored),original_(original),single_(single) {}

    Material complete(const Cache& cache,const EffectLightDefinition& definition,
        const EffectLightUniforms& uniforms,bool deferred,std::uint64_t* reused=nullptr) {
        const auto original=[&]{return original_.complete(cache,authored_,definition,uniforms);};
        static const bool reference=std::getenv("HALO2_REFERENCE_BSP_SPHERE_VARIANTS") ||
            std::getenv("HALO2_REFERENCE_WORLD_MATERIAL_LOOKUPS");
        const auto shift=uniforms.color_shift;
        if(!deferred || reference || !single_ || original_.ordinal || !cache.is_mcc() ||
           shift>2 || unsigned(original_.switches[0])==shift)return original();
        auto initial=uniforms;
        initial.color_shift=unsigned(original_.switches[0]);
        if(initial.color_shift>2 || !original_.matches(authored_,definition,initial))
            return original();

        const Context before;
        if(!before.masked())return original();
        // MCC publishes a new table owner after its last mutable import.
        // A displaced owner (including same-address reuse) retires the slot.
        const auto generation=cache.shader_function_tables();
        if(bank_) {
            if(bank_->cache!=&cache || bank_->generation.owner_before(generation) ||
               generation.owner_before(bank_->generation)) {
                bank_.reset();
                single_=false;
                return original();
            }
            if(const auto& choice=bank_->choices[shift]) {
                if(!before.covers(choice->completed))return original();
                auto material=choice->pass.complete(cache,authored_,definition,uniforms);
                if(reused)++*reused;
                return material;
            }
        }

        // Resolve images, addressing and the complete list in authored order
        // before publishing anything. A failed first use is retried normally.
        std::vector<ResidentSpherePass> passes;
        auto materials=preload_sphere_passes(cache,authored_,definition,uniforms,passes);
        if(materials.empty())throw FormatError("Selected sphere pass disappeared");
        const Context after;
        if(materials.size()==1 && passes.size()==1 && !passes[0].ordinal &&
           passes[0].selected==original_.selected && after.covers(before)) {
            if(!bank_)bank_.reset(new(std::nothrow) Bank{&cache,generation});
            if(bank_)bank_->choices[shift].emplace(Variant{after,passes[0]});
            errno=after.error;
        }
        return std::move(materials.front());
    }
};
}
