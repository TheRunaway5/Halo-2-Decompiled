#include "local_scene_projection.hpp"
#include "local_texture_partition.hpp"
#include "local_particle_visibility.hpp"
#include "rendering/mcc_cpu_bitmap_owner.hpp"
#include "rendering/renderer/source_transparent_storage_tu15.hpp"
#include "halo2/cache.hpp"
#include "halo2/source_geometry_resource_request.hpp"
#include "halo2/source_geometry_prediction_tu15.hpp"
#include "halo2/source_renderer_cache_pools_tu15.hpp"
#include "halo2/source_presentation_resource_regions_tu15.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <utility>
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
#include <immintrin.h>
#endif
#if defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace halo2 {
namespace {
using Memory=SourceRuntimeMemory;
using Range=LocalSceneProjection::Range;
using Word=std::uint32_t;
constexpr std::uint64_t limit=1ull<<32;
constexpr std::uint64_t page_bytes=4096;
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
// One bit for each transition into or out of a changed DWORD run. A
// page contains at most 32 complete 128-byte groups. Keep publishing,
// allocations and the two partial owner slots in the original order.
using Transitions=std::array<Word,page_bytes/128>;
[[gnu::target("avx2")]]
void scan_words(Transitions& transitions,const std::byte* before,const std::byte* after,
                std::size_t groups,bool previous_equal) noexcept {
    Word carry=unsigned(previous_equal);
    for(std::size_t i=0;i<groups;++i) {
        Word equal{};
        for(unsigned n=0;n<4;++n) {
            __m256i left,right;
            const auto at=i*128u+n*32u;
            std::memcpy(&left,before+at,sizeof(left));
            std::memcpy(&right,after+at,sizeof(right));
            const auto lanes=_mm256_cmpeq_epi32(left,right);
            equal|=Word(_mm256_movemask_ps(_mm256_castsi256_ps(lanes)))<<(8u*n);
        }
        transitions[i]=equal^((equal<<1)|carry);
        carry=equal>>31;
    }
}
#endif
Word word(const Memory& owner,Word address) {return Bytes(owner.view(address,4)).u32(0);}

// Both native worlds use the same logical TU1.5 addresses. Ownership is
// declared at the original fields, never by broad heap address bands.
struct PrivateRegions {
    const Memory& memory;
    std::vector<Range> ranges,bindings;
    LocalSceneProjection::RequiredBits occupied;
    std::vector<Word> geometry_headers;
    void bind(Word first,std::uint64_t size) {
        if(!first || !size || size>limit-first)throw FormatError("Invalid native display binding");
        memory.view(first,size);
        bindings.push_back({first,first+size});
    }
    void add(Word first,std::uint64_t size) {
        if(!first || !size || size>limit-first)throw FormatError("Invalid private display region");
        memory.view(first,size);
        ranges.push_back({first,first+size});
    }
    void resources(const Cache&);
};
[[noreturn]] void mismatch(const char* owner,Word at) {
    std::ostringstream message;
    message<<"Local scene "<<owner<<" at 0x"<<std::hex<<at;
    throw FormatError(message.str());
}
void order(std::vector<Range>& ranges) {
    std::ranges::sort(ranges,[](Range a,Range b) {
        return a.first==b.first?a.end<b.end:a.first<b.first;
    });
    ranges.erase(std::unique(ranges.begin(),ranges.end(),[](Range a,Range b) {
        return a.first==b.first && a.end==b.end;
    }),ranges.end());
}
}

void LocalSceneFields::add(Word address,std::span<const std::byte> value) {
    if(value.empty() || value.size()>limit-address)throw FormatError("Invalid local scene field");
    fields_.push_back({address,storage_.size(),value.size()});
    storage_.insert(storage_.end(),value.begin(),value.end());
}
void LocalSceneFields::apply(Memory& memory) const {
    visit([&](Word address,auto value){memory.validate_mutable_view(address,value.size());});
    visit([&](Word address,auto value){memory.write(address,value);});
}

LocalSceneProjection::LocalSceneProjection(Memory& command,const Memory& display,
        const Memory::Checkpoint& admitted,std::vector<Range> excluded,std::vector<Range> bindings,
        RequiredBits occupied)
    :command_(command),display_(display),command_writes_(command),display_writes_(display),occupied_(std::move(occupied)) {
    if(&display==&command)throw FormatError("Local scene requires separate native banks");
    order(excluded);
    order(bindings);
    for(const auto& fact:bindings) {
        if(fact.first>=fact.end || fact.end>limit)throw FormatError("Invalid local scene binding");
        // Keep a disjoint sorted set of immutable inputs, clipping overlapping
        // catalog/descriptor facts without coalescing across native mounts.
        const auto first=bindings_.empty()?fact.first:std::max<std::uint64_t>(fact.first,bindings_.back().end());
        if(first>=fact.end)continue;
        const auto before=command.view(Word(first),fact.end-first);
        if(!std::ranges::equal(before,display.view(Word(first),before.size())))
            mismatch("activation bindings differ",Word(first));
        bindings_.push_back({Word(first),{before.begin(),before.end()}});
    }
    for(const auto& range:excluded)
        if(range.first>=range.end || range.end>limit)throw FormatError("Invalid display exclusion");
    const auto enroll=[&](std::uint64_t first,std::uint64_t end) {
        if(first==end)return;
        if(!regions_.empty() && first<regions_.back().end())
            throw FormatError("Local scene projection overlaps a prior owner");
        const auto bytes=command.view(Word(first),end-first);
        const auto target=display.view(Word(first),bytes.size());
        if(bytes.data()==target.data() || command.is_read_only(Word(first),bytes.size()) ||
           display.is_read_only(Word(first),bytes.size()))
            throw FormatError("Local scene projection lost a private writable backing");
        const auto unequal=std::mismatch(bytes.begin(),bytes.end(),target.begin());
        if(unequal.first!=bytes.end())mismatch("activation inputs differ",Word(first+(unequal.first-bytes.begin())));
        regions_.push_back({Word(first),{bytes.begin(),bytes.end()}});
    };
    auto next=excluded.begin();
    const auto bind=[&](std::uint64_t first,std::uint64_t end) {
        owners_.push_back({Word(first),end});
        while(next!=excluded.end() && next->end<=first)++next;
        for(auto i=next;i!=excluded.end() && i->first<end;++i) {
            if(i->first>first)enroll(first,i->first);
            first=std::max(first,i->end);
            if(first>=end)return;
        }
        enroll(first,end);
    };
    // Only the genuine prepared checkpoint determines what can cross.
    // A reserved hole stays outside the schema even if later committed.
    for(const auto& region:admitted.regions) {
        if(region.access!=Memory::Access::ReadWrite)continue;
        const std::uint64_t first=region.address;
        if(region.bytes.empty() || region.bytes.size()>limit-first)
            throw FormatError("Invalid command checkpoint extent");
        if(!region.page_bytes)bind(first,first+region.bytes.size());
        else {
            if(region.bytes.size()%region.page_bytes ||
               region.bytes.size()/region.page_bytes!=region.committed.size())
                throw FormatError("Invalid command reservation map");
            for(std::size_t page=0;page<region.committed.size();) {
                if(!region.committed[page]){++page;continue;}
                const auto begin=page;
                while(page<region.committed.size() && region.committed[page])++page;
                bind(first+begin*region.page_bytes,first+page*region.page_bytes);
            }
        }
    }
    // Topology and eligibility are different. A replaced private allocator
    // invalidates its binding even though none of its pages can be published.
    owners_.insert(owners_.end(),excluded.begin(),excluded.end());
    owners_.insert(owners_.end(),bindings.begin(),bindings.end());
    for(const auto& [at,required]:occupied_) {
        if(!required || (word(command_,at)&word(display_,at)&required)!=required)
            mismatch("missing occupied storage at activation",at);
        owners_.push_back({at,std::uint64_t(at)+4});
    }
    order(owners_);
    std::size_t used=0;
    for(const auto range:owners_) {
        if(used && range.first<=owners_[used-1].end)
            owners_[used-1].end=std::max(owners_[used-1].end,range.end);
        else owners_[used++]=range;
    }
    owners_.resize(used);
    const auto observe=[this](Word at,std::size_t bytes) noexcept {topology(at,bytes);};
    source_runtime_register_topology_observer(command_,this,observe);
    try {source_runtime_register_topology_observer(display_,this,observe);}
    catch(...) {source_runtime_unregister_topology_observer(command_,this);throw;}
}
LocalSceneProjection::~LocalSceneProjection() {
    source_runtime_unregister_topology_observer(display_,this);
    source_runtime_unregister_topology_observer(command_,this);
}
void LocalSceneProjection::topology(Word address,std::size_t bytes) noexcept {
    // A whole-bank swap, release, or replacement invalidates the activation
    // even if the next allocation gets the very same address and size.
    const auto i=std::lower_bound(owners_.begin(),owners_.end(),address,
        [](Range owner,Word at){return owner.end<=at;});
    if(!bytes || (i!=owners_.end() && i->first<std::uint64_t(address)+bytes))retired_=true;
}
void LocalSceneProjection::require_bindings(bool verify_all) {
    require_bank(command_,verify_all);
    require_bank(display_,verify_all);
}

void LocalSceneProjection::require_bank(const Memory& bank,bool verify_all) {
    if(&bank!=&command_ && &bank!=&display_)
        throw FormatError("Foreign local presentation bank");
    if(retired_)throw FormatError("Local scene command or display storage was replaced");
    for(const auto& [at,required]:occupied_) {
        if((word(bank,at)&required)!=required) {
            retired_=true;
            mismatch("released physical allocation",at);
        }
    }
    const auto check=[&](Word at,std::span<const std::byte> original) {
        const auto input=bank.view(at,original.size());
        const auto unequal=std::mismatch(original.begin(),original.end(),input.begin());
        if(unequal.first!=original.end()) {
            retired_=true;
            mismatch(&bank==&command_?"command binding changed":"display binding changed",
                Word(at+(unequal.first-original.begin())));
        }
    };
    // Audit immutable bindings independently of the journal. Some lie in
    // private buffers and never participate in the producer image comparison.
    if(verify_all)for(const auto& binding:bindings_) {
        check(binding.address,binding.previous);
    }
    // Retargeting an ordinary pointer store does not change the memory
    // topology. Both executors mark pages before any writable admission.
    const auto validate=[&](Word page) {
        if(verify_all)return;
        auto i=std::lower_bound(bindings_.begin(),bindings_.end(),page,
            [](const Region& binding,Word at){return binding.end()<=at;});
        for(;i!=bindings_.end() && i->address<page+page_bytes;++i) {
            const auto at=std::max(page,i->address);
            const auto size=std::min(i->end(),page+page_bytes)-at;
            check(at,std::span(i->previous).subspan(at-i->address,size));
        }
    };
    if(&bank==&command_)command_writes_.drain([&](Word page) {
        validate(page);
        pending_command_pages_.push_back(page);
    });
    else display_writes_.drain(validate);
}
LocalSceneFields LocalSceneProjection::publish(bool verify_all) {
    require_bindings(verify_all);
    LocalSceneFields result;
    std::ranges::sort(pending_command_pages_);
    const auto repeats=std::ranges::unique(pending_command_pages_);
    pending_command_pages_.erase(repeats.begin(),repeats.end());
    for(const auto page:pending_command_pages_) {
        const auto end=page+page_bytes;
        auto region=std::lower_bound(regions_.begin(),regions_.end(),page,
            [](const Region& r,Word at){return r.end()<=at;});
        for(;region!=regions_.end() && region->address<end;++region) {
            const auto at=std::max(region->address,page);
            const auto n=std::min(region->end(),end)-at;
            const auto input=command_.view(at,n);
            auto previous=std::span(region->previous).subspan(at-region->address,n);
            if(!std::memcmp(previous.data(),input.data(),n))continue;
            // A dirty page is a hint. Keep unchanged display-owned values
            // on that page. Publish whole modified 32-bit slots so a changed
            // scalar never inherits high bytes from a different display.
            // A partial leading/trailing slot ends at its actual owner.
            std::size_t run=n;
            const auto transition=[&](std::size_t pos) {
                if(run==n)run=pos;
                else {result.add(Word(at+run),input.subspan(run,pos-run));run=n;}
            };
            std::size_t j=0;
            const auto compare=[&](std::size_t width) {
                const bool changed=std::memcmp(previous.data()+j,input.data()+j,width)!=0;
                if(changed!=(run!=n))transition(j);
                j+=width;
            };
            if(at&3u)compare(std::min<std::size_t>(n,4-(at&3u)));
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
            static const bool wide=__builtin_cpu_supports("avx2") &&
                !std::getenv("HALO2_REFERENCE_NARROW_SCENE_FIELDS");
            if(wide && n-j>=128u) {
                const auto groups=(n-j)/128u;
                Transitions transitions;
                scan_words(transitions,previous.data()+j,input.data()+j,groups,run==n);
                for(std::size_t i=0;i<groups;++i,j+=128u)
                    for(Word changes=transitions[i];changes;changes&=changes-1)
                        transition(j+4u*std::countr_zero(changes));
            }
#endif
#if defined(__SSE2__)
            for(;j+16<=n;j+=16) {
                __m128i a,b;
                std::memcpy(&a,previous.data()+j,16);
                std::memcpy(&b,input.data()+j,16);
                const unsigned equal=_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(a,b)));
                // A run changes state where adjacent lane bits differ.
                // Carry the preceding lane across groups and emit in order.
                unsigned changes=(equal^((equal<<1)|unsigned(run==n)))&15u;
                for(;changes;changes&=changes-1)transition(j+4*std::countr_zero(changes));
            }
#endif
            while(j+4<=n)compare(4);
            if(j<n)compare(n-j);
            if(run!=n)result.add(Word(at+run),input.subspan(run));
            std::memcpy(previous.data(),input.data(),n);
        }
    }
    pending_command_pages_.clear();
    if(verify_all)for(const auto& region:regions_)
        if(!std::ranges::equal(region.previous,command_.view(region.address,region.previous.size())))
            throw FormatError("Native command write escaped the local scene publication");
    return result;
}
void LocalSceneProjection::accept(const LocalSceneFields& completed) {
    require_bindings();
    apply_validated(completed);
}
void LocalSceneProjection::apply_validated(const LocalSceneFields& completed) {
    if(retired_)throw FormatError("Local scene command or display storage was replaced");
    const auto find=[&](Word at,auto bytes) {
        auto i=std::upper_bound(regions_.begin(),regions_.end(),at,
            [](Word address,const Region& region){return address<region.address;});
        if(i==regions_.begin() || (--i)->end()<std::uint64_t(at)+bytes.size())
            throw FormatError("Local feedback escaped its bound command field");
        return std::span(i->previous).subspan(at-i->address,bytes.size());
    };
    // Feedback is acknowledged in the producer's last image. Otherwise a
    // gameplay write that restores an earlier value would disappear.
    completed.visit([&](Word at,auto bytes){(void)find(at,bytes);});
    completed.apply(command_);
    completed.visit([&](Word at,auto bytes){std::ranges::copy(bytes,find(at,bytes).begin());});
}

void PrivateRegions::resources(const Cache& cache) {
    // Validate the actual six constructor allocations, including each
    // embedded datum pool and all pointer/extent and disjointness checks.
    NativeTu15RendererCachePools pools;
    (void)native_tu15_renderer_cache_pool_views(memory,&pools);
    constexpr auto g=SourceGeometryResourceGlobals::title_update_1_5();
    const auto read=[&](Word at){return word(memory,at);};
    for(const auto& p:pools) {
        bind(p.cell,4);
        const auto header=p.base+(p.embedded?0x70u:0u);
        bind(header+0x20u,8u);bind(header+0x2cu,4u);bind(header+0x44u,8u);
        if(p.embedded) {
            if(read(p.base+0x64u)!=header || read(p.base+0x34u)!=12u ||
               read(p.base+0x68u)!=0x77656565u)
                throw FormatError("Local renderer lost its physical page allocator");
            bind(p.base+0x20u,12u);bind(p.base+0x30u,8u);bind(p.base+0x64u,12u);
        }
        add(p.base,p.bytes);
    }
    // The display's texture jobs are tied to its own pool, frame rows
    // and physical partition. 12F110 advances their actual private counters.
    const auto hold=[&](Word at,std::uint64_t size){add(at,size);};
    const auto binding=[&](Word at,std::size_t size){bind(at,size);};
    local_texture_partition(memory,hold,binding,[&](Word at,Word bits){occupied[at]|=bits;});
    private_cpu_bitmap::PredictionRows::restore(memory,cache).visit_regions(hold,binding);
    if(read(0x50ebbcu))throw FormatError("Local display cannot own campaign checkpoint cleanup");
    bind(0x50ebbcu,4);
    add(0x4f2d24u,8);add(0x4f2d2cu,4);add(0x4f2d30u,4);add(0x4f2d34u,4);
    add(0x4f2d4au,1);add(0x4f2d4cu,4);add(0x4f2d50u,8);add(0x4f2d58u,4);
    bind(g.backing,8u);
    add(read(g.backing),read(0x4f2d68u));
    add(g.inflight,8);add(g.backing,8);add(g.physical,4);
    add(g.missing_special,4);add(g.pending_failure,1);

    // 130980 owns the queued/linked flags and resource token. 22A680
    // publishes the two words at the signed relative root. Keep both with
    // the allocator that completed the request, even across retirement.
    const auto section=[&](Word base,Word size,Word header) {
        const auto end=std::uint64_t(base)+size;
        if(header<base || std::uint64_t(header)+0x24>end)
            throw FormatError("Local geometry header escapes its section");
        const auto delta=std::bit_cast<std::int16_t>(Bytes(memory.view(header+0x1cu,2)).u16(0));
        const auto destination=std::int64_t(header)+delta;
        if(destination<base || std::uint64_t(destination)+8>end)
            throw FormatError("Local geometry fixup escapes its section");
        add(Word(destination),8);
        add(header+0x1eu,6);
    };
    const auto catalog=source_geometry_prediction_catalog_tu15(cache,memory,
        [&](Word first,std::size_t size){bind(first,size);});
    geometry_headers.reserve(catalog.size());
    for(const auto& record:catalog) {
        section(record.base,record.stride,record.header);
        geometry_headers.push_back(record.header);
    }
}

namespace {
PrivateRegions native_layout(const Cache& cache,const Memory& memory) {
    PrivateRegions owners{memory,{},{},{},{}};
    const SourcePresentationResourceRegionsTu15 animation(memory,
        [&](Word first,std::size_t size){owners.bind(first,size);});
    owners.ranges.assign(animation.regions().begin(),animation.regions().end());
    owners.resources(cache);
    // The traversal guard never crosses. 14D0E0's cluster counter and
    // marks travel together via the projection and LocalClusterVisits.
    // Instance and object visits have their own per-executor lifetimes.
    owners.add(0x4f3ce1u,1);
    owners.add(0x4f44e8u,1);owners.add(0x4f44ecu,4);owners.add(0x4f44f0u,1024*4);
    owners.add(0x4eabc8u,8+2048*4);
    // Command visibility and shadow admission use the same 1E0F0 storage.
    // Only actual 1770C0 writes cross via LocalParticleCommands.
    static_assert(LocalParticleCommands::pool==transparent_storage_tu15::cells[0]);
    static_assert(LocalParticleCommands::capacity*LocalParticleCommands::stride==
                  transparent_storage_tu15::storage_sizes[0]);
    transparent_storage_tu15::partition(memory,[&](Word at){return word(memory,at);},
        [&](Word at,Word n){owners.add(at,n);},[&](Word at,Word n){owners.bind(at,n);});
    // 511 lens records, their signed count and three 512-bit masks.
    // 2E1C0 object retirements cross as ordered events after GPU rollback.
    owners.add(0x52dfdcu,511*32);owners.add(0x531fbcu,4);owners.add(0x531fc0u,192);
    // Per-executor camera and decoder temporaries, plus native caller stack.
    owners.add(0x4c65c0u,0x74u);
    owners.add(0x50ef10u,255*32);owners.add(0x510f30u,0x74u);
    owners.ranges.push_back({0x60000000u,0x60100000u});
    order(owners.ranges);order(owners.bindings);
    return owners;
}
}

std::unique_ptr<LocalSceneProjection> LocalSceneProjection::activate(const Cache& cache,Memory& command,
        const Memory& display,const Memory::Checkpoint& admitted) {
    auto source=native_layout(cache,command);
    const auto recipient=native_layout(cache,display);
    const auto same=[](Range a,Range b){return a.first==b.first && a.end==b.end;};
    if(source.occupied!=recipient.occupied || source.geometry_headers!=recipient.geometry_headers ||
       !std::ranges::equal(source.ranges,recipient.ranges,same) ||
       !std::ranges::equal(source.bindings,recipient.bindings,same))
        throw FormatError("Local presentation has incompatible native resource owners");
    auto projection=std::make_unique<LocalSceneProjection>(command,display,admitted,
        std::move(source.ranges),std::move(source.bindings),std::move(source.occupied));
    projection->geometry_headers_=std::move(source.geometry_headers);
    return projection;
}
bool LocalSceneProjection::admits_geometry(Word header) const {
    return std::ranges::binary_search(geometry_headers_,header);
}
} // namespace halo2
