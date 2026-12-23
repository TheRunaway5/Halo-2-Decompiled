#pragma once
// Boundary adapter for stream descriptor reset, 848B0
// (native_tu15_ui_script_startup_reset_stream_descriptor_systems.hpp).
// ABI: eax = descriptor, ecx = backing_ptr, stack(mode16, context, callback), RET 12.
#include "ui/native_tu15_ui_script_startup_reset_stream_descriptor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_stream_descriptor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_stream_descriptor;
using Access = logic::ui_script_startup_reset_stream_descriptor::Access;
using Outcome = logic::ui_script_startup_reset_stream_descriptor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_STREAM_DESCRIPTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_STREAM_DESCRIPTOR"); return v; }
enum Branch : unsigned { reset, branch_count };
static_assert(unsigned(Outcome::reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset stream descriptor"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x848b0u, 0x848b2u, 0x848b7u, 0x848bbu, 0x848bfu, 0x848c2u, 0x848c9u,
    0x848d2u, 0x848d6u, 0x848dau, 0x848deu, 0x848e2u, 0x848e9u, 0x848f0u,
    0x848f3u, 0x848f6u, 0x848fbu, 0x848fdu, 0x84900u, 0x84904u, 0x8490au, 0x84911u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cursor_1c_final_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::mode_arg_r: this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | (v & 0xffffu); break;
        case Access::context_arg_r:
        case Access::callback_arg_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t descriptor_ptr() const { return this->gp[eax]; }
    std::uint32_t backing_ptr() const { return this->gp[ecx]; }
    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    void begin_zero_phase() {
        this->push(0x848c6u, this->gp[ebx]);
        this->at(0x848c7u);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }

    std::uint32_t prepare_cursor_block(std::uint32_t addr) {
        this->push(0x848ccu, this->gp[edi]);
        this->at(0x848cdu);
        this->gp[ecx] = addr;
        this->at(0x848d0u);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        return addr;
    }

    void select_cursor_base(std::uint32_t addr) {
        this->at(0x848f9u);
        this->gp[ebx] = addr;
    }

    void pop_saved_cursor_zero() {
        this->gp[edi] = this->pop(0x84903u);
    }

    void finish() {
        this->gp[ebx] = this->pop(0x84914u);
        this->ret(0x84915u, logic::kStackCleanupBytes);
        this->publish(0x84915u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_stream_descriptor::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x848b0u, 0x84915u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_reset_stream_descriptor_detail
