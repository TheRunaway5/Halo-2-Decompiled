#pragma once

#include "physics/runtime/native_tu15_frame_effect_update_state.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <optional>

namespace halo2::native_frame_effect_transfer {
struct PartsCounts : native_frame_effect_update::PartsReads {
    std::uint64_t calls{}, direct{}, declined{}, stores{};
    ~PartsCounts() {
        if (calls) std::fprintf(stderr,
            "Native effect parts transfer: calls=%llu direct=%llu declined=%llu handles=%llu repeats=%llu "
            "locations=%llu scales=%llu fields=%llu ordered=%llu stores=%llu\n",
            (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)declined,
            (unsigned long long)handles, (unsigned long long)repeats, (unsigned long long)locations,
            (unsigned long long)scales, (unsigned long long)fields, (unsigned long long)ordered,
            (unsigned long long)stores);
    }
};
inline PartsCounts *parts_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local PartsCounts counts;
    return &counts;
}

class PartsScope : private Stack {
    using PartsProvider = PartsCall::Provider;
public:
    PartsScope(Owner owner, const Services &services, const void *world, Validate validate, Word stack,
               const FloatingPoint *fp, native_frame_effect_update::Binding binding)
        : Stack(owner, services, world, validate, stack), fp_(fp), run_(binding.run) {
        static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_TRANSFER") ||
            reference("HALO2_REFERENCE_FRAME_EFFECT_PARTS_TRANSFER") ||
            reference("HALO2_REFERENCE_WEAPON_EFFECT_EVENT_ADVANCE") ||
            std::getenv("HALO2_REFERENCE_FRAME_EFFECT_FIELDS");
        PartsProvider::current = previous_ || disabled || !fp_ || !run_ || !binding.enabled ||
            !binding.enabled() ? nullptr : &provider_;
    }
    ~PartsScope() { PartsProvider::current = previous_; }
    PartsScope(const PartsScope &) = delete;
    PartsScope &operator=(const PartsScope &) = delete;
private:
    const FloatingPoint *fp_;
    native_frame_effect_update::Run run_;
    const PartsProvider *previous_ = PartsProvider::current;
    const PartsProvider provider_{this,
        [](const void *context, Memory &m, Abi &a, const Observer &o, const Services &s, PartsCall args) {
            return static_cast<const PartsScope *>(context)->transfer(m, a, o, s, args);
        }};

    struct Permission {
        Lease lease;
        Permission(const Owner &owner, Word at, Word bytes)
            : lease(Lease::for_call_boundary(owner.bank, std::array{SourceRuntimeNativeWriteRange{at, bytes}},
                                             owner.serial, std::array{owner.receipts})) {}
    };
    struct Reload {
        const PartsScope &scope;
        const Abi &abi;
        const Observer &observer;
        static bool live(const void *context, Word address, Word &value) {
            const auto &source = *static_cast<const Reload *>(context);
            const auto &scope = source.scope;
            if (!scope.permitted(scope.owner_.bank, source.abi, source.observer, scope.services_)) return false;
            // No pointer survives a child. Reacquire just the operand at
            // its own instruction after a remount or argument overwrite.
            const auto *field = scope.frame(address, 4u, source.abi);
            if (!field) return false;
            value = word(field);
            return true;
        }
    };

    bool transfer(Memory &m, Abi &a, const Observer &o, const Services &s, PartsCall args) const {
        auto *stats = parts_metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        auto &g = a.gp;
        // 179CD0 and 17C140 save 60 bytes. The three arguments, return,
        // SUB ESP,C and four callee saves occupy 44 more. No other store
        // is possible before the first callback releases the permission.
        const Word top = g[4];
        if (!permitted(m, a, o, s) || stack_ < 104u || top != stack_ - 60u ||
            args.handle != g[7] || args.scale != g[1] || args.location != g[0] ||
            !a.floating_point || (a.floating_point->x87_control_word & 63u) != 63u ||
            (a.floating_point->mxcsr & 0x1f80u) != 0x1f80u) return decline();
        const auto *saved = frame(stack_ - 104u, 108u, a);
        if (!saved || word(saved + 72u) != 0x179d74u || word(saved + 104u) != 0x60300000u)
            return decline();
        std::optional<Permission> permission(std::in_place, owner_, top - 44u, 44u);
        const std::array<Lease::CallWord, 4> pushes{{
            {0x17c236u, args.location}, {0x17c237u, args.scale},
            {0x17c238u, args.handle}, {0x17c239u, 0x17c23eu}}};
        if (!permission->lease || !Lease::try_push_call_four(owner_.bank, top, owner_.cursor, pushes,
                                                            owner_.serial, &permission->lease)) return decline();
        g[4] -= 16u;
        if (stats) { ++stats->direct; stats->stores += 4; }
        const Reload reload{*this, a, o};
        const native_frame_effect_update::PartsInput fields{args.scale, args.location, stats, &reload, Reload::live};
        const native_frame_effect_update::Inputs input{args.handle, 0, g[4], nullptr, &permission,
            [](void *p) { static_cast<std::optional<Permission> *>(p)->reset(); }, &fields};

        // Mirror required_entry_original's two DeathCycle grants and the
        // owner's FP and partial-state exception boundary. On a child or
        // operand fault the caller must see the last published register file.
        std::optional<Scope> matrix;
        if (!Provider::current) matrix.emplace(owner_, services_, world_, validate_);
        native_indexed_gate_transfer::Scope gate(owner_, services_, world_, validate_,
                                                native_indexed_gate_transfer::Unit::death_cycle);
        physics_step_detail::FpScope controls(*fp_);
        native_frame_effect_update::SharedState state{m, o, s, SourcePhysicsContactImage::TitleUpdate15};
        state.load(a);
        try { run_(state, input); }
        catch (...) { a = state.save(); throw; }
        a = state.save();
        return true;
    }
};
} // namespace halo2::native_frame_effect_transfer
