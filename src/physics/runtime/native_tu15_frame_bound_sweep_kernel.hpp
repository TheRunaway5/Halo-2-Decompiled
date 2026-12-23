#pragma once

#include "physics/runtime/native_tu15_frame_bound_sweep.hpp"
#include "physics/runtime/native_tu15_frame_bound_reserve.hpp"
#include "physics/runtime/native_tu15_frame_bound_compose.hpp"
#include "physics/runtime/native_tu15_frame_hull_release.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_world_bound_sweep.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_bound_sweep {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using FloatingPoint = SourcePhysicsFactoryFloatingPoint;
namespace world = native_world_leaves_detail;

struct Counts : Reads {
    unsigned long long calls{}, direct{}, declined{}, stores{}, growth{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native bound sweep: calls=%llu direct=%llu declined=%llu arguments=%llu locals=%llu "
            "lanes=%llu stores=%llu growth=%llu faults=%llu\n",
            calls, direct, declined, arguments, locals, lanes, stores, growth, faults);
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
        for (const auto *name : {"HALO2_REFERENCE_FRAME_BOUND_SWEEP", "HALO2_REFERENCE_WORLD_COLLISION_UPDATE",
                                "HALO2_REFERENCE_DIRECT_WRITE_FUSION"}) {
            const auto *value = std::getenv(name);
            if (value && *value) return true;
        }
        return world::reference_mode() || world::verify_mode();
    }();
    return disabled;
}

class Scope {
    const Owner owner_;
    const void *world_;
    const Validate valid_;
    const FloatingPoint fp_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *ctx, State &s) { return static_cast<const Scope *>(ctx)->submit(s); },
        [](const void *ctx, State &s, Word site) {
            const auto &scope = *static_cast<const Scope *>(ctx);
            return native_frame_bound_reserve::attempt(s, scope.owner_, site,
                scope.admitted(s, site == 0x31fb91u ? 0x31fb86u : 0x31fb99u));
        },
        [](const void *ctx, State &s) {
            const auto &scope = *static_cast<const Scope *>(ctx);
            return native_frame_bound_compose::attempt(s, scope.owner_, scope.admitted(s, 0x2e8c03u));
        },
        [](const void *ctx, State &s, Word site) {
            const auto &scope = *static_cast<const Scope *>(ctx);
            return native_frame_hull_release::attempt(s, scope.owner_, site,
                scope.admitted(s, site == 0x31fc66u ? 0x31fc61u : 0x31fc6fu));
        }};

    bool admitted(State &s, Word predecessor) const noexcept {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto *pc = s.live_instruction_cursor();
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        return world_ && valid_ && owner_.receipts && owner_.unwatched && !world::bypass() &&
            &s.memory == &owner_.bank && s.image == SourcePhysicsContactImage::TitleUpdate15 &&
            !s.observe && !s.active_mmx && !s.fp.count && !s.fp.top && !(s.other_flags & 0x400u) &&
            (control & 63u) == 63u && (_mm_getcsr() & 0xffff1f80u) == 0x1f80u &&
            (fp_.x87_control_word & 63u) == 63u && (fp_.mxcsr & 0xffff1f80u) == 0x1f80u &&
            s.services.required_owner && native_required_owner_policy_detail::preserves_instruction_policy(s.services) &&
            pc && pc->position == &owner_.cursor && owner_.cursor == predecessor &&
            State::has_literal_service_sites(*pc) && (!pc->first_trace || !*pc->first_trace) &&
            (!pc->second_trace || !*pc->second_trace) && valid_(world_, owner_, s.services);
#else
        (void)s; (void)predecessor;
        return false;
#endif
    }

    bool submit(State &s) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        if (!admitted(s, 0x31fbd7u)) return decline();
        // 31FBD7 has already fetched the actual vtable. The first two
        // pushes precede the source read and all five precede the method.
        // Prove these loads independent, including shared physical views.
        const Word top = s.gp[4];
        if ((top & 3u) || top < 0xa0u || std::uint64_t(top) + 0x44u > owner_.high ||
            s.gp[0] > 0xffffffe8u) return decline();
        const Word low = ((top - 28u) & ~15u) - 0x70u;
        if (low < owner_.low || !owner_.unwatched(owner_.receipts, low, top - low)) return decline();
        Inputs in{s.gp[1], top + 4u, 1u, 0u, top + 8u, stats};
        {
            using namespace native_frame_inputs;
            const auto cursor = std::as_bytes(std::span(&owner_.cursor, 1));
            const native_frame_inputs::Inputs bank{owner_.bank, cursor};
            const auto stack = bank.view(low, top + 0x44u - low);
            const auto method = bank.view(s.gp[0] + 20u, 4);
            if (stack.empty() || method.empty() ||
                native_frame_inputs::Inputs{owner_.bank, stack}.view(s.gp[0] + 20u, 4).empty() ||
                load<Word>(method) != 0x2ea380u) return decline();
            in.source = load<Word>(stack, top + 0x40u - low);
            // The prefix only writes below top. All later reads of bound
            // data and all writes to arrays and scratch keep their PCs.
            const std::array ranges{SourceRuntimeNativeWriteRange{low, top - low}};
            const std::array<const void *, 1> inert{owner_.receipts};
            SourceRuntimeNativeWriteWindow window(owner_.bank, ranges, owner_.serial, inert);
            if (!window) return decline();
            const auto put = [&](Word site, Word offset, Word value) {
                owner_.cursor = site;
                if (!window.store(top - offset, std::as_bytes(std::span(&value, 1)))) std::terminate();
            };
            put(0x31fbddu, 4, in.removed);
            put(0x31fbe2u, 8, top + 0x1cu);
            put(0x31fbe7u, 12, in.count);
            put(0x31fbe9u, 16, in.source);
            put(0x31fbeeu, 20, in.bounds);
            put(0x31fbefu, 24, 0x31fbf2u);
            if (stats) { ++stats->direct; stats->stores += window.writes(); }
        }
        s.gp[2] = in.bounds;
        s.gp[4] = top - 24u;
        // The same World allocator as run_2e68d0's run_2df780, entered
        // with selected TU1.5 PCs. Do not hold a window across a child.
        auto reserve = [&](State &child) {
            if (stats) ++stats->growth;
            auto abi = child.save();
            try {
                source_run_physics_world_runtime_selected_observations(
                    child.memory, 0x2df780u, abi, child.image, fp_, child.services, child.observe);
            } catch (...) { child.load(abi); throw; }
            child.load(abi);
        };
        world::Port<State> port(s, {&owner_.cursor, {}}, nullptr);
        native_world_collision_update::BoundSweep<State, decltype(reserve)> sweep{port, reserve};
        try { sweep.run<true>(in); }
        catch (...) {
            port.abandon();
            if (stats) ++stats->faults;
            throw;
        }
        return true;
    }
public:
    Scope(Owner owner, const void *world, Validate valid, FloatingPoint fp)
        : owner_(owner), world_(world), valid_(valid), fp_(fp) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_bound_sweep
