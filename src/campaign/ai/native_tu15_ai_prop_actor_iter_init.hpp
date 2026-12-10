#pragma once
// Boundary adapter for AI prop actor iterator initializer, 20CFF0
// (native_tu15_ai_prop_actor_iter_init_systems.hpp).
// Register args: EAX = prop_handle, ECX = PropActorIterator*; RET 0.
// Shared across source_ai_frame and source_ai_actor.
// HALO2_REFERENCE_AI_PROP_ACTOR_ITER_INIT=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ACTOR_ITER_INIT=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_actor_iter_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_actor_iter_init_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_actor_iter_init;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ACTOR_ITER_INIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ACTOR_ITER_INIT");
    return value;
}

enum Branch : unsigned {
    ai_disabled_skip,
    orphan_prop_init,
    normal_prop_init,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop actor iter init"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20cff0u, 0x20cff7u, 0x20d002u, 0x20d004u, 0x20d00du,
    0x20d010u, 0x20d014u, 0x20d01au, 0x20d028u, 0x20d02cu,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State>
struct Adapter : Port<State> {
    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace)
        : Port<State>(state, cursor, trace, {}) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case ai_globals_load:
        case props_array_load:
        case props_data_load:
            gp[edx] = value;
            break;
        case ai_enabled_load:
            gp[ebx] = (gp[ebx] & 0xffffff00u) | (value & 0xffu);
            break;
        case orphan_first_load:
        case prop_first_actor_load:
            gp[eax] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t iter_ptr() const { return this->gp[ecx]; }

    void save_ebx() {
        this->push(0x20cff6u, this->gp[ebx]);
    }

    bool test_enabled_and_restore_ebx(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        this->gp[ebx] = this->pop(0x20cffcu);
        if (this->flags.zf) {
            this->reached(Branch::ai_disabled_skip);
            return false;
        }
        return true;
    }

    std::uint32_t compare_prop_handle() {
        this->flags.minus(this->gp[eax], logic::invalid_handle, 4);
        return this->gp[eax];
    }

    bool is_orphan_handle() {
        if (this->flags.zf) {
            this->reached(Branch::orphan_prop_init);
            return true;
        }
        this->reached(Branch::normal_prop_init);
        return false;
    }

    std::uint32_t scale_prop_handle(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        return gp[eax];
    }

    void finish_orphan() {
        this->ret(0x20d013u, 0u);
        this->publish(0x20d013u);
    }

    void finish_common() {
        this->ret(0x20d02fu, 0u);
        this->publish(0x20d02fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::init_prop_actor_iterator(memory, *this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20cff0u, 0x20d02fu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State>{v, cursor, trace};
        });
}

} // namespace halo2::native_ai_prop_actor_iter_init_detail
