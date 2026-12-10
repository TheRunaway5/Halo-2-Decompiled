#pragma once
// Boundary adapter for sound COM/reference-counted release helper, 383E0A
// (native_tu15_sound_com_ref_release_systems.hpp).
// ABI: stdcall (void *obj) -> EAX = remaining refcount (RET 4).
// HALO2_REFERENCE_SOUND_COM_REF_RELEASE=1 restores the translated body.
// HALO2_VERIFY_SOUND_COM_REF_RELEASE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_com_ref_release_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_com_ref_release_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_com_ref_release;
using Access = logic::sound_com_ref_release::Access;
using Outcome = logic::sound_com_ref_release::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_COM_REF_RELEASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_COM_REF_RELEASE"); return v; }
enum Branch : unsigned { already_zero, decremented_alive, destroyed_at_zero, branch_count };
static_assert(unsigned(Outcome::destroyed_at_zero) == Branch::destroyed_at_zero);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound COM ref release"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::obj_arg_read: return 0x383e0au;
        case Access::ref_count_read: return 0x383e0eu;
        case Access::ref_count_write: return 0x383e16u;
        case Access::vtable_read: return 0x383e1bu;
        case Access::destroy_fn_read: return 0x383e1eu;
        case Access::remaining_ref_read: return 0x383e25u;
        }
        return 0x383e0au;
    }

    bool test_nonzero_count(std::uint32_t count) {
        this->flags.logic(count & count, 4);
        return !(this->flags.cf || this->flags.zf);
    }

    std::uint32_t dec_count(std::uint32_t count) {
        this->gp[eax] = this->flags.increment(count, 4, true);
        return this->gp[eax];
    }

    bool is_zero_flag() const { return this->flags.zf; }

    void push_obj_arg(std::uint32_t obj) { this->push(0x383e1du, obj); }

    void call_destroy_and_zero(std::uint32_t fn) {
        this->call_routed(route, 0x383e1eu, 0x383e21u, fn);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::obj_arg_read: this->gp[ecx] = value; break;
        case Access::ref_count_read:
        case Access::vtable_read:
        case Access::remaining_ref_read:
            this->gp[eax] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->ret(0x383e28u, cleanup_bytes);
        this->publish(0x383e28u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_com_ref_release::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x383e0au, 0x383e28u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_sound_com_ref_release_detail
