#pragma once
// Boundary adapter for object damage receiver registration, E89B0
// (native_tu15_damage_receiver_register_systems.hpp).
// ABI: [ESP+4] = object_datum (RET 4); dispatches 0xBBE00, direct run_1e9290.
// HALO2_REFERENCE_DAMAGE_RECEIVER_REGISTER=1 restores the translated body.
// HALO2_VERIFY_DAMAGE_RECEIVER_REGISTER=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_damage_receiver_register_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_damage_receiver_register_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_damage_receiver_register;
using Access = logic::damage_receiver_register::Access;
using Outcome = logic::damage_receiver_register::Outcome;
using Kept = logic::damage_receiver_register::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DAMAGE_RECEIVER_REGISTER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DAMAGE_RECEIVER_REGISTER"); return v; }
enum Branch : unsigned { no_receiver_tag, receiver_flag_clear, registered, branch_count };
static_assert(unsigned(Outcome::registered) == Branch::registered);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Damage receiver register"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0xe89b0u, 0xe89b6u, 0xe89beu, 0xe89ccu, 0xe89d0u,
    0xe89d2u, 0xe89e2u, 0xe89e6u, 0xe89f1u, 0xe8a0cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::receiver_param_read) + 1u);

template<class State, class Dispatch, class CreateChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    CreateChild &create_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, CreateChild &cc)
        : Port<State>(s, c, t, {}), dispatch(d), create_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0xe89bcu, gp[ebx]);
        this->push(0xe89bdu, gp[ebp]);
    }

    std::uint32_t object_arg_addr() const { return this->gp[esp] + 0x18u; }

    std::uint32_t slot_triple_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t tag_offset_and_save_edi(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        this->push(0xe89e1u, gp[edi]);
        return gp[ecx];
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    bool test_receiver_enabled(std::uint32_t flags_dw) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(flags_dw, logic::receiver_enabled_bit_shift, 4, false);
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    void call_object_position(Kept &kept) {
        auto &gp = this->gp;
        this->push(0xe89feu, gp[esi]);
        gp[esi] = gp[esp] + 0x10u;
        gp[eax] = kept.object_datum;
        auto child = [&](State &v) { dispatch(v, logic::object_position_target, 0xe8a05u, false); };
        this->call(0xe8a05u, 0xe8a0au, logic::object_position_target, child);
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
    }

    void zero_ecx() { this->gp[ecx] = this->flags.logic(0u, 4); }

    void call_receiver_create(std::uint32_t param, const Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = kept.pos_buf;
        this->push(0xe8a15u, param & 0xffffu);
        this->push(0xe8a16u, kept.receiver_tag);
        this->push(0xe8a17u, kept.object_datum);
        this->call(0xe8a18u, 0xe8a1du, logic::receiver_create_target, create_child);
    }

    void pop_esi() { this->gp[esi] = this->pop(0xe8a1du); }

    void close_frame() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe8a1eu);
        gp[ebp] = this->pop(0xe8a1fu);
        gp[ebx] = this->pop(0xe8a20u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xe8a24u, 4u);
        this->publish(0xe8a24u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_array_ptr:
        case object_tag_datum:
            gp[ecx] = v;
            break;
        case object_headers_ptr:
        case tag_instances_ptr:
            gp[edx] = v;
            break;
        case object_datum_arg:
            gp[ebp] = v;
            break;
        case object_ptr_read:
        case tag_flags_read:
            gp[eax] = v;
            break;
        case tag_def_ptr:
            gp[edi] = v;
            break;
        case receiver_tag_read:
            gp[ebx] = v;
            break;
        case receiver_param_read:
            set_low_word(gp[ecx], v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::damage_receiver_register::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class CreateChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, CreateChild create_child) {
    return run_owner(s, 0xe89b0u, 0xe8a24u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CreateChild>(v, c, t, dispatch, create_child);
        });
}
} // namespace halo2::native_damage_receiver_register_detail
