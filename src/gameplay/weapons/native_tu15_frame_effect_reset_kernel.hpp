#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "gameplay/weapons/native_tu15_frame_effect_reset.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_creation.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_requests.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>

namespace halo2::native_frame_effect_reset {
using Owner=native_frame_tick::Owner;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
inline constexpr Word none=~Word{};
struct Counts {
    std::uint64_t events{},components{},rejected{},links{},stores{},random{},refused{},variable{},samples{};
    std::uint64_t intervals{},interval_fallbacks{};
};
inline Counts* metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    struct Totals : Counts {
        ~Totals() {
            std::fprintf(stderr,"Native frame effect reset: events=%llu components=%llu rejected=%llu "
                         "links=%llu stores=%llu random=%llu refused=%llu variable=%llu samples=%llu "
                         "intervals=%llu interval_fallbacks=%llu\n",
                         (unsigned long long)events,(unsigned long long)components,(unsigned long long)rejected,
                         (unsigned long long)links,(unsigned long long)stores,(unsigned long long)random,
                         (unsigned long long)refused,(unsigned long long)variable,(unsigned long long)samples,
                         (unsigned long long)intervals,(unsigned long long)interval_fallbacks);
        }
    };
    thread_local Totals counts;
    return &counts;
}

struct Array {
    std::byte unused[0x24];
    Word stride;
    std::byte allocation[0x10];
    std::int32_t limit;
    Word reserved[2],data;
};
struct Effect {
    std::int16_t salt;
    std::uint8_t flags,unused;
    Word tag;
    std::byte location[0x5c-8];
    std::int16_t current,previous;
    Word elapsed,duration;
    std::byte state[0xfc-0x68];
    Word first;
};
struct Events { std::int32_t count; Word rows; };
struct Duration { Word lower,upper; };
struct Component {
    Word owner,elapsed,rate;
    std::uint8_t flags;
    std::byte unused[7];
    std::int32_t event;
    std::byte state[0x38-0x18];
    Word next;
};
static_assert(offsetof(Array,limit)==0x38 && offsetof(Array,data)==0x44);
static_assert(offsetof(Effect,current)==0x5c && offsetof(Effect,duration)==0x64 && offsetof(Effect,first)==0xfc);
static_assert(offsetof(Component,event)==0x14 && offsetof(Component,next)==0x38);

// Only disjoint, stable spans may be read ahead. In particular a second
// mapping onto stack words, or a loop in the linked list, must leave the
// state untouched so that the ordered caller can perform its original reads.
class Inputs {
    const SourceRuntimeMemory& bank_;
    struct Span {std::uintptr_t begin,end;};
    std::array<Span,44> spans_;
    std::size_t count_{};
public:
    explicit Inputs(const SourceRuntimeMemory& bank):bank_(bank) {}
    template<class T> bool load(std::uint64_t at,T& value) {
        if (at+sizeof(T)>(1ull<<32) || count_==spans_.size()) return false;
        const auto bytes=bank_.try_read_view(Word(at),sizeof(T));
        if (!bytes) return false;
        const auto begin=reinterpret_cast<std::uintptr_t>(bytes->data());
        const auto end=begin+sizeof(T);
        for (std::size_t i=0;i<count_;++i)
            if (begin<spans_[i].end && spans_[i].begin<end) return false;
        spans_[count_++]={begin,end};
        std::memcpy(&value,bytes->data(),sizeof(T));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(bank_,Word(at),sizeof(T));
#endif
        return true;
    }
};

inline Word flags(Word prior,Word lhs,Word rhs) {
    const Word value=lhs-rhs;
    return (prior&~0x8d5u) | Word(lhs<rhs) | ((std::popcount(value&255u)&1) ? 0u : 4u) |
           ((lhs^rhs^value)&16u) | (value==0 ? 64u : 0u) | ((value>>24)&128u) |
           (((lhs^rhs)&(lhs^value))>>20&2048u);
}
inline Word logic(Word prior,std::uint16_t value) {
    return (prior&~0x8d5u) | ((std::popcount(value&255u)&1) ? 0u : 4u) |
           (!value ? 64u : 0u) | ((value>>8)&128u);
}

class Scalars {
    Word host_=_mm_getcsr();
    static __m128 lane(Word bits) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    }
public:
    explicit Scalars(Word mode) {_mm_setcsr(mode);}
    ~Scalars(){_mm_setcsr(host_);}
    // The LAHF and parity test following UCOMISS at 17B1B5 take the
    // constant branch only on ordered equality. Include signed zero, DAZ
    // and the exact SSE exception flags of both source comparisons.
    static bool equal(Word a,Word b) {
        unsigned char same,ordered;
        asm volatile("ucomiss %3,%2; sete %0; setnp %1"
                     :"=qm"(same),"=qm"(ordered):"x"(lane(a)),"x"(lane(b)):"cc","memory");
        return same && ordered;
    }
    static bool positive(Word value) {
        unsigned char above;
        asm volatile("comiss %2,%1; seta %0"
                     :"=qm"(above):"x"(lane(value)),"x"(_mm_setzero_ps()):"cc","memory");
        return above;
    }
    static Word divide(Word numerator,Word denominator) {
        auto output=lane(numerator);
        asm volatile("divss %1,%0":"+x"(output):"x"(lane(denominator)):"memory");
        return Word(_mm_cvtsi128_si32(_mm_castps_si128(output)));
    }
};

enum class Status {successful,unchanged,random,unavailable};
struct Update {
    Word address;
    std::int32_t event;
    std::uint8_t flags;
};
struct Plan {
    Word effect{},constant{},event_row{};
    Effect record;
    Duration duration;
    std::array<Update,32> links;
    unsigned used{};
    std::array<Range,3> ranges;
    unsigned extent{};
    Word eax{},ecx{},edx{},eflags{};

    Status event(Inputs& in,const Abi& abi) {
        const auto& gp=abi.gp;
        const Word handle=gp[2];
        eax=gp[0];ecx=gp[1];edx=handle;
        eflags=flags(abi.eflags,handle,none);
        if (handle==none) return Status::unchanged;
        ranges[extent++]={gp[4]-4u,4};
        Array table;
        if (!in.load(0x4f720cu,ecx) || !in.load(ecx,table)) return Status::unavailable;
        eax=handle&65535u;
        eflags=flags(eflags,eax,Word(table.limit));
        if (std::int32_t(eax)>=table.limit) return Status::unchanged;
        const auto row=std::uint64_t(table.data)+std::uint64_t(table.stride)*eax;
        if (!in.load(row,record)) return Status::unavailable;
        effect=Word(row);
        eax=Word(record.salt);
        eflags=logic(eflags,std::uint16_t(eax));
        if (!record.salt) return Status::unchanged;
        edx=Word(std::bit_cast<std::int16_t>(std::uint16_t(handle>>16)));
        eflags=flags(eflags,eax,edx);
        if (eax!=edx) return Status::unchanged;
        if (!in.load(0x4f0414u,edx) || !in.load(std::uint64_t(edx)+16u*(record.tag&65535u)+8u,ecx))
            return Status::unavailable;
        const auto selected=std::bit_cast<std::int16_t>(std::uint16_t(gp[7]));
        eflags=logic(eflags,std::uint16_t(selected));
        if (selected<0) return Status::unchanged;
        Events list;
        if (!in.load(std::uint64_t(ecx)+0x14u,list)) return Status::unavailable;
        eax=Word(selected);edx=Word(list.count);eflags=flags(eflags,eax,edx);
        if (selected>=list.count) return Status::unchanged;
        const auto address=std::uint64_t(list.rows)+eax*0x38u;
        if (!in.load(address+8,duration)) return Status::unavailable;
        if (!Scalars::equal(duration.lower,duration.upper)) return Status::random;
        ranges[extent++]={effect+2u,0x66};
        record.current=selected;
        record.duration=duration.lower;
        event_row=Word(address);
        return Status::successful;
    }

    Status gather(Inputs& in,Entry which,const Abi& abi) {
        const auto& gp=abi.gp;
        std::array<Word,3> retained;
        if (!in.load(gp[4]-8u,retained)) return Status::unavailable;
        if (which==Entry::event) {
            const auto status=event(in,abi);
            if (status!=Status::successful) return status;
            ecx=event_row;
        } else {
            effect=gp[2];ecx=gp[1];
            if (!in.load(effect,record)) return Status::unavailable;
        }
        eax=none;edx=effect;eflags=flags(abi.eflags,none,none);
        if (record.first==none) return Status::successful;
        Word table,rows;
        if (!in.load(0x46a0d0u,constant) || !in.load(0x51df74u,table) ||
            !in.load(std::uint64_t(table)+0x44u,rows)) return Status::unavailable;
        ranges[0]={gp[4]-8u,8};if (!extent) ++extent;
        Word low=none,high=0;
        for (Word id=record.first;id!=none;) {
            Component item;
            // TU1.5 walks this list by slot without a generation test.
            const auto address=std::uint64_t(rows)+(id&65535u)*0x54u;
            if (used==links.size() || !in.load(address,item)) return Status::unavailable;
            const auto at=Word(address);
            links[used++]={at,item.event,item.flags};
            ecx=Word(item.event);
            if (item.event==record.current || item.event==record.previous) {
                low=std::min(low,at+(item.event==record.current?4u:12u));
                high=std::max(high,at+13u);
            }
            id=item.next;
        }
        if (high) {
            // Do not publish untouched dirty pages across distant rows.
            if (high-low>4096u) return Status::unavailable;
            ranges[extent++]={low,high-low};
        }
        return Status::successful;
    }

    void commit(Entry which,Status status,Abi& abi,Window* window) const {
        const auto store=[&](Word at,auto value) {
            if (!window || !window->store(at,std::as_bytes(std::span(&value,1)))) std::terminate();
        };
        auto& gp=abi.gp;
        const auto top=gp[4];
        if (which==Entry::event && gp[2]!=none) {
            store(top-4u,gp[6]);
            if (status==Status::successful) {
                store(effect+2u,std::uint8_t(record.flags&~1u));
                store(effect+0x5cu,record.current);
                store(effect+0x60u,0u);
                store(effect+0x64u,record.duration);
                abi.xmm[0]={record.duration,0,0,0};
            }
        }
        if (used) {
            store(top-4u,gp[5]);
            store(top-8u,gp[6]);
            abi.xmm[1]={};
            abi.xmm[2]={constant,0,0,0};
        }
        for (unsigned i=0;i<used;++i) {
            const auto& item=links[i];
            if (item.event==record.current) {
                abi.xmm[0]={record.duration,0,0,0};
                store(item.address+12u,std::uint8_t(item.flags|1u));
                const bool positive=Scalars::positive(record.duration);
                store(item.address+4u,0u);
                const Word rate=positive ? Scalars::divide(constant,record.duration) : constant;
                if (positive) abi.xmm[3]={rate,0,0,0};
                store(item.address+8u,rate);
            } else if (item.event==record.previous) {
                store(item.address+12u,std::uint8_t(item.flags&~1u));
            }
        }
        gp[0]=eax;gp[1]=ecx;gp[2]=edx;gp[4]=top+4;
        abi.eflags=eflags;
        abi.floating_point->mxcsr=_mm_getcsr();
    }
};

// TU1.5 259B0 consumes two temporary x87 slots above the caller's live
// lanes. The source control word, TOP, sticky bits and the final FSTP32
// belong to this operation. Older lanes are never operands.
struct RangeSample {
    Word next{},fraction{},single{};
    std::uint16_t status{};
    std::array<std::byte,10> extended{};

    template<bool Spill>
    bool compute(const Abi& abi,Word seed,Duration bounds,Word scale) {
#if defined(__x86_64__) && !defined(_MSC_VER) && LDBL_MANT_DIG == 64
        if (!abi.floating_point || abi.active_mmx || abi.x87_depth>6 ||
            (abi.x87_status&0x8080) || (abi.floating_point->x87_control_word&0x3f)!=0x3f) return false;
        next=seed*1664525u+1013904223u;
        fraction=next>>16;
        // The unsigned high half is always a nonnegative FILD operand.
        alignas(16) std::array<std::byte,512> host{};
        alignas(16) std::array<std::byte,108> source{},result{};
        const std::uint16_t vacant=0xffff;
        std::memcpy(source.data(),&abi.floating_point->x87_control_word,2);
        std::memcpy(source.data()+4,&abi.x87_status,2);
        std::memcpy(source.data()+8,&vacant,2);
        // Keep the exact multiply, subtract, multiply, add sequence. A
        // single native call owns the result until both FP files are safe.
        asm volatile("fxsave64 %[host]\n\tfrstor %[source]\n\t"
                     "fildl %[integer]\n\tfmuls %[scale]\n\tflds %[upper]\n\t"
                     "fsubs %[lower]\n\tfmulp %%st,%%st(1)\n\tfadds %[lower]\n\t"
                     ".if %c[spill]\n\tfstps %[single]\n\t.endif\n\t"
                     "fnsave %[result]\n\tfxrstor64 %[host]"
                     : [host] "=m"(host), [result] "=m"(result), [single] "=m"(single)
                     : [source] "m"(source), [integer] "m"(fraction), [scale] "m"(scale),
                       [upper] "m"(bounds.upper), [lower] "m"(bounds.lower), [spill] "i"(int(Spill))
                     : "memory","st","st(1)","st(2)","st(3)","st(4)","st(5)","st(6)","st(7)");
        std::memcpy(&status,result.data()+4,2);
        if constexpr (!Spill) std::memcpy(extended.data(),result.data()+28,10);
        return true;
#else
        return false;
#endif
    }

    void push(Abi& abi) const {
        for (auto i=abi.x87_depth;i;--i)std::memcpy(&abi.x87[i],&abi.x87[i-1],10);
        std::memcpy(&abi.x87[0],extended.data(),10);
        ++abi.x87_depth;
        abi.x87_status=status;
    }
};

template<class T>
inline void publish(Window& window,Word address,const T& value) {
    if (!window.store(address,std::as_bytes(std::span(&value,1)))) std::terminate();
}

// Direct owner for callers which still arrive with two bounds on their
// stack. Leave aliased seeds and arguments to the ordered TU1.5 reads.
inline bool sample_range(const Owner& owner,Abi& abi,Counts* stats) {
    const Word sp=abi.gp[4],address=abi.gp[1];
    if (sp<4 || sp-4<owner.low || std::uint64_t(sp)+12>owner.high) return false;
    Inputs inputs(owner.bank);
    struct Call {Word ret;Duration bounds;};
    Call frame;
    Word saved,seed,scale;
    if (!inputs.load(sp-4,saved) || !inputs.load(sp,frame) ||
        !inputs.load(address,seed) || !inputs.load(0x46a160,scale))
        return false;
    RangeSample sample;
    if (!sample.compute<false>(abi,seed,frame.bounds,scale)) return false;
    const std::array ranges{Range{sp-4,4},Range{address,4}};
    for (auto range:ranges)
        if (!owner.unwatched(owner.receipts,range.address,range.bytes)) return false;
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!window) return false;
    publish(window,sp-4,address);
    publish(window,address,sample.next);
    publish(window,sp-4,sample.fraction);
    sample.push(abi);
    abi.gp[0]=abi.gp[1]=sample.fraction;
    abi.eflags=(abi.eflags&~0x8d5u)|((std::popcount(sample.fraction&255u)&1)?0u:4u)|
        (sample.fraction?0u:64u);
    abi.gp[4]=sp+12;
    owner.cursor=0x259e8;
    if (stats) {
        ++stats->samples;
        stats->stores+=window.writes();
    }
    return true;
}

// 17B1CD..17B1E7. Select the real seed once, then pass both duration
// bounds directly. Keep the caller-visible stack residue and store count.
// No component access, services or live child calls cross this window.
inline bool variable_duration(const Owner& owner,Inputs& in,const Plan& plan,Abi& abi,Counts* stats) {
    const Word top=abi.gp[4];
    if (top<20 || top-20<owner.low) return false;
    std::array<Word,3> stack;
    Word definition_flags,streams,seed,scale;
    if (!in.load(top-20,stack) || !in.load(plan.ecx,definition_flags) ||
        !in.load(0x4f3cd8,streams)) return false;
    const auto address=std::uint64_t(streams)+((definition_flags&4) ? 0u : 4u);
    if (!in.load(address,seed) || !in.load(0x46a160,scale)) return false;
    RangeSample sample;
    if (!sample.compute<true>(abi,seed,plan.duration,scale)) return false;
    const std::array ranges{Range{top-20,20},Range{plan.effect+2,0x66},Range{Word(address),4}};
    for (auto range:ranges)
        if (!owner.unwatched(owner.receipts,range.address,range.bytes)) return false;
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!window) return false;
    publish(window,top-4,abi.gp[6]);
    publish(window,plan.effect+2,std::uint8_t(plan.record.flags&~1u));
    publish(window,plan.effect+0x5c,std::uint16_t(abi.gp[7]));
    publish(window,plan.effect+0x60,0u);
    publish(window,top-8,plan.duration.upper);
    publish(window,top-12,plan.duration.lower);
    publish(window,top-16,0x17b1dau);
    publish(window,top-16,0x17b1e1u);
    publish(window,top-20,Word(address));
    publish(window,Word(address),sample.next);
    publish(window,top-20,sample.fraction);
    publish(window,plan.effect+0x64,sample.single);
    abi.gp[0]=abi.gp[1]=sample.fraction;
    abi.gp[2]=plan.effect;
    abi.eflags=(abi.eflags&~0x8d5u)|((std::popcount(sample.fraction&255u)&1)?0u:4u)|
        (sample.fraction?0u:64u);
    abi.xmm[0]={plan.duration.lower,0,0,0};
    abi.x87_status=sample.status;
    abi.floating_point->mxcsr=_mm_getcsr();
    owner.cursor=0x17b1e7;
    if (stats) {
        ++stats->events;
        ++stats->variable;
        stats->stores+=window.writes();
    }
    return true;
}

inline bool execute(const Owner& owner,Entry which,Abi& abi,Counts* stats,bool* components=nullptr) {
    const auto refuse=[&]{if (stats) ++stats->refused;return false;};
    const Word sp=abi.gp[4];
    if (std::endian::native!=std::endian::little || !abi.floating_point || abi.active_mmx ||
        (abi.floating_point->mxcsr&0x1f80u)!=0x1f80u || (abi.floating_point->mxcsr&0xffff0000u) ||
        sp<8u || sp-8u<owner.low || std::uint64_t(sp)+4>owner.high ||
        !owner.receipts || !owner.unwatched) return refuse();
    if (which==Entry::range) return sample_range(owner,abi,stats) || refuse();
    Scalars environment(abi.floating_point->mxcsr);
    Inputs in(owner.bank);
    Plan plan;
    const auto status=plan.gather(in,which,abi);
    if (status==Status::unavailable) return refuse();
    if (status==Status::random) {
        if (components && variable_duration(owner,in,plan,abi,stats)) {
            *components=true;
            return true;
        }
        if (stats) ++stats->random;
        return false;
    }
    if (plan.extent) {
        const auto ranges=std::span(plan.ranges).first(plan.extent);
        for (const auto& [address,bytes]:ranges)
            if (!owner.unwatched(owner.receipts,address,bytes)) return refuse();
        Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if (!window) return refuse();
        plan.commit(which,status,abi,&window);
        if (stats) stats->stores+=window.writes();
    } else plan.commit(which,status,abi,nullptr);
    owner.cursor=status==Status::unchanged ? 0x17b1edu : 0x17dcd6u;
    if (stats) {
        ++(which==Entry::event ? stats->events : stats->components);
        stats->rejected+=status==Status::unchanged;
        stats->links+=plan.used;
    }
    return true;
}

class Scope {
    Owner owner_;
    const Provider* previous_{Provider::current};
    Provider provider_{this,invoke,create,request,local};
    static bool invoke(const void* context,Entry which,SourcePhysicsContactMemory& memory,
                       Abi& abi,const Services& services,const Observer& observer,bool* components) {
        const auto& owner=static_cast<const Scope*>(context)->owner_;
        // Neither reset path writes a color. A qualified birth collector
        // ignores these stores, including when it forwards to its parent.
        if (&memory!=&owner.bank || !native_frame_effect_creation::eligible(owner,services,observer))
            return false;
        // Only the live owner's sealed routes identify the two RNG children.
        // A supplied callback must still see its original invocation.
        if (components && !native_frame_effect_creation::direct_children(services)) components=nullptr;
        return execute(owner,which,abi,metrics(),components);
    }
    static Word create(const void* context,Creation which,SourcePhysicsContactMemory& memory,
                       Abi& abi,const Services& services,const Observer& observer,Direct direct) {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_EFFECT_CREATION")!=nullptr;
        const auto& owner=static_cast<const Scope*>(context)->owner_;
        if (reference || &memory!=&owner.bank) return none;
        return native_frame_effect_creation::execute(owner,which,abi,services,observer,
            native_frame_effect_creation::direct_children(services) ? direct : nullptr,
            native_frame_effect_creation::metrics());
    }
    static bool reference_requests() {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_EFFECT_REQUESTS")!=nullptr;
        return reference;
    }
    static Word request(const void* context,Request which,SourcePhysicsContactMemory& memory,
                        Abi& abi,const Services& services,const Observer& observer,Direct direct,Zoom* zoom) {
        const auto& owner=static_cast<const Scope*>(context)->owner_;
        if (reference_requests() || &memory!=&owner.bank) return none;
        return native_frame_effect_requests::execute(owner,which,abi,services,observer,
            native_frame_effect_creation::direct_children(services) ? direct : nullptr,
            zoom,native_frame_effect_requests::metrics());
    }
    static bool local(const void* context,SourcePhysicsContactMemory& memory,Integer integer,
                      const Services& services,const Observer& observer) {
        const auto& owner=static_cast<const Scope*>(context)->owner_;
        return !reference_requests() && &memory==&owner.bank &&
            native_frame_effect_requests::local(owner,integer,services,observer);
    }
public:
    explicit Scope(Owner owner,SampleInterval sample=nullptr):owner_(owner) {
        provider_.frame=&owner_;
        provider_.sample=sample;
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_EFFECT_RESET")!=nullptr;
        if (!reference) Provider::current=&provider_;
    }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){Provider::current=previous_;}
};
}
