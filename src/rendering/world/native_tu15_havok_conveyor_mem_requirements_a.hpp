#pragma once
// Boundary adapter for Havok conveyor memory requirements wrapper A, 31F740
// (native_tu15_havok_conveyor_mem_requirements_a_systems.hpp).
// ABI: ECX = constraint_data_ptr, [ESP+4] = out_info_ptr -> RET 4.
// HALO2_REFERENCE_HAVOK_CONVEYOR_MEM_REQUIREMENTS_A=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_A=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_a_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_mem_requirements_a_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_conveyor_mem_requirements_a;
using Access = logic::havok_conveyor_mem_requirements_a::Access;
using Outcome = logic::havok_conveyor_mem_requirements_a::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONVEYOR_MEM_REQUIREMENTS_A"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_A"); return v; }
enum Branch : unsigned { computed, branch_count };
static_assert(unsigned(Outcome::computed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok conveyor mem requirements A"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x31f741u, // arg_out_ptr_read
    0x31f74bu, // runtime_bytes_read
    0x31f74bu, // runtime_bytes_write
};

template<class State, class BaseReq> struct Adapter : Port<State> {
    BaseReq &base_req;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BaseReq &br)
        : Port<State>(s, c, t, {}), base_req(br) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    void push_esi() { this->push(0x31f740u, this->gp[esi]); }

    void call_base_mem_req(std::uint32_t out) {
        this->push(0x31f745u, out);
        this->call(0x31f746u, 0x31f74bu, 0x325e90u, base_req);
    }

    std::uint32_t add_extra_runtime(std::uint32_t base_rt, std::uint32_t extra) {
        return this->flags.plus(base_rt, extra, 4);
    }

    void finish() {
        this->gp[esi] = this->pop(0x31f74fu);
        this->ret(0x31f750u, logic::ret_pop_bytes);
        this->publish(0x31f750u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::arg_out_ptr_read) this->gp[esi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_conveyor_mem_requirements_a::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class BaseReq>
bool bridge(State &s, Reference reference, BaseReq base_req) {
    return run_owner(s, 0x31f740u, 0x31f750u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, BaseReq>(v, c, t, base_req); });
}
} // namespace halo2::native_havok_conveyor_mem_requirements_a_detail
