#pragma once
// Boundary adapter for CTF flag position query, FCE50
// (native_tu15_ctf_flag_position_systems.hpp).
// ABI: EAX = object_handle, ECX = out_pos; dispatches BAD60 or BBE00.
// HALO2_REFERENCE_CTF_FLAG_POSITION=1 restores the translated body.
// HALO2_VERIFY_CTF_FLAG_POSITION=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/multiplayer/native_tu15_ctf_flag_position_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_flag_position_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_flag_position;
using Access = logic::ctf_flag_position::Access;
using Outcome = logic::ctf_flag_position::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_FLAG_POSITION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_FLAG_POSITION"); return v; }
enum Branch : unsigned { attached_marker_pos, unattached_world_pos, branch_count };
static_assert(unsigned(Outcome::unattached_world_pos) == Branch::unattached_world_pos);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF flag position"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xfce50u, 0xfce56u, 0xfce6au, 0xfce6eu, 0xfce77u,
    0xfce91u, 0xfce95u, 0xfce99u, 0xfce9du, 0xfce9fu, 0xfcea3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_z_store) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t enter_and_index(std::uint32_t object_handle, std::uint32_t out_pos) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0xfce5cu, gp[esi]);
        gp[esi] = out_pos;
        gp[ecx] = object_handle;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx] * 4u;
    }

    void query_world_pos() {
        auto child = [&](State &v) { dispatch(v, logic::world_pos_target, 0xfceabu, false); };
        this->call(0xfceabu, 0xfceb0u, logic::world_pos_target, child);
    }

    void query_marker_pos(std::uint32_t carrier) {
        auto &gp = this->gp;
        this->push(0xfce7du, gp[ebx]);
        this->push(0xfce7eu, 1u);
        this->push(0xfce80u, logic::flag_marker_string_id);
        this->push(0xfce85u, carrier);
        set_low_byte(gp[ecx], this->flags.logic(0u, 1));
        gp[ebx] = gp[esp] + 0x14u;
        auto child = [&](State &v) { dispatch(v, logic::marker_query_target, 0xfce8cu, false); };
        this->call(0xfce8cu, 0xfce91u, logic::marker_query_target, child);
    }

    std::uint32_t marker_result_addr(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t out_pos_reg() const { return this->gp[esi]; }
    void pop_ebx() { this->gp[ebx] = this->pop(0xfcea2u); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case headers_ptr:
        case headers_data:
        case marker_y_load:
            gp[edx] = v;
            break;
        case object_ptr:
        case marker_x_load:
            gp[ecx] = v;
            break;
        case attach_flags:
            this->flags.logic((v & 0xffu) & logic::flag_attached_bit, 1);
            break;
        case carrier_handle:
        case marker_z_load:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        auto &gp = this->gp;
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_flag_position::query(memory, *this, gp[eax], gp[ecx]);
        this->reached(unsigned(outcome));
        const std::uint32_t pop_pc = (outcome == Outcome::attached_marker_pos) ? 0xfcea6u : 0xfceb0u;
        const std::uint32_t ret_pc = (outcome == Outcome::attached_marker_pos) ? 0xfceaau : 0xfceb4u;
        gp[esi] = this->pop(pop_pc);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0xfce50u, 0xfceb4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_ctf_flag_position_detail
