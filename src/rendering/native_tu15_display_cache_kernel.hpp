#pragma once

#include "rendering/native_tu15_display_cache.hpp"
#include "rendering/native_tu15_display_residency.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_bitmap_bias.hpp"
#include "physics/runtime/native_tu15_partition_temporary_abi.hpp"
#include "physics/runtime/native_tu15_resource_busy_abi.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/source_texture_schedule_tu15.hpp"
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_display_cache {
using Word = std::uint32_t;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
struct ClockAccess {
    static Window writes(const Owner& owner,std::span<const Range> ranges) {
        return SourceTextureScheduleTu15::cache_window(owner.bank,ranges,owner.serial,std::array{owner.receipts});
    }
};
using View = std::span<const std::byte>;
using native_physical_pressure_detail::bitmap_bias;
using native_physical_pressure_detail::retry_report;
using native_physical_pressure_detail::cache_manager;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

struct Counters {
    std::uint64_t cleanups{}, pressure{}, slots{}, counted{}, stores{}, queued{}, busy{}, refused{}, checks{}, clears{};
    ~Counters() {
        if (cleanups || pressure || queued || busy || refused)
            std::fprintf(stderr,"Native display cache: cleanups=%llu pressure=%llu slots=%llu counted=%llu "
                "stores=%llu queued=%llu busy=%llu refused=%llu checks=%llu clears=%llu\n",
                (unsigned long long)cleanups,(unsigned long long)pressure,(unsigned long long)slots,
                (unsigned long long)counted,(unsigned long long)stores,(unsigned long long)queued,
                (unsigned long long)busy,(unsigned long long)refused,
                (unsigned long long)checks,(unsigned long long)clears);
    }
};
inline Counters* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    thread_local Counters count;
    return &count;
}

struct Pool {
    std::byte name[0x24];
    Word stride;
    std::uint8_t reserved, enabled;
    std::byte metadata[14];
    std::int32_t end;
    Word state[2], rows, occupancy;
};
struct Manager {
    std::byte name[0x24];
    Word check_busy, reserved, priority, capacity, unused, epoch;
    std::byte metadata[0x28];
    Word pool;
};
struct Page {
    std::uint16_t salt, flags;
    Word size;
    std::byte metadata[12];
    Word epoch;
};
static_assert(offsetof(Pool,enabled)==0x29 && offsetof(Pool,end)==0x38 &&
              offsetof(Pool,rows)==0x44 && offsetof(Pool,occupancy)==0x48);
static_assert(offsetof(Manager,priority)==0x2c && offsetof(Manager,capacity)==0x30 &&
              offsetof(Manager,epoch)==0x38 && offsetof(Manager,pool)==0x64);
static_assert(offsetof(Page,size)==4 && offsetof(Page,epoch)==0x14);

inline bool overlaps(Word p, std::size_t n, Range r) {
    return p<std::uint64_t(r.address)+r.bytes && r.address<std::uint64_t(p)+n;
}
template<class T> T field(View bytes,std::size_t offset=0) {
    T result;
    std::memcpy(&result,bytes.data()+offset,sizeof(T));
    return result;
}

// No callback, rebind or write is possible between preflight and commit.
// A row overlapping scratch would see an intermediate save, so decline it.
struct Inputs {
    const Owner& owner;
    Range scratch;
    bool valid=true;
    View borrow(Word at,std::size_t size) {
        if (!valid || !size || size>0x100000000ull-at || overlaps(at,size,scratch)) {
            valid=false;
            return {};
        }
        if (auto data=owner.bank.try_read_view(at,size)) return *data;
        valid=false;
        return {};
    }
    template<class T=Word> T load(Word at) {
        const auto bytes=borrow(at,sizeof(T));
        return valid ? field<T>(bytes) : T{};
    }
};

inline bool eligible(const Owner& owner,const State& s,Word top,Word depth) {
    const auto* policy=s.live_instruction_cursor();
    return policy && policy->position==&owner.cursor && State::has_literal_service_sites(*policy) &&
        !s.observe && !s.active_mmx && &s.memory==&owner.bank &&
        native_partition_temporary_detail::admitted(s) && !(top&3u) &&
        owner.low<=top && depth<=top-owner.low && top<=owner.high &&
        owner.unwatched && owner.unwatched(owner.receipts,top-depth,depth);
}
template<class T> void store(Window& out,Word at,T value) {
    if (!out.store(at,std::as_bytes(std::span(&value,1)))) std::terminate();
}

// A TU1.5 datum handle has a 16-bit index. Resolve the occupancy once,
// walk set bits in original index order, and ignore padding in the last word.
struct Occupancy {
    View bits;
    Word end{};
    bool bind(Inputs& input,const Pool& table) {
        if (table.end<=0) return true;
        end=Word(table.end);
        if (end>0x10000u) return false;
        bits=input.borrow(table.occupancy,((end+31u)/32u)*sizeof(Word));
        return input.valid;
    }
    template<class Visit> bool each(Visit visit) const {
        for (Word base=0;base<end;base+=32) {
            auto mask=field<Word>(bits,base/8);
            if (end-base<32) mask&=(1u<<(end-base))-1;
            while (mask) {
                const auto index=base+Word(std::countr_zero(mask));
                if (!visit(index)) return false;
                mask&=mask-1;
            }
        }
        return true;
    }
};

inline bool refused(Counters* count) {
    if (count) ++count->refused;
    return false;
}

// 12F115 -> 12EF60 -> 16EA60. An empty queue has no bitmap or deletion
// callbacks. A single queued slot returns to the full cleanup before any
// register or stack change, preserving the five-entry limit and callbacks.
inline bool cleanup(const Owner& owner,State& s) {
    constexpr Word depth=56;
    auto* count=counters();
    auto& g=s.gp;
    const Word top=g[esp];
    if (!eligible(owner,s,top,depth)) return refused(count);
    Inputs input{owner,{top-depth,depth}};
    const Word pool=input.load(0x4f2d28u);
    const auto table=input.load<Pool>(pool);
    const bool drain=table.enabled && input.load<std::int32_t>(0x4ef1c0u)<=25;
    Occupancy queue;
    if (!input.valid || (drain && !queue.bind(input,table))) return refused(count);
    if (!queue.each([](Word){return false;})) {
        if (count) ++count->queued;
        return false;
    }
    auto out=ClockAccess::writes(owner,std::span(&input.scratch,1));
    if (!out) return refused(count);
    // These are caller-visible stack residues only. No argument or saved
    // register is recovered from this storage.
    store(out,top-4,0x12f11au);
    store(out,top-28,g[ebp]);
    if (drain) {
        store(out,top-32,g[ebx]);
        store(out,top-36,g[esi]);
        store(out,top-24,0u);
        store(out,top-40,g[edi]);
        store(out,top-44,0x12ef9au);
        store(out,top-48,g[edi]);
        if (queue.end) {
            store(out,top-52,g[esi]);
            store(out,top-56,g[ebx]);
        }
        g[eax]=~Word{};
        g[ecx]=queue.end ? (queue.end-1)/32 : pool;
        g[edx]=queue.end;
    } else g[eax]=(g[eax]&0xffffff00u)|table.enabled;
    s.flags.plus(top-24,20,4);
    owner.cursor=0x12f034u;
    if (count) {++count->cleanups; count->stores+=out.writes();}
    return true;
}

// The rate controller reads fixed threshold constants and two live fields.
// Resolve these once rather than re-translating them for every comparison.
struct BiasInput {
    static constexpr Word first=0x46a0ccu;
    static constexpr std::array addresses{first,0x46a11cu,0x46a12cu,0x46a140u,
                                          0x46a18cu,0x46a22cu,0x46a2bcu,0x46a444u};
    std::array<Word,addresses.size()> thresholds;
    Word lower{}, current{};
    std::uint8_t enabled{}, retry{};
    void load(Inputs& input,bool active) {
        enabled=input.load<std::uint8_t>(0x474da1u);
        if (!enabled || !active) return;
        // These constants can belong to separate immutable image regions.
        // None of the bytes between them are inputs to the TU1.5 calculation.
        for (std::size_t i=0;i<addresses.size();++i)
            thresholds[i]=input.load(addresses[i]);
        lower=input.load(0x456914u);
        retry=input.load<std::uint8_t>(retry_report);
        current=input.load(bitmap_bias);
    }
};
struct BiasAccess {
    const BiasInput& in;
    Window& window;
    Word read(Word,Word at,unsigned=4) const {
        switch (at) {
        case 0x474da1u: return in.enabled;
        case retry_report: return in.retry;
        case bitmap_bias: return in.current;
        case 0x456914u: return in.lower;
        default:
            for (std::size_t i=0;i<BiasInput::addresses.size();++i)
                if (at==BiasInput::addresses[i]) return in.thresholds[i];
            std::terminate();
        }
    }
    void write(Word,Word at,Word value) const {store(window,at,value);}
};

struct Residents {
    Occupancy slots;
    View rows;
    Word stride{}, bitmap{},base{};
    bool bind(Inputs& input,const Manager& manager) {
        const auto pool=input.load<Pool>(manager.pool);
        if (!input.valid || !slots.bind(input,pool)) return false;
        if (!slots.end) return true;
        stride=pool.stride;
        bitmap=pool.occupancy;
        base=pool.rows;
        if (stride<sizeof(Page)) return false;
        const auto extent=std::uint64_t(stride)*(slots.end-1)+sizeof(Page);
        if (extent>0x100000000ull-pool.rows) return false;
        rows=input.borrow(pool.rows,std::size_t(extent));
        return input.valid;
    }
    Page page(Word index) const {return field<Page>(rows,std::size_t(index)*stride);}
    // Five frames including 32-bit wrap, followed by an unsigned comparison.
    static Word deadline(Page p) {return p.epoch+5u;}
    bool prepare(Inputs& input,const Manager& manager,const State& s,PageChecks& checks) const {
        if (!manager.check_busy) return true;
        return slots.each([&](Word i) {
            const auto row=page(i);
            if (deadline(row)>=manager.epoch) return true;
            static const bool reference=std::getenv("HALO2_REFERENCE_RESOURCE_BUSY")!=nullptr;
            if (reference || manager.check_busy!=0x12fcb0u || !Services::current ||
                Services::current->runtime!=&s.services) return false;
            return checks.check(input,i,(Word(row.salt)<<16)|i);
        });
    }
    Word count_pages(State& s,Window& out,Word top,const Manager& manager,
                     const PageChecks& checks,Counters* count) const {
        auto& g=s.gp;
        Word total=0, next=0;
        std::size_t done=0;
        slots.each([&](Word i) {
            const auto row=page(i);
            g[ecx]=(Word(row.salt)<<16)|i;
            g[edx]=deadline(row);
            bool included=g[edx]>=manager.epoch;
            if (done<checks.count && checks.results[done].slot==i) {
                const auto& result=checks.results[done++];
                // Count the same operations as the individual page and
                // resource owners. Preflight can still decline the sweep.
                auto& activity=native_resource_busy_detail::activity();
                ++activity.callbacks;
                store(out,top-44,g[ecx]);
                store(out,top-48,0x1404b8u);
                if (result.resource) {
                    ++activity.queries;
                    store(out,top-52,0x12fcfau);
                    store(out,top-56,manager.pool);
                    if (result.counter) store(out,top-60,base+i*stride);
                    if (result.clear) {
                        store(out,result.clear,0u);
                        if (count) ++count->clears;
                    }
                }
                g[ecx]=result.ecx;
                g[edx]=result.edx;
                included=result.counted;
                if (count) ++count->checks;
            }
            if (included) {
                total+=row.size;
                g[ecx]=total;
                store(out,top-20,total);
                if (count) ++count->counted;
            }
            next=i+1;
            if (count) ++count->slots;
            return true;
        });
        // When the last occupied row precedes the high-water mark, the
        // exhausted bitmap scan leaves its final word index in ECX.
        if (next<slots.end) {
            g[ecx]=(slots.end-1)/32;
            g[edx]=bitmap;
        }
        return total;
    }
};

// 12F13B -> 12EDF0 -> 140430. Only the exact bound cache child may
// bypass dispatch. Other callbacks can edit or replace the table.
inline bool pressure(const Owner& owner,State& s) {
    constexpr Word depth=60;
    auto* count=counters();
    auto& g=s.gp;
    const Word top=g[esp];
    if (!eligible(owner,s,top,depth)) return refused(count);
    Inputs input{owner,{top-depth,depth}};
    const auto address=input.load(cache_manager);
    const auto manager=input.load<Manager>(address);
    const auto priority=address+Word(offsetof(Manager,priority));
    if (!input.valid || !owner.unwatched(owner.receipts,priority,4) ||
        !owner.unwatched(owner.receipts,retry_report,1) ||
        !owner.unwatched(owner.receipts,bitmap_bias,4) ||
        overlaps(priority,4,{retry_report,6}) || overlaps(priority,4,{0x474da1u,1}) ||
        overlaps(priority,4,{BiasInput::first,0x46a448u-BiasInput::first}) ||
        overlaps(priority,4,{0x456914u,4})) return refused(count);

    const auto capacity=std::bit_cast<std::int32_t>(manager.capacity);
    Residents pages;
    if (capacity>0 && !pages.bind(input,manager)) return refused(count);
    PageChecks checks;
    if (!pages.prepare(input,manager,s,checks)) {
        if (count) ++count->busy;
        return false;
    }
    BiasInput bias;
    bias.load(input,capacity>0);
    if (!input.valid) return refused(count);

    // Only the actual stack footprint may be marked dirty. No service can
    // run until the clock's write window closes.
    Word used=capacity>0 ? 40u : 12u;
    for (std::size_t i=0;i<checks.count;++i) {
        const auto& row=checks.results[i];
        used=std::max(used,row.counter ? 60u : row.resource ? 56u : 48u);
    }
    const Range fences{checks.low,checks.high ? checks.high-checks.low : 0u};
    if (checks.high && (!owner.unwatched(owner.receipts,fences.address,fences.bytes) ||
        overlaps(address,sizeof(Manager),fences) || overlaps(top-depth,depth,fences) ||
        overlaps(manager.pool,sizeof(Pool),fences) || overlaps(pages.bitmap,pages.slots.bits.size(),fences) ||
        overlaps(pages.base,pages.rows.size(),fences) || overlaps(0x4f2d24u,0x38u,fences) ||
        overlaps(0x474da1u,1,fences) || overlaps(0x456914u,4,fences) ||
        overlaps(BiasInput::first,0x46a448u-BiasInput::first,fences))) return refused(count);
    // The retry byte and the floating-point bias can be separately
    // mounted. The padding between them is never a TU1.5 output.
    const std::array ranges{Range{top-used,used},Range{priority,4},Range{retry_report,1},
                            Range{bitmap_bias,4},fences};
    auto out=ClockAccess::writes(owner,std::span(ranges).first(checks.high?5u:4u));
    if (!out) return refused(count);
    store(out,top-4,0x12f140u);
    store(out,top-8,g[ebx]);
    store(out,top-12,g[esi]);
    s.xmm[0]=s.xmm[1]=_mm_setzero_ps();
    if (capacity>0) {
        store(out,top-16,5u);
        store(out,top-20,address);
        store(out,top-24,0x12ee0eu);
        store(out,top-28,0u);
        store(out,top-32,g[ebp]);
        store(out,top-36,manager.capacity);
        store(out,top-40,g[edi]);
        store(out,top-20,0u);
        const auto total=pages.count_pages(s,out,top,manager,checks,count);
        const auto used=_mm_cvtsi32_ss(s.xmm[0],std::bit_cast<std::int32_t>(total));
        const auto available=_mm_cvtsi32_ss(s.xmm[1],capacity);
        s.xmm[0]=_mm_div_ss(used,available);
    }
    g[eax]=address;
    store(out,priority,2u);
    BiasAccess access{bias,out};
    constexpr Word zero=0;
    native_physical_pressure_detail::BitmapBias<State,BiasAccess>{s,access,manager.capacity,zero}.publish_bias();
    store(out,retry_report,std::uint8_t{});
    owner.cursor=0x12ef04u;
    if (count) {++count->pressure; count->stores+=out.writes();}
    return true;
}

class Scope final {
    const Services* previous_=Services::current;
    const Services services_;
public:
    explicit Scope(const Owner& owner,const SourcePhysicsContactRuntimeServices* runtime=nullptr)
        :services_{owner,cleanup,pressure,runtime} {
        static const bool reference=std::getenv("HALO2_REFERENCE_DISPLAY_CACHE")!=nullptr;
        Services::current=reference ? nullptr : &services_;
    }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope() {Services::current=previous_;}
};
} // namespace halo2::native_display_cache
