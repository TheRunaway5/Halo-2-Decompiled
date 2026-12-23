#pragma once
// Boundary adapter for resolving a datum handle against a datum table, 16E940.
#include "rendering/effects/native_tu15_effect_particle_frame_lookup_datum_slot_by_handle_systems.hpp"
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"

namespace halo2::native_effect_particle_frame_lookup_datum_slot_by_handle_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_effect_particle_frame_lookup_datum_slot_by_handle;
using Access = logic::effect_particle_frame_lookup_datum_slot_by_handle::Access;
using Outcome = logic::effect_particle_frame_lookup_datum_slot_by_handle::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_LOOKUP_DATUM_SLOT_BY_HANDLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_LOOKUP_DATUM_SLOT_BY_HANDLE"); return v; }
enum Branch : unsigned { invalid_handle, out_of_range, empty_slot, salt_mismatch, matched, branch_count };
static_assert(unsigned(Outcome::matched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame lookup_datum_slot_by_handle"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16e94au, 0x16e959u, 0x16e95fu, 0x16e962u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_salt_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::max_count_r:
        case Access::datum_size_r: this->gp[ecx] = v; break;
        case Access::slot_salt_r: set_low_word(this->gp[edx], v); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t table_ptr() const { return this->gp[esi]; }
    std::uint32_t begin() {
        this->push(0x16e940u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[edi];
    }
    bool is_invalid_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    std::uint32_t check_index_range(std::uint32_t handle, std::uint32_t max_count) {
        this->gp[edx] = handle;
        this->gp[edx] = this->flags.logic(this->gp[edx] & 0xffffu, 4);
        this->flags.minus(this->gp[edx], max_count, 4);
        return this->gp[edx];
    }
    bool index_out_of_range() const { return this->flags.sf == this->flags.of; }
    std::uint32_t scale_index(std::uint32_t stride, std::uint32_t index) {
        this->gp[ecx] = this->flags.product(stride, index);
        return this->gp[ecx];
    }
    std::uint32_t add_data_base(std::uint32_t offset, std::uint32_t data) {
        this->gp[ecx] = this->flags.plus(offset, data, 4);
        return this->gp[ecx];
    }
    bool is_empty_salt(std::uint16_t salt) {
        this->flags.logic(salt & salt, 2);
        return this->flags.zf;
    }
    bool compare_salt(std::uint16_t salt) {
        this->gp[edx] = sx16(salt);
        this->gp[edi] = this->flags.right(this->gp[edi], 16u, 4, true);
        this->flags.minus(this->gp[edx], this->gp[edi], 4);
        return this->flags.zf;
    }
    void select_slot(std::uint32_t slot) { this->gp[eax] = slot; }
    void finish() {
        this->gp[edi] = this->pop(0x16e976u);
        this->ret(0x16e977u, 0u);
        this->publish(0x16e977u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_lookup_datum_slot_by_handle::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return native_observed_effect::run(s, true, 0x16e940u, 0x16e977u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_lookup_datum_slot_by_handle_detail
