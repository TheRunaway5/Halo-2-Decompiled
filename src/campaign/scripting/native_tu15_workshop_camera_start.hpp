#pragma once
// Boundary adapter for workshop camera-start script builtin, 2B27B0
// (native_tu15_workshop_camera_start_systems.hpp).
// ABI: stdcall(int16 fn_index, uint32 thread_index, uint32 eval_flag) (RET 12).
// Dispatches 0x212010, 0x16EDD0, 0x211DA0.
// HALO2_REFERENCE_WORKSHOP_CAMERA_START=1 restores the translated body.
// HALO2_VERIFY_WORKSHOP_CAMERA_START=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/scripting/native_tu15_workshop_camera_start_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_camera_start_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_camera_start;
using Access = logic::workshop_camera_start::Access;
using Outcome = logic::workshop_camera_start::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_CAMERA_START"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_CAMERA_START"); return v; }
enum Branch : unsigned { no_args, started_camera, branch_count };
static_assert(unsigned(Outcome::started_camera) == Branch::started_camera);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop camera start"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b27b0u, 0x2b27b5u, 0x2b27bcu, 0x2b27c1u, 0x2b27c9u, 0x2b27dau, 0x2b27ddu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::camera_arg_0_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t fn_index_arg_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t eval_flag_arg_addr() const { return this->gp[esp] + 0xcu; }
    void push_esi() { this->push(0x2b27c0u, this->gp[esi]); }
    std::uint32_t thread_index_arg_addr() const { return this->gp[esp] + 0xcu; }

    void push_eval_flag_and_types(std::uint32_t eval_flag, std::uint32_t param_types_addr) {
        this->push(0x2b27c5u, eval_flag);
        this->gp[edx] = param_types_addr;
    }

    std::uint32_t call_eval_args(std::uint32_t param_types_addr, std::uint32_t param_count, std::uint32_t thread_idx) {
        this->push(0x2b27cdu, param_types_addr);
        this->push(0x2b27ceu, param_count);
        this->push(0x2b27cfu, thread_idx);
        this->call(0x2b27d0u, 0x2b27d5u, logic::hs_eval_args_target,
                   [&](State &st) { dispatch_child(st, logic::hs_eval_args_target, 0x2b27d0u, false); });
        return this->gp[eax];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void push_ebx() { this->push(0x2b27d9u, this->gp[ebx]); }

    void call_camera_start_and_return(std::uint32_t thread_idx) {
        this->push(0x2b27dfu, logic::invalid_datum);
        this->push(0x2b27e1u, logic::invalid_datum);
        this->call(0x2b27e3u, 0x2b27e8u, logic::camera_start_target,
                   [&](State &st) { dispatch_child(st, logic::camera_start_target, 0x2b27e3u, false); });
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread_idx;
        this->call(0x2b27ecu, 0x2b27f1u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2b27ecu, false); });
        this->gp[ebx] = this->pop(0x2b27f1u);
        finish_no_args();
    }

    void finish_no_args() {
        this->gp[esi] = this->pop(0x2b27f2u);
        this->ret(0x2b27f3u, 12u);
        this->publish(0x2b27f3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case fn_index_arg:
        case param_count_read:
            gp[eax] = logic::widen16(v);
            break;
        case fn_def_ptr_read:
        case camera_arg_0_read:
            gp[eax] = v;
            break;
        case eval_flag_arg:
            gp[ecx] = v;
            break;
        case thread_index_arg:
            gp[esi] = v;
            break;
        case camera_arg_1_read:
            gp[ebx] = v;
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_camera_start::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2b27b0u, 0x2b27f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_workshop_camera_start_detail
