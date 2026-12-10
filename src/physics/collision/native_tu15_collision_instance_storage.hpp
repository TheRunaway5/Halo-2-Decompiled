#pragma once
// Boundary adapter for collision instance storage initializer, 219080
// (native_tu15_collision_instance_storage_systems.hpp).
// ABI: void(); calls 166A80 (dispatched in collision_instance_storage, direct
// in final_startup_storage and map_world_support).
// HALO2_REFERENCE_COLLISION_INSTANCE_STORAGE=1 restores the translated body.
// HALO2_VERIFY_COLLISION_INSTANCE_STORAGE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/collision/native_tu15_collision_instance_storage_systems.hpp"

namespace halo2::native_collision_instance_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_instance_storage;
using Access = logic::collision_instance_storage::Access;
using Outcome = logic::collision_instance_storage::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_COLLISION_INSTANCE_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_COLLISION_INSTANCE_STORAGE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision instance storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x219081u, 0x219086u, 0x219094u, 0x2190a7u, 0x2190b5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::storage_ptr_store) + 1u);

template<class State, class Steps> struct Adapter : Port<State> {
    Steps &steps;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Steps &st)
        : Port<State>(s, c, t, {}), steps(st) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x219080u, this->gp[ecx]); }

    std::uint32_t compute_allocation(std::uint32_t offset, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x21908cu, gp[esi]);
        gp[esi] = offset + base;
        gp[eax] = this->flags.plus(offset, logic::allocation_size, 4);
        this->push(0x219093u, gp[edi]);
        return gp[eax];
    }

    void prepare_check_call() {
        auto &gp = this->gp;
        this->push(0x219099u, logic::arena_limit_global);
        gp[edi] = 4u;
        gp[eax] = gp[esp] + 0xcu;
    }

    std::uint32_t size_slot_addr() const { return this->gp[esp] + 0xcu; }

    void call_arena_check() {
        auto child = [&](State &v) { steps(v, logic::arena_check_target, 0x2190afu); };
        this->call(0x2190afu, 0x2190b4u, logic::arena_check_target, child);
        this->gp[edi] = this->pop(0x2190b4u);
    }

    std::uint32_t allocated_ptr() const { return this->gp[esi]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arena_offset_load) this->gp[eax] = v;
        else if (a == Access::arena_base_load) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        auto &gp = this->gp;
        Memory<Adapter> memory{*this};
        const auto outcome = logic::collision_instance_storage::initialize(memory, *this);
        this->reached(unsigned(outcome));
        gp[esi] = this->pop(0x2190bbu);
        gp[ecx] = this->pop(0x2190bcu);
        this->ret(0x2190bdu, 0u);
        this->publish(0x2190bdu);
    }
};

template<class State, class Reference, class Steps>
bool bridge(State &s, Reference reference, Steps steps) {
    return run_owner(s, 0x219080u, 0x2190bdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Steps>(v, c, t, steps); });
}
} // namespace halo2::native_collision_instance_storage_detail
