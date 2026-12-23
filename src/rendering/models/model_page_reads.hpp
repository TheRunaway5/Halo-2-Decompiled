#pragma once
#include "halo2/physics_contact_record.hpp"
#include "halo2/source_model_resources.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace halo2::model_page_reads {
inline bool enabled() {
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_MODEL_PAGE_READS");
        return value && *value && *value!='0';
    }();
    return !reference;
}

// Resolve each operand at the point of use. A resource request or a model
// callback can change both the contents and the backing of the live bank.
template<class T>
T read(const SourceModelResourceWorld& w,std::uint32_t at,const char* missing,const char* truncated,bool* direct=nullptr) {
    static_assert(std::is_trivially_copyable_v<T>);
    if(!w.banks.read)throw FormatError(missing);
    T value;
    if(w.direct_memory) {
        if(const auto* page=w.direct_memory->direct_page(at,sizeof(T))) {
            if(direct)*direct=true;
            std::memcpy(&value,page->bytes+(at&4095u),sizeof(T));
            return value;
        }
    }
    // Keep view()'s single-owner requirement even across page boundaries.
    if(direct)*direct=false;
    const auto bytes=w.banks.read(at,sizeof(T));
    if(bytes.size()!=sizeof(T))throw FormatError(truncated);
    std::memcpy(&value,bytes.data(),sizeof(T));
    return value;
}

// Only the current, non-nested live builder can replace its own mutable_view
// callback with the bank's single-store operation. The old callback remains
// the fallback for every individual write. Never carry a page, lease, guard
// result or writable span across another operand or service.
class ScalarStores final {
    struct Writer {
        SourcePhysicsContactMemory& bank;
        std::span<std::byte> (*view)(SourcePhysicsContactMemory&,std::uint32_t,std::size_t);
        std::span<std::byte> operator()(std::uint32_t at,std::size_t n) const {
            return view(bank,at,n);
        }
    };
    struct Counts {
        unsigned long long builds{},attempts{},direct{},bytes{},refused{},ineligible{};
    };
    struct Report {
        Counts owner[2];
        ~Report() {
            for(unsigned i=0;i<2;++i) {
                const auto& c=owner[i];
                if(c.builds)std::fprintf(stderr,"Model scalar stores %s: builds=%llu attempts=%llu direct=%llu bytes=%llu refused=%llu ineligible=%llu\n",
                    i?"light":"main",c.builds,c.attempts,c.direct,c.bytes,c.refused,c.ineligible);
            }
        }
    };
    static bool reference() {
        static const bool value=[] {
            const auto *v=std::getenv("HALO2_REFERENCE_MODEL_SCALAR_STORES");
            return v && *v && *v!='0';
        }();
        return value;
    }
    static Counts* counters(bool light) {
        static const bool enabled=[] {
            const auto *v=std::getenv("HALO2_MODEL_SCALAR_STORE_STATS");
            return v && *v && *v!='0';
        }();
        if(!enabled)return nullptr;
        thread_local Report report;
        return &report.owner[light];
    }
    inline static thread_local const ScalarStores* current_{};
    const ScalarStores* previous_=current_;
    const SourceModelResourceWorld& world_;
    SourcePhysicsContactMemory& bank_;
    Counts* counts_;
public:
    // Bind only after the slot is stable. Copies of the callback still use
    // mutable_view unless both the live resource object and bank match.
    template<class Bank> static void bind(SourceModelResourceWorld& world,Bank& bank) {
        if(world.direct_memory==&bank && !reference()) {
            world.write=Writer{bank,[](SourcePhysicsContactMemory& owner,std::uint32_t at,std::size_t n) {
                return static_cast<Bank&>(owner).mutable_view(at,n);
            }};
        }
    }
    ScalarStores(const SourceModelResourceWorld& world,SourcePhysicsContactMemory& bank,bool light) noexcept
        :world_(world),bank_(bank),counts_(counters(light)) {
        if(counts_)++counts_->builds;
        current_=this;
    }
    ScalarStores(const ScalarStores&)=delete;
    ScalarStores& operator=(const ScalarStores&)=delete;
    ~ScalarStores() { current_=previous_; }

    template<class T> static bool store(const SourceModelResourceWorld& world,std::uint32_t at,const T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        if constexpr(sizeof(T)!=1 && sizeof(T)!=2 && sizeof(T)!=4)return false;
        const auto* scope=current_;
        if(!scope)return false;
        auto* counts=scope->counts_;
        if(counts)++counts->attempts;
        const auto* writer=world.write.target<Writer>();
        if(scope->previous_ || &world!=&scope->world_ || world.direct_memory!=&scope->bank_ ||
           !writer || &writer->bank!=&scope->bank_) {
            if(counts)++counts->ineligible;
            return false;
        }
        if(!scope->bank_.try_callback_free_write(at,std::as_bytes(std::span(&value,1)))) {
            if(counts)++counts->refused;
            return false;
        }
        if(counts){++counts->direct;counts->bytes+=sizeof(T);}
        return true;
    }
};
}
