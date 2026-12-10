#pragma once
// Boundary adapter for object cinematic-control flag mutator, BDF70
// (native_tu15_object_set_cinematic_flag_systems.hpp).
// ABI: EAX = object_datum, [ESP+4] = enable (byte) -> void (RET 4).
// HALO2_REFERENCE_OBJECT_SET_CINEMATIC_FLAG=1 restores the translated body.
// HALO2_VERIFY_OBJECT_SET_CINEMATIC_FLAG=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_object_set_cinematic_flag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_set_cinematic_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_set_cinematic_flag;
using Access = logic::object_set_cinematic_flag::Access;
using Outcome = logic::object_set_cinematic_flag::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_SET_CINEMATIC_FLAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_SET_CINEMATIC_FLAG"); return v; }
enum Branch : unsigned { invalid_datum_noop, flag_set, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) == Branch::flag_cleared);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object set cinematic flag"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::objects_array_read: return 0xbdf75u;
        case Access::objects_data_read: return 0xbdf7bu;
        case Access::enable_arg_read: return 0xbdf7eu;
        case Access::object_ptr_read: return 0xbdf8au;
        case Access::flags_read: return 0xbdf93u;
        case Access::flags_set_write: return 0xbdf9du;
        case Access::flags_clear_write: return 0xbdfa8u;
        }
        return 0xbdf70u;
    }

    bool is_invalid_datum(std::uint32_t datum, std::uint32_t inv) {
        this->flags.minus(datum, inv, 4);
        return this->flags.zf;
    }

    std::uint32_t scale_datum_index(std::uint32_t datum) {
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax];
    }

    std::uint32_t add_flags_offset(std::uint32_t obj, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(obj, off, 4);
        return this->gp[eax];
    }

    bool test_enable_byte(std::uint32_t enable) {
        this->flags.logic((enable & 0xffu) & (enable & 0xffu), 1);
        return !this->flags.zf;
    }

    std::uint32_t set_bit(std::uint32_t cur, std::uint32_t mask) {
        this->gp[ecx] = this->flags.logic(cur | mask, 4);
        return this->gp[ecx];
    }

    std::uint32_t clear_bit(std::uint32_t cur, std::uint32_t mask) {
        this->gp[ecx] = this->flags.logic(cur & mask, 4);
        return this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::objects_array_read: this->gp[ecx] = value; break;
        case Access::objects_data_read: this->gp[edx] = value; break;
        case Access::enable_arg_read:
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
            break;
        case Access::object_ptr_read: this->gp[eax] = value; break;
        case Access::flags_read: this->gp[ecx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_set(std::uint32_t cleanup_bytes) {
        this->ret(0xbdf9fu, cleanup_bytes);
        this->publish(0xbdf9fu);
    }

    void finish_clear_or_noop(std::uint32_t cleanup_bytes) {
        this->ret(0xbdfaau, cleanup_bytes);
        this->publish(0xbdfaau);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_set_cinematic_flag::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xbdf70u, 0xbdfaau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_set_cinematic_flag_detail
