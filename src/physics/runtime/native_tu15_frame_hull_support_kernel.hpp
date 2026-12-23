#pragma once
#include "physics/runtime/native_tu15_frame_hull_support.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_box_shape_support_source_owner.hpp"
#include <cstdio>

namespace halo2::native_frame_hull_support {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_HULL_SUPPORT", "HALO2_REFERENCE_SOLVER_HULL_SUPPORT_PAIR",
             "HALO2_REFERENCE_SWEPT_SUPPORT_WORLD", "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES",
             "HALO2_VERIFY_PHYSICS_WORLD_LEAVES", "HALO2_REFERENCE_BOX_SHAPE_SUPPORT",
             "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_FRAME_WORDS",
             "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
             "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(name)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}
struct Counts {
    unsigned long long calls{}, left{}, right{}, boxes{}, policy{}, frame{}, target{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native hull support: calls=%llu first=%llu second=%llu boxes=%llu reads=%llu policy=%llu frame=%llu target=%llu faults=%llu\n",
            calls,left,right,boxes,2*(left+right+boxes),policy,frame,target,faults);
    }
};
inline Counts *metrics() {
    static const bool active = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!active) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// 306790 only moves vector bits, selects signs and publishes a feature
// number. No x87 instruction or service can run under this leaf's lease.
inline bool enter_box(State &state, Ticket &ticket) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (!native_box_shape_support_owner_detail::admitted(state) ||
        state.observe || state.fp.count || state.fp.top || state.active_mmx || !ticket.provider) return false;
    using namespace native_box_shape_support_detail;
    using Io = native_mopp_ray_caller_detail::DirectIo;
    Noop before;
    Frame<State,Noop,Publication::retained,Io> frame{state,before,Io{}};
    frame.run(ticket.args);
    return true;
#else
    return false;
#endif
}

struct Hold {
    SourceRuntimeNativeWriteLease lease;
    template<class Owner> Hold(const Owner &owner, const std::array<SourceRuntimeNativeWriteRange,2> &ranges)
        : lease(SourceRuntimeNativeWriteLease::for_call_boundary(
              owner.bank,ranges,owner.serial,std::array{owner.receipts})) {}
};

template<class World> class Scope final {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry swept_, box_;
    mutable std::optional<Hold> hold_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *ctx, State &s, Ticket &ticket, Arguments args) {
            static_cast<const Scope *>(ctx)->begin(s,ticket,args);
        },
        [](const void *ctx, State &s, Ticket &ticket, Word target, Word site) {
            return static_cast<const Scope *>(ctx)->call(s,ticket,target,site);
        },
        [](const void *ctx) { static_cast<const Scope *>(ctx)->hold_.reset(); }};

    void begin(State &s, Ticket &ticket, Arguments args) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *counts = metrics();
        if (counts) ++counts->calls;
        const bool leaf = args.site == box;
        const auto prior = leaf ? 0x2e5dc5u : args.site == first ? 0x3133a7u : 0x3133c3u;
        if (hold_ || !(leaf ? box_ : swept_) || (!leaf && args.site != first && args.site != second) ||
            !native_motion_transfer::admit(world_,owner_,services_,s,&owner_.cursor) ||
            owner_.cursor != prior || s.fp.top || (s.other_flags & 0x400u)) {
            if (counts) ++counts->policy;
            return;
        }
        const auto top = args.top;
        using Range = SourceRuntimeNativeWriteRange;
        // The outer owner needs 3 PUSHes, BP and 4 saves through 2E5DBD.
        // The second call stores its transformed vector at top + 16.
        // The box is a leaf with only BP below its incoming CALL frame.
        const std::array ranges{leaf ? Range{top-16u,16u} : Range{top-32u,32u},
                                Range{leaf ? args.output : top+16u,16u}};
        if (((top|args.direction|args.output) & 15u) || top < 32u || ranges[0].address < owner_.low ||
            std::uint64_t(top)+32u > owner_.high || (args.site == second && args.direction != top+16u) ||
            (leaf && args.output == top-16u)) {
            if (counts) ++counts->frame;
            return;
        }
        for (const auto &range : ranges) {
            if (!owner_.unwatched(owner_.receipts,range.address,range.bytes) ||
                !owner_.bank.try_write_extent(range.address,range.bytes)) {
                if (counts) ++counts->frame;
                return;
            }
        }
        hold_.emplace(owner_,ranges);
        if (!hold_->lease) {
            if (counts) ++counts->frame;
            hold_.reset();
            return;
        }
        ticket.args = args;
        ticket.provider = &provider_;
#endif
    }

    bool call(State &s, Ticket &ticket, Word target, Word site) const {
        auto *counts = metrics();
        const auto &a = ticket.args;
        if (target != (site == box ? 0x306790u : 0x2e5db0u)) {
            if (counts) ++counts->target;
            return false;
        }
        if (a.site != site || owner_.cursor != site || s.gp[4] != a.top-12u ||
            !hold_ || !hold_->lease ||
            (site == second ? (s.gp[0] != a.direction || s.gp[3] != a.output)
                            : (s.gp[3] != a.direction || s.gp[7] != a.output))) {
            if (counts) ++counts->frame;
            return false;
        }
        try {
            if (!(site == box ? box_ : swept_)(s,ticket)) {
                if (counts) ++counts->policy;
                return false;
            }
        } catch (...) {
            ticket.release();
            if (counts) ++counts->faults;
            throw;
        }
        if (counts) ++(site == first ? counts->left : site == second ? counts->right : counts->boxes);
        return true;
    }
public:
    Scope(Owner owner, const Services &services, const World &world, Entry swept, Entry leaf)
        : owner_(owner), services_(services), world_(world), swept_(swept), box_(leaf) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_hull_support
