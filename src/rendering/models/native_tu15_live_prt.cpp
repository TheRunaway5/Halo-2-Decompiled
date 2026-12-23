#include "rendering/models/native_tu15_live_prt.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_geometry_read.hpp"
#include "rendering/models/native_tu15_prt_cache_build.hpp"
#include "rendering/models/native_tu15_prt_projection_reuse.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <optional>

namespace halo2::native_live_prt {
namespace {
struct Stats {
    std::uint64_t builds{},windows{},stores{},refusals{},requests{},scratch_only{},split_arena{};
    std::unique_ptr<prt_projection_detail::ProjectionCache> projection;
    std::uint64_t projection_refusals{};
    Stats() {
        const auto* reference=std::getenv("HALO2_REFERENCE_MODEL_PROJECTION_REUSE");
        if(reference && *reference)return;
        const auto saved=errno;
        projection.reset(new(std::nothrow) prt_projection_detail::ProjectionCache);
        errno=saved;
    }
    ~Stats() {
        if(builds && std::getenv("HALO2_LIVE_PRT_STATS"))
            std::fprintf(stderr,"Live model PRT builds=%llu windows=%llu native_stores=%llu refusals=%llu requests=%llu scratch_only=%llu split_arena=%llu projection_builds=%llu projection_hits=%llu projection_refusals=%llu\n",
                (unsigned long long)builds,(unsigned long long)windows,(unsigned long long)stores,
                (unsigned long long)refusals,(unsigned long long)requests,
                (unsigned long long)scratch_only,(unsigned long long)split_arena,
                (unsigned long long)(projection?projection->builds:0),
                (unsigned long long)(projection?projection->hits:0),(unsigned long long)projection_refusals);
        if(builds && projection && std::getenv("HALO2_LIVE_PRT_STATS"))
            std::fprintf(stderr,"Live model PRT projection misses source=%llu light=%llu flags=%llu coefficients=%llu flag_replays=%llu\n",
                (unsigned long long)projection->source_misses,(unsigned long long)projection->light_misses,
                (unsigned long long)projection->flag_misses,(unsigned long long)projection->coefficient_misses,
                (unsigned long long)projection->flag_replays);
    }
};
thread_local Stats stats;

// Operate on the real model scratch and render arena, so interleaved reads,
// overlapping matrix stores and the old stack contents remain observable.
// Keep the bank itself as the callee's memory identity at the resource edge.
class ModelMemory final : public SourcePhysicsContactMemory {
public:
    ModelMemory(SourceRuntimeMemory &bank,std::uint32_t sp,const SourceRuntimeWriteSerial &serial,
                const void *receipt)
        :SourcePhysicsContactMemory(bank),bank_(bank),ranges_{scratch(sp),{}},serial_(serial),inert_{receipt} {}
    ~ModelMemory() override {release();}
    void release() {
        if(window_) {
            stats.stores+=window_->writes();
            window_.reset();
        }
    }
    void read(std::uint32_t address,std::span<std::byte> bytes) const override {
        bank_.read(address,bytes);
    }
    // The contact-memory base borrows only the published page index. Refresh
    // it whenever the bank can acquire a new index before the next dot product.
    void refresh_pages() {
        SourcePhysicsContactMemory::operator=(bank_);
    }
    bool try_projection(const prt_projection_detail::Caller& caller,prt_projection_detail::Projection& result) {
        if(window_ && ranges_[1].bytes && stats.projection &&
            stats.projection->try_project(bank_,caller,*this,result))return true;
        ++stats.projection_refusals;
        return false;
    }
    bool covers(std::uint32_t address,std::size_t bytes) const {
        for(auto range:ranges_) {
            if(address>=range.address && std::uint64_t(address)+bytes<=std::uint64_t(range.address)+range.bytes)
                return true;
        }
        return false;
    }
    void put(std::uint32_t address,std::uint32_t word) {
        if(!window_->store(address,std::as_bytes(std::span(&word,1))))
            throw std::logic_error("Live model projection escaped its admitted window");
    }
    void write(std::uint32_t address,std::span<const std::byte> bytes) override {
        if(!window_ && !refused_ && address-ranges_[0].address<ranges_[0].bytes) {
            if(ranges_[1].bytes) {
                window_.emplace(bank_,ranges_,serial_,inert_);
                if(!*window_) {
                    window_.reset();
                    ranges_[1]={};
                    ++stats.split_arena;
                }
            }
            if(!window_) {
                window_.emplace(bank_,std::span(ranges_).first(1),serial_,inert_);
                if(*window_)++stats.scratch_only;
            }
            if(!*window_) {
                window_.reset();
                refused_=true;
                ++stats.refusals;
            } else ++stats.windows;
        }
        if(window_ && window_->store(address,bytes))return;
        // Ordinary writes may invoke a guard or replace backing storage.
        release();
        // 23813 advances the cursor once per nonempty build. The complete
        // arena can span owners on a live map. Borrow just this allocation,
        // independently of the stack, and revalidate both after each child.
        if(address==arena.address && bytes.size()==4 && !refused_) {
            ranges_[1]={};
            if(auto previous=bank_.try_read_view(address,4)) {
                std::uint32_t first,end;
                std::memcpy(&first,previous->data(),4);
                std::memcpy(&end,bytes.data(),4);
                if(first<end && end<=arena.bytes-4)
                    ranges_[1]={arena.address+4+first,end-first};
            }
        }
        bank_.write(address,bytes);
        refresh_pages();
    }
private:
    SourceRuntimeMemory &bank_;
    std::array<SourceRuntimeNativeWriteRange,2> ranges_;
    const SourceRuntimeWriteSerial &serial_;
    const std::array<const void *,1> inert_;
    std::optional<SourceRuntimeNativeWriteWindow> window_;
    bool refused_{};
};

// Reuse the authenticated native cache, sampling, inversion, SH rotation and
// projection kernels. A resident 130980 stamps its cache age directly.
// A miss still enters the complete resource service.
struct ModelState {
    using Caller=physics_world_runtime_detail::WorldState;
    Caller &caller;
    ModelMemory &memory;
    decltype(Caller::gp) &gp=caller.gp;
    decltype(Caller::xmm) &xmm=caller.xmm;
    decltype(Caller::flags) &flags=caller.flags;
    decltype(Caller::fp) &fp=caller.fp;
    std::uint32_t &other_flags=caller.other_flags;
    const SourcePhysicsContactRecordObserver &observe=caller.observe;
    void push(std::uint32_t site,std::uint32_t value) {
        gp[4]-=4;
        prt_helpers_detail::store(memory,gp[4],value,4,site,observe);
    }
    std::uint32_t pop() {return caller.pop();}
    void required(std::uint32_t site,std::uint32_t target,bool tail) {
        memory.release();
        ++stats.requests;
        if (site!=0x2361au || target!=0x130980u || tail ||
            !native_frame_geometry::try_prt(caller,gp[1])) caller.required(site,target,tail);
        memory.refresh_pages();
    }
};
}

bool enabled() {
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_LIVE_PRT");
        return value && *value;
    }();
    return !reference && !prt_helpers_detail::reference();
}

void build(SourceRuntimeMemory &bank,SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
           const SourcePhysicsWorldRuntimeServices &services,const SourceRuntimeWriteSerial &serial,
           const void *inert_receipt) {
    physics_step_detail::FpScope scope(fp);
    const SourcePhysicsContactRecordObserver observer{};
    ModelState::Caller caller{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    caller.load(abi);
    ++stats.builds;
    try {
        ModelMemory memory(bank,abi.gp[4],serial,inert_receipt);
        ModelState state{caller,memory};
        prt_cache_build_detail::bridge(state);
    } catch(...) {abi=caller.save();throw;}
    abi=caller.save();
}
}
