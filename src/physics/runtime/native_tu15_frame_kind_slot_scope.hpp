#pragma once

#include "physics/runtime/native_tu15_frame_kind_slot.hpp"
#include "gameplay/multiplayer/native_tu15_kind_slot.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>

namespace halo2::native_frame_kind_slot {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Lease = SourceRuntimeNativeWriteLease;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{},direct{},policy{},inputs{},writes{},matched{},listed{},empty{},found{},stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,"Native frame kind slots: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu writes=%llu matched=%llu listed=%llu empty=%llu found=%llu stores=%llu\n",
            calls,direct,policy,inputs,writes,matched,listed,empty,found,stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_KIND_SLOT", "HALO2_REFERENCE_ITEM_POINTS", "HALO2_VERIFY_ITEM_POINTS",
            "HALO2_REFERENCE_KIND_SLOT", "HALO2_VERIFY_KIND_SLOT", "HALO2_REFERENCE_FRAME_WORDS",
            "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
            "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
            "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
            "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
            "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

using Access = native_kind_slot_detail::Access;
using Outcome = native_kind_slot_detail::Outcome;
using Frame = native_kind_slot_detail::Adapter<State>;

// Keep the canonical search, including the paired and open kinds and
// final flags. Only COUNT comes from the caller. Saves are published
// after the inputs are proved independent of them.
template<class Read> struct Fields {
    Frame &frame;
    Read read;
    Word count;
    Word load32(Access a,Word address) {
        if (a==Access::count) return frame.gp[5]=count;
        auto v=read(address,4);
        if (a==Access::variant) frame.loaded(a,address,v);
        else frame.gp[1]=v;
        return v;
    }
    Word load16(Access a,Word address) {
        auto v=read(address,2);
        frame.loaded(a,address,v);
        return v;
    }
};

enum class Result { completed, inputs, writes };
inline Result deliver(const Owner &o,State &s,Request r,Counts *stats) {
    const auto top = r.gp[4];
    if (top < 20 || (top&3u) || top-20u < o.low || top>o.high ||
        r.kind!=r.gp[0] || r.count!=4u || r.gp[7]!=r.gp[5]+4u || std::endian::native != std::endian::little ||
        detail::SourceRuntimeRenderFields::private_page_count(o.bank)) return Result::inputs;
    const auto stack = o.bank.try_write_extent(top-20u,20);
    if (!stack) return Result::inputs;
    const auto separate = [state=std::as_bytes(std::span(&s,1)),caller=std::as_bytes(std::span(&r.gp,1)),
                           pc=std::as_bytes(std::span(&o.cursor,1))](Bytes bytes) {
        const std::less<const std::byte*> before;
        const auto disjoint = [&](Bytes v) {
            return !before(bytes.data(),v.data()+v.size()) || !before(v.data(),bytes.data()+bytes.size());
        };
        return disjoint(state) && disjoint(caller) && disjoint(pc);
    };
    if (!separate(*stack)) return Result::inputs;

    bool valid = true;
    const auto read = [&](Word address,unsigned width) -> Word {
        if (!valid || address>0u-width) {
            valid=false;
            return 0;
        }
        Bytes field{};
        if (const auto *p=o.bank.direct_page(address,width))
            field = {p->bytes+(address&4095u),width};
        else field = o.bank.try_read_view(address,width).value_or(Bytes{});
        const std::less<const std::byte*> before;
        if (field.size()!=width || !separate(field) ||
            (before(field.data(),stack->data()+20) && before(stack->data(),field.data()+width))) {
            valid = false;
            return 0;
        }
        Word value{};
        std::memcpy(&value,field.data(),width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank,address,width);
#endif
        return value;
    };
    Frame frame{s,nullptr,nullptr};
    frame.gp=r.gp;
    frame.flags=s.flags;
    frame.gp[2]=r.kind;
    frame.gp[4]=top-12u;
    Fields words{frame,read,r.count};
    Word answer{};
    const auto outcome=native_kind_slot::kind_slot::find(words,frame,r.gp[7],r.kind,answer);
    if (!valid) return Result::inputs;
    const bool listed=outcome==Outcome::none_listed || outcome==Outcome::matched;
    const std::array<Lease::CallWord,5> saves{{
        {0x15d94eu,r.count},{0x15d952u,0x15d957u},{0x15cabcu,r.gp[5]},
        {0x15cac1u,r.gp[6]},{0x15cad6u,r.gp[3]}}};
    const unsigned n=listed ? 5u : 4u;
    if (!o.unwatched(o.receipts,top-4u*n,4u*n)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        Window window(o.bank,{top-4u*n,4u*n},o.serial,{},Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        for (unsigned i=0;i<n;++i) {
            o.cursor=saves[i].instruction;
            if (!window.store(top-4u*(i+1),std::as_bytes(std::span(&saves[i].value,1)))) std::terminate();
        }
    }
    s.gp=r.gp;
    s.gp[0]=answer;
    s.gp[1]=frame.gp[1];
    s.gp[2]=r.kind;
    s.flags=frame.flags;
    s.fp.status=s.fp.word();
    constexpr Word returns[]{0x15cb35u,0x15cb3du,0x15cb54u,0x15cb5bu};
    o.cursor=returns[unsigned(outcome)];
    auto &coverage=native_kind_slot_detail::coverage();
    coverage.fetch_or(std::uint64_t{1}<<unsigned(outcome),std::memory_order_relaxed);
    native_kind_slot_detail::summary().hit=coverage.load();
    if (stats) {
        stats->matched += outcome==Outcome::matched;
        stats->listed += outcome==Outcome::none_listed;
        stats->empty += outcome==Outcome::none_empty;
        stats->found += outcome==Outcome::empty_found;
        stats->stores += n;
    }
    return Result::completed;
}
template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,[](const void *p,State &s,Request r) {
        return static_cast<const Scope*>(p)->invoke(s,r);
    }};
    bool invoke(State &s,Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats=metrics();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_,owner_,live_,s,r.cursor) ||
            s.fp.top>7 || (s.other_flags&0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result=deliver(owner_,s,r,stats);
        if (stats) {
            stats->direct += result==Result::completed;
            stats->inputs += result==Result::inputs;
            stats->writes += result==Result::writes;
        }
        return result==Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner,const Services &live,const World &world) : owner_(owner),live_(live),world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current=previous_; }
};
} // namespace halo2::native_frame_kind_slot
