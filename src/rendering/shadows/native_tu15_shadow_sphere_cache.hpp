#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "halo2/native_tu15_geometry_visibility_kernel.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace halo2::native_receiver_transfers {

// 135970, mode 1. The rejection branch ends before the first x87
// operation, auxiliary queue lookup or association. Neither handle nor
// frame number identifies the interpolated sphere. Compare both spheres
// and the live SSE environment bit for bit, including sticky exceptions.
// Only value data survives the current receiver. Never retain bank views.
class ShadowSphereCache {
public:
    using Word=std::uint32_t;
    enum class Caller { Object, Instance };
    struct Key {
        std::array<Word,4> sphere,volume;
        Word mxcsr;
        bool operator==(const Key&) const=default;
    };
    struct Result {
        std::array<Word,5> xmm;
        Word mxcsr;
    };
    struct Counts {
        std::uint64_t rejected{},reused{},overlapping{},object_returns{};
        std::uint64_t object_exact{},object_refreshed{};
    };
    const Counts& counts(Caller caller) const noexcept {return counts_[unsigned(caller)];}
    static bool reference() {
        static const bool value=[] {
            const auto *flag=std::getenv("HALO2_REFERENCE_SHADOW_SPHERES");
            return flag && *flag && *flag!='0';
        }();
        return value;
    }
    static bool reference_refresh() {
        static const bool value=[] {
            const auto *flag=std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_REFRESH");
            return flag && *flag && *flag!='0';
        }();
        return value;
    }
    ~ShadowSphereCache() {
        const auto *flag=std::getenv("HALO2_NATIVE_SHADOW_VIEW_STATS");
        if(!flag || !*flag || *flag=='0')return;
        for(unsigned i=0;i<counts_.size();++i) {
            const auto& c=counts_[i];
            if(c.rejected || c.overlapping)
                std::fprintf(stderr,"Shadow 135970 %s rejected=%llu reused=%llu overlapping=%llu "
                    "object_returns=%llu object_exact=%llu object_refreshed=%llu\n",
                    i?"instances":"objects",static_cast<unsigned long long>(c.rejected),
                    static_cast<unsigned long long>(c.reused),static_cast<unsigned long long>(c.overlapping),
                    static_cast<unsigned long long>(c.object_returns),static_cast<unsigned long long>(c.object_exact),
                    static_cast<unsigned long long>(c.object_refreshed));
        }
    }
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // A changing secondary volume need not re-enter the whole object and
    // geometry policy. Keep a fresh rejection private until the original
    // stack's write window succeeds. A guard, overlap or alias must not
    // leave a cache entry, change MXCSR or count an extra offer.
    struct ObjectRejection {
        Result result;
        bool exact;
    };
    std::optional<ObjectRejection> object_rejection(const Key& key) const noexcept {
        if((key.mxcsr&0x1f80u)!=0x1f80u)return std::nullopt;
        const auto& entry=entries_[index(key)];
        if(entry.valid && entry.key==key) {
            if(!entry.rejected)return std::nullopt;
            return ObjectRejection{entry.result,true};
        }
        ObjectRejection fresh;
        if(reference_refresh() || !evaluate(key,fresh.result))return std::nullopt;
        fresh.exact=false;
        return fresh;
    }
    const Result *record_object_return(const Key& key,const ObjectRejection& candidate) noexcept {
        auto& count=counts_[unsigned(Caller::Object)];
        auto& entry=entries_[index(key)];
        if(candidate.exact) {
            ++count.reused;
            ++count.object_exact;
        } else {
            entry={key,candidate.result,true,true};
            ++count.object_refreshed;
        }
        ++count.rejected;
        ++count.object_returns;
        return &entry.result;
    }
    // Requires a masked SSE environment. A positive result always leaves
    // the unchanged caller to evaluate containment and current membership.
    const Result *rejection(Caller caller,const Key& key) noexcept {
        auto& count=counts_[unsigned(caller)];
        auto& entry=entries_[index(key)];
        const bool hit=entry.valid && entry.key==key;
        if(!hit) {
            entry.rejected=evaluate(key,entry.result);
            entry.key=key;
            entry.valid=true;
        }
        if(!entry.rejected) {
            ++count.overlapping;
            return nullptr;
        }
        ++count.rejected;
        count.reused+=hit;
        return &entry.result;
    }
private:
    struct Test {
        const Key& key;
        Result& result;
        using Scalar=native_bsp_surface_2d_detail::Scalar;
        using Read=native_geometry_visibility_detail::Read;
        using Progress=native_geometry_visibility_detail::Progress<Scalar>;
        static Scalar add(Scalar a,Scalar b){return native_bsp_surface_2d_detail::add(a,b);}
        static Scalar subtract(Scalar a,Scalar b){return native_bsp_surface_2d_detail::subtract(a,b);}
        static Scalar multiply(Scalar a,Scalar b){return native_bsp_surface_2d_detail::multiply(a,b);}
        Scalar scalar(Read input,const Progress&) const {
            using native_bsp_surface_2d_detail::scalar;
            switch(input) {
            case Read::center_x:return scalar(key.sphere[0]);
            case Read::center_y:return scalar(key.sphere[1]);
            case Read::center_z:return scalar(key.sphere[2]);
            case Read::radius:return scalar(key.sphere[3]);
            case Read::volume_x:return scalar(key.volume[0]);
            case Read::volume_y:return scalar(key.volume[1]);
            case Read::volume_z:return scalar(key.volume[2]);
            case Read::volume_radius:return scalar(key.volume[3]);
            }
            std::abort();
        }
        static Word low(Scalar value){return std::bit_cast<Word>(_mm_cvtss_f32(value));}
        bool overlap_result(const Progress& d) {
            result.xmm={low(d.combined_radius),low(d.radius_squared),low(d.y),low(d.square_x),low(d.distance_squared)};
            unsigned char below;
            asm volatile("comiss %2,%1;setb %0":"=qm"(below):"x"(d.radius_squared),"x"(d.distance_squared):"cc","memory");
            return !below;
        }
    };
    static bool evaluate(const Key& key,Result& result) noexcept {
        Test test{key,result};
        const auto rejected=!native_geometry_visibility_detail::overlaps(test);
        result.mxcsr=_mm_getcsr();
        if(result.mxcsr!=key.mxcsr)_mm_setcsr(key.mxcsr);
        return rejected;
    }
#endif
private:
    struct Entry {
        Key key;
        Result result;
        bool valid,rejected;
    };
    static unsigned index(const Key& key) {
        // A collision only replaces an entry. No hash authorizes a hit.
        const auto mix=[](const auto& words){
            return words[0]^std::rotl(words[1],11)^std::rotl(words[2],22)^std::rotl(words[3],3);
        };
        return (mix(key.sphere)^std::rotl(mix(key.volume),17))*0x9e3779b9u >> 23;
    }
    std::array<Entry,512> entries_{};
    std::array<Counts,2> counts_{};
};
} // namespace halo2::native_receiver_transfers
