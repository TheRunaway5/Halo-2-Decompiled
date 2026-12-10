#pragma once
// Boundary adapter for receiver transparent render request enqueue, 47860
// (native_tu15_receiver_request_enqueue_systems.hpp).
// ABI: ESI = pos_vec3_ptr, EDI = callback_pc, [ESP+4] = arg0, [ESP+8] = arg1 (RET 8).
// HALO2_REFERENCE_RECEIVER_REQUEST_ENQUEUE=1 restores the translated body.
// HALO2_VERIFY_RECEIVER_REQUEST_ENQUEUE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_receiver_request_enqueue_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_receiver_request_enqueue_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_receiver_request_enqueue;
using Access = logic::receiver_request_enqueue::Access;
using Outcome = logic::receiver_request_enqueue::Outcome;
using Kept = logic::receiver_request_enqueue::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECEIVER_REQUEST_ENQUEUE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECEIVER_REQUEST_ENQUEUE"); return v; }
enum Branch : unsigned {
    null_callback,
    alloc_failed_already_flagged,
    alloc_failed_set_flag,
    enqueued,
    branch_count
};
static_assert(unsigned(Outcome::enqueued) == Branch::enqueued);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Receiver request enqueue"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x47875u, 0x47879u, 0x47881u, 0x47886u, 0x4788eu,
    0x47893u, 0x4789bu, 0x478a1u, 0x478adu, 0x478b9u,
    0x478c8u, 0x478dbu, 0x478e0u, 0x478e5u, 0x478e7u,
    0x478eau, 0x478edu, 0x478f0u, 0x478f3u, 0x478f7u,
    0x478fbu, 0x478feu, 0x47901u, 0x47907u, 0x47910u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::overflow_flag_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool test_non_null(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    std::uint32_t call_queue_alloc(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::queue_alloc_target, 0x47868u, false); };
        this->call(0x47868u, 0x4786du, logic::queue_alloc_target, child);
        kept = {this->gp[esi], this->gp[edi]};
        return this->gp[eax];
    }

    void sub_delta_x(std::uint32_t px, std::uint32_t cx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(px));
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(cx)));
    }

    void sub_delta_y(std::uint32_t py, std::uint32_t cy) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(py));
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(cy)));
    }

    void sub_delta_z(std::uint32_t pz, std::uint32_t cz) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(pz));
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], _mm_set_ss(std::bit_cast<float>(cz)));
    }

    void mul_z_term(std::uint32_t fz) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(fz));
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[2]);
    }

    void mul_y_term(std::uint32_t fy) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(fy));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
    }

    void mul_x_term_and_zero_xmm0(std::uint32_t fx) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(fx));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
    }

    std::uint32_t finish_negated_depth() {
        this->s.xmm[3] = ordered_add_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[3] = ordered_add_ss(this->s.xmm[3], this->s.xmm[1]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[3]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t set_ecx_node_pos(std::uint32_t addr) {
        this->gp[ecx] = addr;
        return addr;
    }

    std::uint32_t arg0_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t arg1_addr() const { return this->gp[esp] + 8u; }

    void return_enqueued() {
        this->ret(0x47904u, 8u);
        this->publish(0x47904u);
    }

    void return_early() {
        this->ret(0x47917u, 8u);
        this->publish(0x47917u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case copy_pos_x_read:
        case copy_pos_y_read:
        case copy_pos_z_read:
        case arg1_read:
            gp[edx] = v;
            break;
        case arg0_read:
            gp[ecx] = v;
            break;
        case overflow_flag_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::receiver_request_enqueue::enqueue(memory, *this, this->gp[esi], this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x47860u, 0x47917u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_receiver_request_enqueue_detail
