#pragma once

#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_parts_kernel.hpp"
#include "halo2/death_cycle_runtime_tu15.hpp"

namespace halo2::native_frame_effect_transfer {
struct EventCounts {
    unsigned long long calls{}, direct{}, declined{}, inputs{}, stores{}, returns{};
    ~EventCounts() {
        if (calls) std::fprintf(stderr,
            "Native effect event transfer: calls=%llu direct=%llu declined=%llu inputs=%llu stores=%llu returns=%llu\n",
            calls, direct, declined, inputs, stores, returns);
    }
};
inline EventCounts *event_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local EventCounts counts;
    return &counts;
}
inline bool reference_event() {
    static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_TRANSFER") ||
        reference("HALO2_REFERENCE_FRAME_EVENT_TRANSFER") ||
        reference("HALO2_REFERENCE_WEAPON_EFFECT_EVENT_ADVANCE") ||
        reference("HALO2_REFERENCE_WEAPON_EFFECT_NEXT_EVENT");
    return disabled;
}

struct VectorCounts {
    unsigned long long calls{}, direct{}, declined{};
    ~VectorCounts() {
        if (calls) std::fprintf(stderr,
            "Native effect vector transfer: calls=%llu direct=%llu declined=%llu\n",
            calls, direct, declined);
    }
};
inline VectorCounts *vector_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local VectorCounts counts;
    return &counts;
}

class EventScope : private Stack {
    using Provider = EventInput::Provider;
    using Step = EventInput::Step;
    using VectorEntry = decltype(&source_run_death_cycle_runtime_tu15);
public:
    EventScope(Owner owner, const Services &services, const void *world, Validate validate, Word stack,
               const FloatingPoint *fp = nullptr, native_frame_effect_update::Binding parts = {},
               VectorEntry vectors = nullptr)
        : Stack(owner, services, world, validate, stack),
          parts_(owner, services, world, validate, stack, fp, parts), fp_(fp), vectors_(vectors) {
        Provider::current = previous_ || reference_event() ? nullptr : &provider_;
    }
    ~EventScope() { Provider::current = previous_; }
    EventScope(const EventScope &) = delete;
    EventScope &operator=(const EventScope &) = delete;
private:
    PartsScope parts_;
    const FloatingPoint *fp_;
    VectorEntry vectors_;
    mutable bool in_vectors_{};
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, Memory &memory, Abi &abi, const Observer &observer, const Services &services,
           const EventInput &input, Step step) {
            return static_cast<const EventScope *>(context)->transfer(memory, abi, observer, services, input, step);
        },
        [](const void *context, Memory &m, Abi &a, const Observer &o, const Services &s) {
            return static_cast<const EventScope *>(context)->vectors(m, a, o, s);
        }};

    bool vectors(Memory &m, Abi &a, const Observer &o, const Services &s) const {
        static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_VECTOR_TRANSFER") ||
                                     std::getenv("HALO2_REFERENCE_FRAME_EFFECT_FIELDS");
        auto *stats = vector_metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        // CALL has already published 17C24E. Validate the three live
        // returns again after 17BEB0, including any stack remount.
        if (disabled || !fp_ || !vectors_ || in_vectors_ || !permitted(m, a, o, s) ||
            owner_.cursor != 0x17c249u || stack_ < 64u || a.gp[4] != stack_ - 64u ||
            !a.floating_point || (a.floating_point->x87_control_word & 63u) != 63u ||
            (a.floating_point->mxcsr & 0x1f80u) != 0x1f80u) return decline();
        {
            const auto *saved = frame(a.gp[4], 68u, a);
            if (!saved || word(saved) != 0x17c24eu || word(saved + 32u) != 0x179d74u ||
                word(saved + 64u) != 0x60300000u) return decline();
        }
        // Use the exact DeathCycle entry, its indexed-gate binding and
        // all its active element callbacks, including fault publication.
        if (stats) ++stats->direct;
        struct Active { bool &flag; ~Active() { flag = false; } } active{in_vectors_};
        in_vectors_ = true;
        native_indexed_gate_transfer::Scope gate(owner_, services_, world_, validate_,
                                                native_indexed_gate_transfer::Unit::death_cycle);
        vectors_(m, 0x17ce40u, a, *fp_, s, o);
        return true;
    }

    bool call(Abi &abi, const EventInput &input) const {
        auto &gp = abi.gp;
        // 179CD0 has 20 bytes of saves, 12 bytes of arguments and return.
        // 17C140 adds 28 bytes of saves and locals before 17C256.
        if (stack_ < 92u || gp[4] != stack_ - 60u || input.entry_sp != gp[4] - 8u ||
            input.effect != gp[6]) return false;
        const auto *saved = frame(stack_ - 92u, 96u, abi);
        if (!saved || word(saved + 60) != 0x179d74u || word(saved + 92) != 0x60300000u) return false;
        if (!Lease::try_push_call_pair(owner_.bank, gp[4], owner_.cursor, {0x17c256u, input.effect},
                                       {0x17c257u, 0x17c25cu}, owner_.serial)) return false;
        gp[4] = input.entry_sp;
        return true;
    }

    bool saves(Abi &abi, const EventInput &input) const {
        auto &gp = abi.gp;
        // The tag table read at 17C023 can fault before either save.
        // No intervening write can replace the argument until after the
        // two ordinary, disjoint saves succeed as a pair.
        if (gp[4] != input.entry_sp - 8u ||
            !Lease::try_push_call_pair(owner_.bank, gp[4], owner_.cursor, {0x17c029u, gp[3]},
                                       {0x17c02au, gp[5]}, owner_.serial)) return false;
        gp[4] -= 8u;
        owner_.cursor = 0x17c02bu;
        gp[5] = input.effect;
        return true;
    }

    bool finish(Abi &abi, const EventInput &input) const {
        auto &gp = abi.gp;
        if (gp[4] != input.entry_sp - 24u) return false;
        const auto *saved = frame(gp[4], 28u, abi);
        if (!saved || word(saved + 24) != 0x17c25cu) return false;
        // 17C0FA can alias any save or the return. Reload the live slots.
        // The selector still owns the ADD flags and the RET 4 adjustment.
        gp[7] = word(saved);
        gp[6] = word(saved + 4);
        gp[5] = word(saved + 8);
        gp[3] = word(saved + 12);
        gp[4] += 16u;
        owner_.cursor = 0x17c12fu;
        return true;
    }

    bool transfer(Memory &m, Abi &a, const Observer &o, const Services &s,
                  const EventInput &input, Step step) const {
        auto *stats = event_metrics();
        const bool allowed = permitted(m, a, o, s);
        if (step == Step::call) {
            if (stats) ++stats->calls;
            if (!allowed || !call(a, input)) {
                if (stats) ++stats->declined;
                return false;
            }
            if (stats) { ++stats->direct; stats->stores += 2; }
        } else if (step == Step::saves) {
            if (!allowed || !saves(a, input)) return false;
            if (stats) { ++stats->inputs; stats->stores += 2; }
        } else {
            if (!allowed || !finish(a, input)) return false;
            if (stats) ++stats->returns;
        }
        return true;
    }
};
} // namespace halo2::native_frame_effect_transfer
