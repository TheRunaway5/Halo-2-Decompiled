// Included once by source_runtime_memory.cpp, after the write registry.
#include "halo2/detail/source_runtime_render_fields.hpp"
#include <bit>
#if defined(__linux__)
#include <cerrno>
#include <sys/mman.h>
#endif
#include <thread>
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
#include <immintrin.h>
#endif

namespace halo2::detail {
bool SourceRuntimeRenderFields::supported(const SourceRuntimeMemory& memory,
        std::optional<const void*> permitted_word_owner) {
    if(memory.render_fields_)return false;
    auto& registry=native_write_guards();
    if(registry.reference_dispatch || dispatch_slot(registry).depth)return false;
    std::shared_lock lock(registry.mutex);
    if(registry.policies.contains(&memory))return false;
    if(const auto serial=registry.serials.find(&memory);serial!=registry.serials.end() &&
       serial->second.every_store_subscribers)return false;
    if(const auto it=registry.observers.find(&memory);it!=registry.observers.end())
        for(const auto& [key,observer]:it->second) {
            if(const auto *pages=observer.target<std::reference_wrapper<SourceRuntimeDirtyPages>>();
               pages && key==&pages->get())continue;
            if(observer.target<std::reference_wrapper<SourceRuntimeWordWatch>>() &&
               (!permitted_word_owner || (*permitted_word_owner && key==*permitted_word_owner)))continue;
            return false;
        }
    if(const auto it=registry.banks.find(&memory);it!=registry.banks.end())
        for(const auto& [key,guard]:it->second)
            if(!guard.target<PhysicalWriteGuard>())return false;
    return true;
}

struct SourceRuntimeRenderFields::Impl {
    using Position=SourceRuntimeMemory::Position;
    using Program=SourceRenderNodeProgram;
    struct Pending {
        Program::Compose compose;
        Program::Root root;
        std::size_t first;
    };
    struct NodeRange {
        SourceDirectPageIndex::Page *slot{};
        // One-based index of the other half of a physical interval.
        // Either page can restore both slots on the first access.
        unsigned begin{},end{},pending{},partner{};
    };
    struct Page {
        std::uint32_t first{},size{};
        std::byte *input{},*output{};
        // The arena can still hold unused buffers from a prior frame
        // with a different region layout. Clear exactly the bound slot.
        unsigned *binding_slot{};
        // Non-null only while an ordinary full page is reserved for
        // nodes. The owner pins this index slot through retirement.
        SourceDirectPageIndex::Page *reserved{};
        // Each private page can have one monitored descendant range.
        // Null its ordinary page entry until the range becomes readable.
        NodeRange nodes;
        // Only the frame's private copy can use this committed owner's identity.
        // Never change the shared direct page's conservative writable bit.
        std::shared_ptr<const PhysicalProtection> staged;
        // A draw may write e.g. a persistent cache token on the same
        // physical page as a temporary sphere. Track individual bytes.
        std::array<std::uint64_t,64> fields{};

        void claim(unsigned offset,unsigned length) {
            while(length) {
                const auto start=offset%64u,take=std::min(length,64u-start);
                fields[offset/64u]|=(~std::uint64_t{}>>(64u-take))<<start;
                offset+=take;length-=take;
            }
        }
        bool owns(unsigned offset,unsigned length) const noexcept {
            while(length) {
                const auto start=offset%64u,take=std::min(length,64u-start);
                const auto mask=(~std::uint64_t{}>>(64u-take))<<start;
                if((fields[offset/64u]&mask)!=mask)return false;
                offset+=take;length-=take;
            }
            return true;
        }
        void publish_scalar(Stats& stats,unsigned begin) const noexcept {
            // All writes went through the ordinary guard, dirty-page
            // and serial policies when they were made. Forward only the
            // surviving output bytes. Never restore an input preimage.
            for(unsigned offset=begin;offset<size;offset+=64u) {
                const auto mask=fields[offset/64u];
                stats.private_bytes+=std::popcount(mask);
                const auto n=std::min(size-offset,64u);
                if(reserved || mask==~std::uint64_t{} || !std::memcmp(input+offset,output+offset,n))continue;
                for(unsigned i=0;i<n;++i)if(!((mask>>i)&1u) && input[offset+i]!=output[offset+i]) {
                    input[offset+i]=output[offset+i];
                    ++stats.output_bytes;
                }
            }
        }
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
        [[gnu::target("avx2,popcnt")]]
        void publish_avx2(Stats& stats) const noexcept {
            // One field bit per byte, with the low bit naming the first
            // address in the block. Compare only complete blocks. Even an
            // unaligned region tail must end at its own backing.
            const unsigned full=size&~63u;
            for(unsigned offset=0;offset<full;offset+=64u) {
                const auto mask=fields[offset/64u];
                stats.private_bytes+=std::popcount(mask);
                if(reserved || mask==~std::uint64_t{})continue;
                const auto low=_mm256_cmpeq_epi8(
                    _mm256_loadu_si256(reinterpret_cast<const __m256i_u*>(input+offset)),
                    _mm256_loadu_si256(reinterpret_cast<const __m256i_u*>(output+offset)));
                const auto high=_mm256_cmpeq_epi8(
                    _mm256_loadu_si256(reinterpret_cast<const __m256i_u*>(input+offset+32)),
                    _mm256_loadu_si256(reinterpret_cast<const __m256i_u*>(output+offset+32)));
                const auto equal=std::uint32_t(_mm256_movemask_epi8(low)) |
                    (std::uint64_t(std::uint32_t(_mm256_movemask_epi8(high)))<<32);
                auto changed=~(mask|equal);
                stats.output_bytes+=std::popcount(changed);
                // Only distinct, retained bytes can reach the input.
                // A full vector store would overwrite private neighbors.
                while(changed) {
                    const auto i=offset+std::countr_zero(changed);
                    input[i]=output[i];
                    changed&=changed-1;
                }
            }
            if(full!=size)publish_scalar(stats,full);
        }
#endif
        void publish(Stats& stats) const noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
            static const bool vector=__builtin_cpu_supports("avx2") && __builtin_cpu_supports("popcnt") &&
                !std::getenv("HALO2_REFERENCE_SCALAR_RENDER_RETIREMENT");
            if(vector)return publish_avx2(stats);
#endif
            publish_scalar(stats,0);
        }
    };
    // Reserve a contiguous native address range per participating owner.
    // Only pages with actual fields or a spanning borrow receive bytes.
    // Retain allocation capacity between displays, never a binding.
    struct Buffer {
        // Linux can back a single private field with an entire huge page.
        // Isolate large physical projections so other owners keep their policy.
        struct Release {
            std::size_t mapped{};
            void operator()(std::byte* p) const noexcept {
#if defined(__linux__) && defined(MADV_NOHUGEPAGE)
                if(mapped) {
                    const auto saved=errno;
                    ::munmap(p,mapped);
                    errno=saved;
                    return;
                }
#endif
                delete[] p;
            }
        };
        using Storage=std::unique_ptr<std::byte[],Release>;
        Storage data{nullptr,Release{}};
        static Storage allocate(Position pos,std::size_t bytes) {
#if defined(__linux__) && defined(MADV_NOHUGEPAGE)
            const auto& region=pos->second;
            if(bytes>=2u*1024u*1024u && pos->first>=0x80000000u &&
               !((pos->first|bytes)&4095u) && !region.page_bytes &&
               region.access==SourceRuntimeMemory::Access::ReadWrite &&
               region.owner=="actual host physical allocation pages" &&
               !std::getenv("HALO2_REFERENCE_DENSE_RENDER_FIELDS")) {
                const auto saved=errno;
                auto* p=::mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
                if(p!=MAP_FAILED) {
                    if(p && ::madvise(p,bytes,MADV_NOHUGEPAGE)==0) {
                        errno=saved;
                        return Storage(static_cast<std::byte*>(p),Release{bytes});
                    }
                    ::munmap(p,bytes);
                }
                errno=saved;
            }
#else
            (void)pos;
#endif
            return Storage(new std::byte[bytes],Release{});
        }
        std::size_t capacity{};
        std::vector<unsigned> touched;
        Position binding{};
    };
    struct Arena {
        std::map<std::uint32_t,Buffer> buffers;
        std::vector<Page> pages;
        std::vector<Pending> pending;
        std::vector<Program::Child> children;
    };
    inline static thread_local std::unique_ptr<Arena> free_arena;
    SourceRuntimeMemory& memory;
    const std::thread::id executor=std::this_thread::get_id();
    std::unique_ptr<Arena> arena=free_arena?std::move(free_arena):std::make_unique<Arena>();
    // The topology guard pins bound inputs until retirement. Cache page
    // indices, never vector elements that can move as the frame grows.
    // Different allocations may also share a single partial page.
    std::array<unsigned,256> retained{};
    Buffer *recent{};
    Stats stats;
    unsigned monitored{};
    explicit Impl(SourceRuntimeMemory& m):memory(m){}

    // The high half normally belongs to the live physical owner and the
    // mounted bank together. Reject an additional retained lease, a sparse
    // owner, a foreign allocation, or an uncommitted staging callback.
    std::shared_ptr<const PhysicalProtection> node_protection(std::uint32_t at,std::size_t n,
            const SourceDirectPageIndex::Page& slot,
            const SourceDirectPageIndex::Page *next=nullptr) const noexcept {
        if(at<0x80000000u || !n || n>(next?8192u:4096u)-(at&4095u) ||
           (next && next->writable!=slot.writable))return {};
        auto owner=memory.regions_.upper_bound(at);
        if(owner==memory.regions_.begin())return {};
        const auto& [base,region]=*--owner;
        const auto& backing=region.shared;
        if(!backing || backing.use_count()!=2 || backing->lifetime_.use_count()!=1 ||
           region.page_bytes || region.access!=SourceRuntimeMemory::Access::ReadWrite ||
           std::uint64_t(at-base)+n>region.storage().size())return {};
        using namespace source_runtime_detail;
        const auto* pages=std::get_deleter<PhysicalPagesDelete>(backing->lifetime_);
        const auto* staged=backing->write_guard_.target<StagedPhysicalWriteGuard>();
        std::shared_ptr<const PhysicalProtection> protection;
        if(pages) {
            if(backing->lifetime_.get()!=region.storage().data())return {};
            protection=pages->owner(memory,base,region.storage().size());
        } else {
            // Restored physical ownership can retain the checkpoint's
            // aligned storage. The destination is set only at commit.
            if(!staged || !std::get_deleter<RestoredSnapshotDelete>(backing->lifetime_))return {};
            protection=staged->owner(memory);
        }
        if(!protection || protection->protected_in(at,std::uint64_t(at)+n))return {};
        if(staged) {
            if(slot.writable || staged->owner(memory)!=protection || !staged->committed(memory,at,n))return {};
        } else if(backing->write_guard_ || !slot.writable)return {};
        return protection;
    }

    // A two-page chain is admissible only within one pinned physical
    // region. Both windows must be completely owned, contiguous and
    // admitted by the same physical owner. Neither partial page qualifies.
    std::shared_ptr<const PhysicalProtection> pair_protection(std::uint32_t at,std::size_t n,
            const Page& a,const Page& b,const SourceDirectPageIndex::Page& sa,
            const SourceDirectPageIndex::Page& sb) const noexcept {
        const unsigned offset=at&4095u;
        const unsigned prefix=4096u-offset;
        if(at<0x80000000u || n<=prefix || n>prefix+4096u ||
           a.size!=4096u || b.size!=4096u || a.first!=(at&~4095u) || b.first!=a.first+4096u ||
           a.reserved || b.reserved || a.output+4096u!=b.output || a.input+4096u!=b.input ||
           !a.owns(offset,prefix) || !b.owns(0,unsigned(n)-prefix))return {};
        // One lookup covers both pages. The physical test checks the
        // entire half-open interval against the same backing, ownership
        // pin and permission bitmap, including the second page.
        return node_protection(at,n,sa,&sb);
    }

    void edges(Position pos,std::byte *bytes,bool active) noexcept {
        const auto base=pos->first;
        const auto& region=pos->second;
        const auto last=base+std::uint32_t(region.storage().size()-1u);
        const bool small=(base>>12)==(last>>12);
        // A partial-page entry can also serve a span into the next page.
        // Mixed owners use the checked lookup for that uncommon case.
        if(region.page_bytes || (active && !small))bytes=nullptr;
        const auto patch=[&](std::uint32_t at) {
            auto *e=const_cast<SourceRuntimeMemory::SourceSmallEntry*>(memory.small_entry(at));
            if(!e || e->found!=pos)return;
            e->readable=bytes;
            e->writable=region.access==SourceRuntimeMemory::Access::ReadWrite &&
                !(region.shared && region.shared->write_guard_)?bytes:nullptr;
        };
        if((base&4095u) || small)patch(base);
        if(!small && (last&4095u)!=4095u)patch(last);
    }
    void direct(const Page& page,std::byte *bytes) noexcept {
        if(page.size!=4096u || !memory.direct_index_)return;
        auto &block=memory.direct_index_->blocks[page.first>>22];
        if(!block)return;
        auto &slot=(*block)[(page.first>>12)&1023u];
        if(slot.bytes)slot.bytes=bytes;
    }
    Buffer& bind(Position pos) {
        const auto base=pos->first;
        if(recent && recent->binding==pos)return *recent;
        auto& b=arena->buffers[base];
        if(b.binding!=Position{}) {
            recent=&b;
            return b;
        }
        const auto size=pos->second.storage().size();
        if(b.capacity<size) {
            b.data=Buffer::allocate(pos,size);
            b.capacity=size;
        }
        b.touched.resize(((base&4095u)+size+4095u)>>12);
        memory.index_native_span(base,{b.data.get(),size});
        b.binding=pos;
        edges(pos,b.data.get(),true);
        recent=&b;
        return b;
    }
    void prepare(Page& p) noexcept {
        if(!p.reserved)return;
        std::memcpy(p.output,p.input,p.size);
        p.reserved->bytes=p.output;
        p.reserved=nullptr;
        --stats.unused_pages;
    }
    void unwatch(Page& p) noexcept {
        if(p.nodes.partner) {
            auto& partner=arena->pages[p.nodes.partner-1u];
            partner.nodes.slot->bytes=partner.output;
            partner.nodes.slot=nullptr;
        }
        p.nodes.slot->bytes=p.output;
        p.nodes.slot=nullptr;
        // A linked pair is a single chain even when touched on page two.
        --monitored;
    }
    void access(Page& p,std::uint32_t address,std::size_t n) noexcept {
        auto& range=p.nodes;
        if(!range.slot || range.end<=address || range.begin>=std::uint64_t(address)+n)return;
        if(range.pending) {
            const auto& job=arena->pending[range.pending-1u];
            const auto length=range.end-range.begin;
            const auto count=length/sizeof(Program::Matrix);
            // The first reader sees the complete private result. This
            // arithmetic uses only a sealed copy, with no memory callbacks
            // or allocations and no second write or policy notification.
            const auto& first=p.first<=range.begin?p:arena->pages[range.partner-1u];
            job.compose(job.root,std::span(arena->children).subspan(job.first,count),
                        {first.output+(range.begin-first.first),length});
            --stats.unused_chains;
            stats.unused_matrices-=count;
        } else {
            // The caller may retain the returned bytes. Never delay an
            // update behind an outstanding read or mutable alias.
            ++stats.early_accesses;
        }
        unwatch(p);
    }
    Page& page(Buffer& b,std::uint32_t address,bool reserve=false) {
        auto pos=b.binding;
        const auto base=pos->first;
        auto& index=b.touched[(address>>12)-(base>>12)];
        if(index) {
            auto& p=arena->pages[index-1];
            if(!reserve)prepare(p);
            return p;
        }
        auto source=pos->second.storage();
        const auto first=std::max(address&~4095u,base);
        const auto offset=first-base;
        const auto n=unsigned(std::min<std::size_t>(4096u-(first&4095u),source.size()-offset));
        auto& p=arena->pages.emplace_back(Page{first,n,const_cast<std::byte*>(source.data()+offset),
                                               b.data.get()+offset,&index});
        index=unsigned(arena->pages.size());
        if(reserve && n==4096u) {
            // The full writable slot proves there is no backing guard or
            // mixed commitment. Remove its read and write fast paths as
            // one operation. Partial pages retain normal eager admission.
            const auto *slot=memory.direct_page(first,n);
            if(slot && slot->writable && slot->bytes==p.input) {
                p.reserved=const_cast<SourceDirectPageIndex::Page*>(slot);
                p.reserved->bytes=nullptr;
                ++stats.reserved_pages;
                ++stats.unused_pages;
                return p;
            }
        }
        if(n==4096 && first>=0x80000000u && !pos->second.page_bytes && pos->second.shared)
            if(const auto *guard=pos->second.shared->write_guard_.target<source_runtime_detail::StagedPhysicalWriteGuard>())
                p.staged=guard->owner(memory);
        std::memcpy(p.output,p.input,n);
        direct(p,p.output);
        return p;
    }
    bool try_staged(std::uint32_t at,std::span<const std::byte> input) const noexcept {
        const auto *cache=warm_write_dispatch;
        if(!cache || cache->memory!=&memory || !cache->exclusion || !cache->physical_count ||
           !arena || !fuse_direct_stores || reference_warm_scalar_store)return false;
        const auto index=retained[(at>>12)&255u];
        if(!index)return false;
        const auto& p=arena->pages[index-1];
        if(!p.staged || p.first!=(at&~4095u) || (p.staged.get()!=cache->physical[0] &&
            (cache->physical_count!=2 || p.staged.get()!=cache->physical[1])))return false;
        // The staging callback is inert after commit. The current watch, both
        // physical guards, field claim and serial still run under the ordinary
        // epoch pin. A reservation or deferred child has no direct page.
        const auto *slot=memory.direct_page(at,input.size());
        return slot && !slot->writable && slot->bytes==p.output &&
            try_warm_store(memory,at,input,p.output+(at&4095u));
    }
    bool claim_retained(std::uint32_t address,const std::byte *destination,std::size_t n,
                        bool reserve=false) noexcept {
        if(const auto index=retained[(address>>12)&255u]) {
            auto& p=arena->pages[index-1];
            const auto offset=address-p.first;
            if(offset<p.size && n<=p.size-offset && (!destination || (!p.reserved && destination==p.output+offset))) {
                if(!reserve)prepare(p);
                ++stats.retained_writes;
                p.claim(offset,unsigned(n));
                return true;
            }
        }
        return false;
    }
    void claim(std::uint32_t address,std::size_t n,bool reserve=false) {
        if(!n || n>0x100000000ull-address)throw std::out_of_range("Invalid render field");
        ++stats.render_writes;
        if(claim_retained(address,nullptr,n,reserve))return;
        while(n) {
            auto pos=memory.locate(address);
            const auto extent=std::min(n,pos->second.storage().size()-(address-pos->first));
            if(pos->second.access!=SourceRuntimeMemory::Access::ReadWrite)
                throw std::logic_error("Read-only render field");
            validate_committed(pos,address,std::uint64_t(address)+extent);
            auto& b=bind(pos);
            auto left=extent;
            while(left) {
                auto& p=page(b,address,reserve);
                const auto count=unsigned(std::min<std::size_t>(p.size-(address-p.first),left));
                // A reservation may have commitment granularity below 4 KiB.
                // One checked field does not admit its uncommitted neighbours.
                if(!pos->second.page_bytes || pos->second.page_bytes%4096u==0)
                    retained[(address>>12)&255u]=*p.binding_slot;
                p.claim(address-p.first,count);
                address+=count;left-=count;
            }
            n-=extent;
        }
    }
    template<bool Grow>
    std::byte *lookup(Position pos,std::uint32_t address,std::size_t n) noexcept(!Grow) {
        const auto base=pos->first;
        auto *input=const_cast<std::byte*>(pos->second.storage().data())+(address-base);
        if(!n)return input;
        if(!recent || recent->binding!=pos) {
            const auto it=arena->buffers.find(base);
            if(it==arena->buffers.end() || it->second.binding==Position{})return input;
            recent=&it->second;
        }
        auto& b=*recent;
        const auto first=(address>>12)-(base>>12);
        const auto last=((address+std::uint32_t(n-1u))>>12)-(base>>12);
        bool any=b.touched[first]!=0,all=any;
        for(auto i=first+1u;i<=last && any==all;++i) {
            any|=b.touched[i]!=0;all&=b.touched[i]!=0;
        }
        if(!any)return input;
        if(!all) {
            if constexpr(!Grow)return nullptr;
            for(auto i=first;i<=last;++i)
                if(!b.touched[i])page(b,std::max(base,(base&~4095u)+i*4096u));
        }
        if(stats.unused_pages)
            for(auto i=first;i<=last;++i) {
                auto& current=arena->pages[b.touched[i]-1];
                // A topology-only borrow cannot read bytes, even from a
                // stable backing. Keep the original checked access order.
                if constexpr(Grow)prepare(current);
                else if(current.reserved)return nullptr;
            }
        if(monitored)
            for(auto i=first;i<=last;++i)access(arena->pages[b.touched[i]-1],address,n);
        return b.data.get()+(address-base);
    }
    void release() noexcept {
        if(executor!=std::this_thread::get_id())std::terminate();
        stats.pages=arena->pages.size();
        for(const auto& p:arena->pages) {
            p.publish(stats);
            if(p.reserved)p.reserved->bytes=p.input;
            else if(p.nodes.slot)p.nodes.slot->bytes=p.input;
            else direct(p,p.input);
            *p.binding_slot=0;
        }
        arena->pages.clear();
        arena->pending.clear();
        arena->children.clear();
        for(auto it=arena->buffers.begin();it!=arena->buffers.end();) {
            auto& b=it->second;
            if(b.binding==Position{}){it=arena->buffers.erase(it);continue;}
            edges(b.binding,const_cast<std::byte*>(b.binding->second.storage().data()),false);
            memory.native_regions_.erase(reinterpret_cast<std::uintptr_t>(b.data.get()));
            b.binding={};++it;
        }
        free_arena=std::move(arena);
    }
};
SourceRuntimeRenderFields::SourceRuntimeRenderFields(SourceRuntimeMemory& m)
    :impl_(std::make_unique<Impl>(m)) {
    if(!supported(m))throw std::logic_error("Render fields require an unobserved display bank");
    source_runtime_register_topology_guard(m,this,[this](auto at,auto bytes) {
        if(!bytes)throw std::logic_error("Cannot replace a live render bank");
        for(const auto& [base,b]:impl_->arena->buffers)
            if(b.binding!=Impl::Position{} && std::uint64_t(at)+bytes>base &&
               std::uint64_t(base)+b.binding->second.storage().size()>at)
                throw std::logic_error("Cannot replace a live render field");
    });
    m.render_fields_=this;
}
SourceRuntimeRenderFields::SourceRuntimeRenderFields(SourceRuntimeMemory& m,
        std::span<const NodeClaim> nodes,std::span<const std::uint16_t> order)
    :SourceRuntimeRenderFields(m) {
    // No private pointer is exposed between claims. BF0C0 uses one
    // 32-bit mask word per group of nodes, including the root. Longer
    // bipeds have real readers during the recursive attachment rebuild.
    // For those larger banks retain the original fresh-page rule.
    constexpr auto one_mask=32u*sizeof(SourceRenderNodeProgram::Matrix);
    for(const auto index:order) {
        if(index>=nodes.size())throw std::out_of_range("Invalid initial node claim");
        const auto& row=nodes[index];
        switch(row.mode) {
            case NodeClaim::Mode::ordinary:claim(row.nodes,row.bytes);break;
            case NodeClaim::Mode::reserve:reserve_nodes(row.nodes,row.bytes);break;
            case NodeClaim::Mode::watch:admit_node_output(row.nodes,row.bytes,row.bytes<=one_mask);break;
            default:throw std::invalid_argument("Invalid initial node claim mode");
        }
    }
}
SourceRuntimeRenderFields::~SourceRuntimeRenderFields(){finish();}
void SourceRuntimeRenderFields::claim(std::uint32_t at,std::size_t n) {
    if(!impl_->arena)throw std::logic_error("Render fields have retired");
    impl_->claim(at,n);
}
void SourceRuntimeRenderFields::reserve_nodes(std::uint32_t at,std::size_t n) {
    if(!impl_->arena)throw std::logic_error("Render fields have retired");
    impl_->claim(at,n,true);
}
void SourceRuntimeRenderFields::claim_node_output(std::uint32_t at,std::size_t n) {
    admit_node_output(at,n,false);
}
void SourceRuntimeRenderFields::admit_node_output(std::uint32_t at,std::size_t n,bool initial) {
    if(!impl_->arena)throw std::logic_error("Render fields have retired");
    auto& frame=*impl_;
    const auto first=frame.arena->pages.size();
    frame.claim(at,n);
    constexpr auto stride=sizeof(SourceRenderNodeProgram::Matrix);
    const bool physical=at>=0x80000000u;
    if(n<2u*stride || n%stride || n>UINT32_MAX-at || (!physical && std::uint64_t(at)+n>0x80000000u) ||
       (at<0x60100000u && std::uint64_t(at)+n>0x60000000u))return;
    const auto begin=at+std::uint32_t(stride),end=at+std::uint32_t(n);
    if((begin>>12)!=((end-1u)>>12)) {
        // Reserve both slots as a single range only during the closed
        // initial batch, including the original root on the first page.
        if(!initial || !physical || (at>>12)!=(begin>>12) ||
           (at>>12)+1u!=((end-1u)>>12))return;
        const auto ai=frame.retained[(begin>>12)&255u],bi=frame.retained[((end-1u)>>12)&255u];
        if(!ai || !bi || ai==bi)return;
        auto& a=frame.arena->pages[ai-1u];
        auto& b=frame.arena->pages[bi-1u];
        if(a.nodes.slot || b.nodes.slot || frame.memory.small_entry(begin) ||
           frame.memory.small_entry(end-1u))return;
        const auto *sa=frame.memory.direct_page(begin,1),*sb=frame.memory.direct_page(end-1u,1);
        if(!sa || !sb || sa->bytes!=a.output || sb->bytes!=b.output ||
           !frame.pair_protection(at,n,a,b,*sa,*sb))return;
        a.nodes={const_cast<SourceDirectPageIndex::Page*>(sa),begin,end,0,bi};
        b.nodes={const_cast<SourceDirectPageIndex::Page*>(sb),begin,end,0,ai};
        a.nodes.slot->bytes=b.nodes.slot->bytes=nullptr;
        ++frame.monitored;
        ++frame.stats.watched_chains;
        return;
    }
    // A generic claim may follow an arbitrary borrower. Only the closed
    // constructor can address an earlier page, with no prior reader.
    const auto retained=frame.retained[(begin>>12)&255u];
    if(initial && !retained)return;
    const auto limit=initial?std::size_t(retained):frame.arena->pages.size();
    for(std::size_t i=initial?limit-1u:first;i<limit;++i) {
        auto& page=frame.arena->pages[i];
        if(page.size!=4096u || page.first!=(begin&~4095u) || page.reserved || page.nodes.slot)continue;
        if(frame.memory.small_entry(begin))return;
        const auto *slot=frame.memory.direct_page(begin,end-begin);
        if(!slot || slot->bytes!=page.output)return;
        if(physical) {
            if(!frame.node_protection(at,n,*slot))return;
        } else {
            // restore() owns fresh private bytes through a shared_ptr even
            // when no external backing exists. Accept only its private
            // allocation, before any platform lease, guard or other owner.
            const auto& backing=frame.memory.locate(begin)->second.shared;
            if(!slot->writable || (backing && (backing.use_count()!=1 || backing->write_guard_ ||
               backing->lifetime_.use_count()!=1 ||
               !std::get_deleter<RestoredSnapshotDelete>(backing->lifetime_))))return;
        }
        page.nodes={const_cast<SourceDirectPageIndex::Page*>(slot),begin,end,0};
        page.nodes.slot->bytes=nullptr;
        ++frame.monitored;
        ++frame.stats.watched_chains;
        return;
    }
}
void SourceRuntimeRenderFields::end_node_claims() noexcept {
    auto& frame=*impl_;
    if(!frame.arena || !frame.monitored)return;
    for(auto& page:frame.arena->pages)
        if(page.nodes.slot && !page.nodes.pending)frame.unwatch(page);
}
unsigned SourceRuntimeRenderFields::open_node_output(SourceRuntimeMemory& memory,
        std::uint32_t at,std::size_t n) noexcept {
    constexpr auto stride=sizeof(SourceRenderNodeProgram::Matrix);
    if(!memory.render_fields_ || n<2u*stride || n>UINT32_MAX-at)return 0;
    auto& frame=*memory.render_fields_->impl_;
    if(!frame.monitored || frame.executor!=std::this_thread::get_id())return 0;
    const auto begin=at+std::uint32_t(stride);
    const auto index=frame.retained[(begin>>12)&255u];
    if(!index)return 0;
    auto& page=frame.arena->pages[index-1u];
    const auto& range=page.nodes;
    if(!range.slot || range.pending || range.begin!=begin || range.end!=at+n)return 0;
    // From here until submission only the original window preflight and
    // private input checks may use this output. A declined publication
    // leaves exactly the original writable destination in place.
    frame.unwatch(page);
    return index;
}
bool SourceRuntimeRenderFields::submit_node_output(SourceRuntimeMemory& memory,unsigned index,
        SourceRuntimeNativeWriteWindow& writes,SourceRenderNodeProgram::Compose compose,
        const SourceRenderNodeProgram::Root& root,std::span<const SourceRenderNodeProgram::Child> children) noexcept {
    if(!memory.render_fields_ || !index || !compose || children.empty() ||
       children.size()>SourceRenderNodeProgram::max_children || !writes || writes.writes_ ||
       writes.blocks_[1].bytes)return false;
    auto& frame=*memory.render_fields_->impl_;
    if(frame.executor!=std::this_thread::get_id() || index>frame.arena->pages.size())return false;
    auto& page=frame.arena->pages[index-1u];
    const auto& output=writes.blocks_[0];
    auto& range=page.nodes;
    constexpr auto stride=sizeof(SourceRenderNodeProgram::Matrix);
    const auto size=children.size()*stride;
    if(range.slot || range.pending || range.begin!=output.base+stride ||
       range.end!=range.begin+size || output.last+1u!=size+stride ||
       output.bytes+stride!=page.output+(range.begin-page.first) ||
       (!range.partner && !page.owns(range.begin-page.first,unsigned(size))))return false;
    const auto *slot=memory.direct_page(range.begin,range.partner?1u:size);
    const SourceDirectPageIndex::Page *second=nullptr;
    if(!slot || slot->bytes!=page.output)return false;
    if(output.base>=0x80000000u) {
        // The real placement window must hold this exact physical pin.
        // Check again after the watch, including guards or aliases that
        // changed between the claim and the first attempted publication.
        std::shared_ptr<const PhysicalProtection> protection;
        if(range.partner) {
            const auto& b=frame.arena->pages[range.partner-1u];
            if(b.nodes.partner!=index || b.nodes.slot || b.nodes.pending ||
               b.nodes.begin!=range.begin || b.nodes.end!=range.end)return false;
            second=memory.direct_page(range.end-1u,1);
            if(!second || second->bytes!=b.output)return false;
            protection=frame.pair_protection(output.base,size+stride,page,b,*slot,*second);
        } else protection=frame.node_protection(output.base,size+stride,*slot);
        if(!protection)return false;
        try {
            auto& registry=native_write_guards();
            std::shared_lock lock(registry.mutex);
            const auto current=registry.policies.find(&memory);
            if(current==registry.policies.end() || current->second.held!=&writes.lease_ ||
               std::none_of(current->second.physical.begin(),current->second.physical.end(),
                   [&](const auto& pin){return pin.owns_lock() && pin.mutex()==&protection->mutex;}))
                return false;
        } catch(...) {return false;}
    } else if(!slot->writable)return false;
    auto& arena=*frame.arena;
    const auto first=arena.children.size();
    try {
        arena.children.insert(arena.children.end(),children.begin(),children.end());
        arena.pending.push_back({compose,root,first});
    } catch(...) {
        arena.children.resize(first);
        return false;
    }
    // The admitted, private destination has already received its dirty
    // registration and write permission from this exact window. Its
    // logical stores become visible together at the call boundary.
    range.pending=unsigned(arena.pending.size());
    range.slot=const_cast<SourceDirectPageIndex::Page*>(slot);
    range.slot->bytes=nullptr;
    if(second) {
        auto& other=arena.pages[range.partner-1u].nodes;
        other.pending=range.pending;
        other.slot=const_cast<SourceDirectPageIndex::Page*>(second);
        other.slot->bytes=nullptr;
    }
    ++frame.monitored;
    writes.writes_=SourceRenderNodeProgram::stores_per_child*children.size();
    ++frame.stats.delayed_chains;
    ++frame.stats.unused_chains;
    frame.stats.delayed_matrices+=children.size();
    frame.stats.unused_matrices+=children.size();
    return true;
}
SourceRenderNodeExtent SourceRuntimeRenderFields::pending_node_extent(
        const SourceRuntimeMemory& memory,SourceRuntimeNativeWriteRange range) noexcept {
    const auto [at,n]=range;
    constexpr auto stride=sizeof(SourceRenderNodeProgram::Matrix);
    if(!memory.render_fields_ || at<0x80000000u || n<2u*stride || n>8192u-(at&4095u) ||
       n>UINT32_MAX-at)return {};
    const auto& frame=*memory.render_fields_->impl_;
    if(!frame.monitored || frame.executor!=std::this_thread::get_id())return {};
    static const bool reference=std::getenv("HALO2_REFERENCE_PENDING_NODE_EXTENTS")!=nullptr;
    if(reference)return {};
    // Pending slots are never exposed by direct_page. Only the exact
    // complete matrix bank in this private generation can be used here.
    auto owner=memory.regions_.upper_bound(at);
    if(owner==memory.regions_.begin())return {};
    --owner;
    const auto found=frame.arena->buffers.find(owner->first);
    if(found==frame.arena->buffers.end() || found->second.binding!=owner)return {};
    const auto& touched=found->second.touched;
    const auto index=(at>>12)-(owner->first>>12);
    if(index>=touched.size() || !touched[index])return {};
    const auto& page=frame.arena->pages[touched[index]-1u];
    const auto& nodes=page.nodes;
    if(!nodes.slot || nodes.slot->bytes || !nodes.pending || nodes.begin!=at+stride ||
       nodes.end!=at+n)return {};
    if(nodes.partner) {
        // Exact held range only. A reservation, materialized neighbor,
        // changed physical ownership or partial span must take a real view.
        if(index+1u>=touched.size() || touched[index+1u]!=nodes.partner)return {};
        const auto& other=frame.arena->pages[nodes.partner-1u];
        const auto& peer=other.nodes;
        if(!peer.slot || peer.slot->bytes || peer.partner!=touched[index] ||
           peer.pending!=nodes.pending || peer.begin!=nodes.begin || peer.end!=nodes.end ||
           !frame.pair_protection(at,n,page,other,*nodes.slot,*peer.slot))return {};
    } else if(n>4096u-(at&4095u) || !page.owns(at-page.first,unsigned(n)) ||
              !frame.node_protection(at,n,*nodes.slot))return {};
    return {page.output+(at-page.first),n};
}
void SourceRuntimeRenderFields::with_node_input(SourceRuntimeMemory& memory,
        SourceRuntimeNativeWriteRange range,const SourceRuntimeNativeWriteLease& lease,
        const std::function<void()>& build) {
    // The renderer substitutes immutable input for two temporary writes.
    // Keep both real guard and observer dispatches, including on unwinding.
    // Recheck after the draw: a read, new lease or changed permission may
    // have consumed or invalidated the original deferred destination.
    const auto notify=[&]{
        const auto [at,n]=range;
        if(lease && pending_node_extent(memory,range)) {
            auto& registry=native_write_guards();
            std::shared_lock lock(registry.mutex);
            const auto current=registry.policies.find(&memory);
            if(current!=registry.policies.end() && current->second.held==&lease) {
                lock.unlock();
                source_runtime_validate_write(memory,at,n);
                const auto& backing=memory.locate(at)->second.shared;
                if(backing->write_guard_)backing->write_guard_(at,n);
                return;
            }
        }
        (void)memory.mutable_view(at,n);
    };
    notify();
    try {build();}
    catch(...) {notify();throw;}
    notify();
}
bool SourceRuntimeRenderFields::owns(const SourceRuntimeMemory& m,std::uint32_t at,std::size_t n) noexcept {
    if(!m.render_fields_ || !n || n>0x100000000ull-at)return false;
    const auto& arena=*m.render_fields_->impl_->arena;
    // The reusable arena can still have an unused buffer for an older
    // region inside this one. Resolve the current allocation first.
    auto owner=m.regions_.upper_bound(at);
    if(owner==m.regions_.begin())return false;
    const auto pos=arena.buffers.find((--owner)->first);
    if(pos==arena.buffers.end())return false;
    const auto& [base,buffer]=*pos;
    if(buffer.binding==Impl::Position{})return false;
    const auto begin=(at>>12)-(base>>12);
    const auto end=unsigned((std::uint64_t(at)+n-1)>>12)-(base>>12);
    if(end>=buffer.touched.size())return false;
    for(auto i=begin;i<=end;++i) {
        const auto index=buffer.touched[i];
        if(!index)return false;
        const auto &page=arena.pages[index-1];
        const auto offset=at-page.first;
        if(offset>=page.size)return false;
        const auto take=unsigned(std::min<std::size_t>(page.size-offset,n));
        if(!page.owns(offset,take))return false;
        at+=take;n-=take;
    }
    return n==0;
}
bool SourceRuntimeRenderFields::prepare_owned(SourceRuntimeMemory& m,std::uint32_t at,std::size_t n) noexcept {
    if(!owns(m,at,n))return false;
    auto& frame=*m.render_fields_->impl_;
    if(frame.executor!=std::this_thread::get_id())return false;
    if(frame.stats.unused_pages) {
        // owns() proved every page belongs to this active region. No new
        // binding, allocation, registry dispatch or write is needed.
        const auto& buffers=frame.arena->buffers;
        const auto owner=std::prev(m.regions_.upper_bound(at));
        const auto& buffer=buffers.find(owner->first)->second;
        const auto begin=(at>>12)-(owner->first>>12);
        const auto end=unsigned((std::uint64_t(at)+n-1)>>12)-(owner->first>>12);
        for(auto i=begin;i<=end;++i)frame.prepare(frame.arena->pages[buffer.touched[i]-1]);
    }
    return true;
}
std::size_t SourceRuntimeRenderFields::private_page_count(const SourceRuntimeMemory& m) noexcept {
    // Pages are appended by page() and cleared together at retirement.
    return m.render_fields_ ? m.render_fields_->impl_->arena->pages.size() : 0u;
}
bool SourceRuntimeRenderFields::active_on(const SourceRuntimeMemory& m,const SourceRuntimeRenderFields *fields) noexcept {
    return fields && m.render_fields_==fields && fields->impl_->executor==std::this_thread::get_id();
}
void SourceRuntimeRenderFields::record_direct(SourceRuntimeMemory& m,std::size_t stores) noexcept {
    if(m.render_fields_)m.render_fields_->impl_->stats.render_writes+=stores;
}
bool SourceRuntimeRenderFields::claim_retained(std::uint32_t at,const std::byte *destination,std::size_t n) noexcept {
    if(!impl_->arena || !destination || !n || !impl_->claim_retained(at,destination,n))return false;
    ++impl_->stats.render_writes;
    ++impl_->stats.pinned_writes;
    return true;
}
bool SourceRuntimeRenderFields::claim_nodes(std::span<const SourceRuntimeNativeWriteRange> rows,
                                            std::span<const std::byte> destination) noexcept {
    // A retained slot can have been displaced by another page. Neither
    // allocate nor realize a reservation as a side effect of admission.
    const auto at=rows.front().address;
    const auto slot=impl_->retained[(at>>12)&255u];
    if(!slot || !impl_->arena || slot>impl_->arena->pages.size())return false;
    auto &page=impl_->arena->pages[slot-1];
    const auto offset=at-page.first;
    if(page.reserved || offset>=page.size || destination.size()>page.size-offset ||
       page.output+offset!=destination.data())return false;
    for(const auto &[address,n]:rows) {
        page.claim(address-page.first,unsigned(n));
        ++impl_->stats.retained_writes;
        ++impl_->stats.pinned_writes;
        // Each selected row is fully overwritten first by 144CF0 and
        // then by 145560, exactly twenty ordered writes in total.
        impl_->stats.render_writes+=20*(n/52);
    }
    return true;
}
SourceRuntimeRenderFields::Stats SourceRuntimeRenderFields::finish() noexcept {
    if(impl_->arena) {
        impl_->release();
        impl_->memory.render_fields_=nullptr;
        source_runtime_unregister_topology_guard(impl_->memory,this);
    }
    return impl_->stats;
}
} // namespace halo2::detail

namespace halo2 {
std::byte *SourceRuntimeMemory::field_bytes(Position pos,std::uint32_t at,std::size_t n) const {
    if(render_fields_)return render_fields_->impl_->lookup<true>(pos,at,n);
    return const_cast<std::byte*>(pos->second.storage().data())+(at-pos->first);
}
std::byte *SourceRuntimeMemory::try_field_bytes(Position pos,std::uint32_t at,std::size_t n) const noexcept {
    if(render_fields_)return render_fields_->impl_->lookup<false>(pos,at,n);
    return const_cast<std::byte*>(pos->second.storage().data())+(at-pos->first);
}
}
