#pragma once
// Boundary adapter for dialogue admission weight evaluator, 217470
// (native_tu15_dialogue_admission_weight_systems.hpp).
// ABI: EBX = speaker_unit_datum, [ESP+4] = int16 vocalization_idx (RET 4);
// direct run_217310; returns weight float in XMM0.
// HALO2_REFERENCE_DIALOGUE_ADMISSION_WEIGHT=1 restores the translated body.
// HALO2_VERIFY_DIALOGUE_ADMISSION_WEIGHT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_dialogue_admission_weight_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>

namespace halo2::native_dialogue_admission_weight_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_dialogue_admission_weight;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::dialogue_admission_weight::Access;
using Outcome = logic::dialogue_admission_weight::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DIALOGUE_ADMISSION_WEIGHT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DIALOGUE_ADMISSION_WEIGHT"); return v; }
enum Branch : unsigned {
    null_globals,
    empty_ai_globals,
    invalid_dialogue_tag,
    null_dialogue_def,
    empty_active_list,
    no_qualifying_record,
    speaker_mismatch,
    speaker_matched,
    loop_cutoff_stop,
    loop_list_end,
    branch_count
};
static_assert(unsigned(Outcome::speaker_matched) == Branch::speaker_matched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Dialogue admission weight"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x217473u, 0x21747au, 0x217482u, 0x21748du, 0x21749bu,
    0x2174a1u, 0x2174adu, 0x2174bcu, 0x2174d2u, 0x2174d7u,
    0x2174dau, 0x2174e0u, 0x2174edu, 0x2174f3u, 0x2174f9u,
    0x2174fcu, 0x217500u, 0x21750eu, 0x217513u, 0x217523u,
    0x217529u, 0x21752fu, 0x217533u, 0x217537u, 0x217545u,
    0x21754bu, 0x21755bu, 0x217567u, 0x217575u, 0x217586u,
    0x21758cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::default_weight_reload) + 1u);

template<class State, class TeamHostileFn> struct Adapter : Port<State> {
    TeamHostileFn &team_hostile_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TeamHostileFn &th)
        : Port<State>(s, c, t, {}), team_hostile_fn(th) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_loop_cutoff_stop() { this->reached(Branch::loop_cutoff_stop); }
    void mark_loop_list_end() { this->reached(Branch::loop_list_end); }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    bool test_non_null(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t tag_offset_and_save_edi(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        this->push(0x2174bbu, gp[edi]);
        return gp[eax];
    }

    std::uint32_t slot_triple_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        return gp[edx];
    }

    void zero_eax() { this->gp[eax] = this->flags.logic(0u, 4); }
    void push_esi() { this->push(0x2174e7u, this->gp[esi]); }

    std::uint32_t call_team_hostile() {
        this->call(0x2174e8u, 0x2174edu, logic::team_hostile_target, team_hostile_fn);
        return this->gp[eax];
    }

    std::uint32_t compute_team_state(std::uint32_t side, std::uint32_t dlg_state) {
        auto &gp = this->gp;
        gp[eax] = logic::widen16(side);
        gp[eax] = this->flags.product(gp[eax], logic::team_state_stride);
        gp[eax] = this->flags.plus(gp[eax], dlg_state, 4);
        return gp[eax];
    }

    std::uint32_t compute_voc_offset(std::uint32_t voc_idx) {
        auto &gp = this->gp;
        gp[ecx] = voc_idx + voc_idx * 2u;
        gp[ecx] = this->flags.shift(gp[ecx], 5u, 4);
        return gp[ecx];
    }

    void cvtsi32_tick_rate(std::uint32_t tick_rate) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(tick_rate));
    }

    std::uint32_t mul_delay_float(std::uint32_t delay_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(delay_bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t x87_round_to_int(std::uint32_t float_bits) {
        this->s.fp.push(fp_math::ext(std::bit_cast<float>(float_bits)));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t result = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return result;
    }

    std::uint32_t add_cutoff_and_init_match(std::uint32_t cur_tick, std::uint32_t delay_i) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(cur_tick, delay_i, 4);
        gp[edx] = this->flags.logic(gp[edx] | logic::invalid_datum, 4);
        return gp[esi];
    }

    void push_ebp() { this->push(0x21754eu, this->gp[ebp]); }

    std::uint32_t record_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = this->flags.product(gp[ecx], logic::dialogue_record_stride);
        return gp[ecx];
    }

    std::uint32_t add_record_base(std::uint32_t off, std::uint32_t base) {
        this->gp[ecx] = this->flags.plus(off, base, 4);
        return this->gp[ecx];
    }

    bool is_gt_cutoff(std::uint32_t rec_tick, std::uint32_t cutoff_tick) {
        this->flags.minus(rec_tick, cutoff_tick, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t record_match(std::uint32_t cur_datum) {
        this->gp[edx] = cur_datum;
        return cur_datum;
    }

    bool cmp_match_invalid_and_pop_ebp(std::uint32_t last_match) {
        this->flags.minus(last_match, logic::invalid_datum, 4);
        this->gp[ebp] = this->pop(0x217572u);
        return this->flags.zf != 0;
    }

    std::uint32_t matched_record_offset(std::uint32_t last_match) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(last_match & 0xffffu, 4);
        gp[edx] = this->flags.product(gp[edx], logic::dialogue_record_stride);
        return gp[edx];
    }

    bool cmp_speaker_equal(std::uint32_t rec_speaker, std::uint32_t speaker_datum) {
        this->flags.minus(rec_speaker, speaker_datum, 4);
        return this->flags.zf != 0;
    }

    void close_full() {
        this->gp[esi] = this->pop(0x217592u);
        close_after_edi();
    }

    void close_after_edi() {
        this->gp[edi] = this->pop(0x217593u);
        close_early();
    }

    void close_early() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x217597u, 4u);
        this->publish(0x217597u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case globals_tag_ptr:
        case ai_globals_ptr_read:
        case dialogue_tag_datum_read:
        case object_array_ptr:
        case active_list_head_read:
        case record_next_read:
            gp[eax] = v;
            break;
        case default_weight_load:
        case matched_weight_load:
        case default_weight_reload:
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
            break;
        case ai_globals_count_read:
        case tag_instances_ptr:
        case object_headers_ptr:
        case dialogue_state_ptr:
        case delay_int_reload:
        case records_array_ptr:
            gp[ecx] = v;
            break;
        case dialogue_def_ptr:
        case vocalizations_ptr:
        case records_data_ptr:
            gp[edi] = v;
            break;
        case unit_object_ptr:
        case game_time_ptr:
            gp[edx] = v;
            break;
        case unit_team_read:
            set_low_word(gp[eax], v);
            break;
        case game_tick_read:
            gp[esi] = v;
            break;
        case tick_rate_read:
            gp[edx] = logic::widen16(v);
            break;
        case vocalization_idx_arg:
            gp[ecx] = logic::widen16(v);
            break;
        case record_tick_read:
            gp[ebp] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::dialogue_admission_weight::evaluate(memory, *this, this->gp[ebx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class TeamHostileFn>
bool bridge(State &s, Reference reference, TeamHostileFn team_hostile_fn) {
    return run_owner(s, 0x217470u, 0x217597u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TeamHostileFn>(v, c, t, team_hostile_fn); });
}
} // namespace halo2::native_dialogue_admission_weight_detail
