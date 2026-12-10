#pragma once
// Boundary adapter for observer first matching unit finder, 247020
// (native_tu15_observer_find_first_unit_systems.hpp).
// ABI: void -> EAX = object datum (or 0xFFFFFFFF) (RET 0).
// HALO2_REFERENCE_OBSERVER_FIND_FIRST_UNIT=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_FIND_FIRST_UNIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_observer_find_first_unit_systems.hpp"

namespace halo2::native_observer_find_first_unit_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_find_first_unit;
using Access = logic::observer_find_first_unit::Access;
using Outcome = logic::observer_find_first_unit::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_FIND_FIRST_UNIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_FIND_FIRST_UNIT"); return v; }
enum Branch : unsigned { empty_list, scanned_none_matched, scanned_matched, branch_count };
static_assert(unsigned(Outcome::scanned_matched) == Branch::scanned_matched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer find first unit"}; return v; }

template<class State, class NextObject> struct Adapter : Port<State> {
    NextObject next_object;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, NextObject n)
        : Port<State>(s, c, t, {}), next_object(n) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::iter_sentinel_write: return 0x24702fu;
        case Access::iter_mask_write: return 0x247037u;
        case Access::iter_flag_write: return 0x24703fu;
        case Access::iter_index_write: return 0x247044u;
        case Access::iter_datum_write: return 0x24704bu;
        case Access::init_obj_ptr_write: return 0x247056u;
        case Access::obj_parent_read: return 0x247060u;
        case Access::obj_slot_read: return 0x247065u;
        case Access::iter_current_datum_read: return 0x24706bu;
        case Access::next_obj_ptr_write: return 0x24707bu;
        }
        return 0x247020u;
    }

    void prologue_alloc_and_push_iter(std::uint32_t alloc_bytes) {
        this->gp[esp] = this->flags.minus(this->gp[esp], alloc_bytes, 4);
        this->push(0x247023u, this->gp[esi]);
        this->push(0x247024u, this->gp[edi]);
        this->gp[eax] = this->gp[esp] + 0x0cu;
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_datum, 4);
        this->push(0x24702cu, this->gp[eax]);
        this->gp[edi] = this->gp[esi];
    }

    std::uint32_t call_next_initial() {
        this->call(0x24704fu, 0x247054u, logic::object_iterator_next_target, next_object);
        return this->gp[eax];
    }

    bool test_obj_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool parent_is_invalid(std::uint32_t parent) {
        this->flags.minus(parent, this->gp[esi], 4);
        return this->flags.zf;
    }

    bool slot_is_valid(std::uint32_t slot) {
        this->flags.minus(slot & 0xffffu, this->gp[esi] & 0xffffu, 2);
        return !this->flags.zf;
    }

    std::uint32_t call_next_loop() {
        this->gp[ecx] = this->gp[esp] + 0x0cu;
        this->push(0x247073u, this->gp[ecx]);
        this->call(0x247074u, 0x247079u, logic::object_iterator_next_target, next_object);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::iter_current_datum_read) {
            this->gp[edi] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t alloc_bytes) {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x247083u);
        this->gp[esi] = this->pop(0x247084u);
        this->gp[esp] = this->flags.plus(this->gp[esp], alloc_bytes, 4);
        this->ret(0x247088u, 0u);
        this->publish(0x247088u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_find_first_unit::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class NextObject>
bool bridge(State &s, Reference reference, NextObject next_object) {
    return run_owner(s, 0x247020u, 0x247088u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, NextObject>(v, c, t, next_object);
        });
}
} // namespace halo2::native_observer_find_first_unit_detail
