#pragma once

#include "physics/runtime/native_tu15_frame_orientation.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>

namespace halo2::native_frame_orientation {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Lease = SourceRuntimeNativeWriteLease;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, floating{}, attached{}, flagged{}, definitions{}, upright{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,"Native frame orientation: calls=%llu direct=%llu policy=%llu inputs=%llu "
            "writes=%llu floating=%llu attached=%llu flagged=%llu definitions=%llu upright=%llu stores=%llu\n",
            calls,direct,policy,inputs,writes,floating,attached,flagged,definitions,upright,stores);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ORIENTATION", "HALO2_REFERENCE_OBJECT_CONTACT",
            "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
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

enum class Result { completed, inputs, writes, floating };
inline Result deliver(const Owner &o,State &s,Request r,Counts *stats) {
    const auto top = r.gp[4];
    if (top < 16 || (top&3u) || top-16u < o.low || std::uint64_t(top)+12u > o.high ||
        r.object != r.gp[6] || std::endian::native != std::endian::little ||
        detail::SourceRuntimeRenderFields::private_page_count(o.bank)) return Result::inputs;
    const auto stack = o.bank.try_write_extent(top-16u,28);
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

    // FADC0 has already read these tables, but its stores can change them.
    // Read only current, ordinary fields disjoint from all four pending stores.
    bool valid = true;
    const auto read = [&](Word,Word address,unsigned width) -> Word {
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
            (before(field.data(),stack->data()+16) && before(stack->data(),field.data()+width))) {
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
    auto g = r.gp;
    auto flags = s.flags;
    g[1] = read(0xfa8c0u,0x4ecbd0u,4);
    g[2] = read(0xfa8c6u,g[1]+0x44u,4);
    g[0] = flags.logic(r.object&65535u,4)*3u;
    const auto body = read(0xfa8d9u,g[2]+g[0]*4u+8u,4);
    const auto gate = integer_tests(g,flags,[&](Word pc,Word offset){return read(pc,body+offset,4);},read);
    if (!valid) return Result::inputs;
    // Only the exact unit up vector component and both original TU1.5
    // constants prove the negative result for all x87 rounding modes.
    Word up{}, one{}, epsilon{};
    if (gate == Gate::floating) {
        up = read(0xfa917u,body+0x84u,4);
        one = read(0xfa91du,0x46a0d0u,4);
        epsilon = read(0xfa925u,0x46a0ecu,4);
        if (!valid) return Result::inputs;
        if (up!=0x3f800000u || one!=0x3f800000u || epsilon!=0x38d1b717u) return Result::floating;
    }

    const std::array<Lease::CallWord,4> saves{{
        {0xfae38u,r.object},{0xfae39u,0xfae3eu},{0xfa8c9u,g[3]},{0xfa8cau,g[5]}}};
    if (!o.unwatched(o.receipts,top-16u,16u) ||
        !Lease::try_push_call_four(o.bank,top,o.cursor,saves,o.serial)) return Result::writes;
    // POP EBP, POP EBX and RET 4 restore the incoming top. Nothing can
    // intervene between the ordered saves and their consumption.
    s.gp = g;
    s.flags = flags;
    if (gate == Gate::floating) {
        // Preserve the original x87 loads, subtract, absolute value,
        // FCOMIP flags, C1, TOP and sticky state even for exact zero.
        floating_test(s,body,[&](Word pc,Word){return pc==0xfa917 ? up : (pc==0xfa91d ? one : epsilon);});
    }
    s.fp.status = s.fp.word();
    o.cursor = 0xfaa2cu;
    if (stats) {
        stats->attached += gate == Gate::attached;
        stats->flagged += gate == Gate::flagged;
        stats->definitions += gate == Gate::definition;
        stats->upright += gate == Gate::floating;
        stats->stores += saves.size();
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
        if (owner_.cursor!=0xfae37u || !native_motion_transfer::admit(world_,owner_,live_,s,r.cursor) ||
            s.fp.top>7 || (s.other_flags&0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result=deliver(owner_,s,r,stats);
        if (stats) {
            stats->direct += result==Result::completed;
            stats->inputs += result==Result::inputs;
            stats->writes += result==Result::writes;
            stats->floating += result==Result::floating;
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
} // namespace halo2::native_frame_orientation
