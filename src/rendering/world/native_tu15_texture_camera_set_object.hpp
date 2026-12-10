#pragma once
// Boundary adapter for texture camera set object (255E0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_set_object_systems.hpp"
#include <atomic>
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_texture_camera_set_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_set_object;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SET_OBJECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_SET_OBJECT"); return v; }

enum Branch : unsigned {
    globals_null,
    object_none,
    fov_zero_default,
    fov_clamped_min,
    fov_clamped_max,
    fov_in_range,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera set object"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x255e0u, 0x255f7u, 0x25601u, 0x25615u, 0x2561bu, 0x2561eu,
    0x2562bu, 0x2562fu, 0x25649u, 0x25652u, 0x25660u, 0x25667u,
    0x2566du, 0x25675u, 0x25682u, 0x2568fu, 0x2569bu, 0x256b5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_object_write) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::scenario_ptr_read:
        case Access::scenario_names_read:
            gp[Register::edx] = v; break;
        case Access::object_table_ptr_read:
        case Access::object_table_data_read:
        case Access::marker_arg_read:
            gp[Register::ecx] = v; break;
        case Access::object_entry_read:
            gp[Register::eax] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_object() const { return this->gp[Register::esi]; }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }

    void rep_stosd(std::uint32_t pc) {
        auto &gp = this->gp;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(pc, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void begin_and_clear_state(std::uint32_t scenario) {
        auto &gp = this->gp;
        this->push(0x255e6u, gp[Register::edi]);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        this->flags.logic(scenario & scenario, 4);
        gp[Register::ecx] = logic::state_dwords;
        gp[Register::edi] = logic::state_addr;
        rep_stosd(0x255f5u);
    }
    bool object_is_none() {
        this->flags.minus(this->gp[Register::esi], logic::invalid_datum, 4);
        return this->flags.zf;
    }
    void clear_state_again() {
        auto &gp = this->gp;
        gp[Register::ecx] = logic::state_dwords;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::edi] = logic::state_addr;
        rep_stosd(0x256b3u);
    }
    std::uint32_t compute_object_slot() {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::esi] & 0xffffu, 4);
        gp[Register::eax] = gp[Register::eax] + gp[Register::eax] * 2u;
        return gp[Register::eax];
    }
    void copy_object_name(std::uint32_t names_base, std::uint32_t name_idx_raw) {
        auto &gp = this->gp;
        gp[Register::eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(name_idx_raw & 0xffffu)));
        gp[Register::ecx] = gp[Register::eax] + gp[Register::eax] * 8u;
        this->push(0x25639u, 0x20u);
        gp[Register::eax] = names_base + gp[Register::ecx] * 4u;
        this->push(0x2563eu, gp[Register::eax]);
        this->push(0x2563fu, logic::state_addr + 4u);
        this->call(0x25644u, 0x25649u, logic::strncpy_target,
                   [&](State &v) { dispatch(v, logic::strncpy_target, 0x25644u, false); });
    }
    void load_fov_and_zero(std::uint32_t fov_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(fov_bits));
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
    }
    void finish_copy_and_test_fov() {
        auto &gp = this->gp;
        gp[Register::esp] = this->flags.plus(gp[Register::esp], 0xcu, 4);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        gp[Register::eax] = (gp[Register::eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
    }
    bool fov_nonzero_or_nan() const { return this->flags.pf; }
    bool fov_below_min(std::uint32_t min_bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(min_bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool fov_le_max(std::uint32_t max_bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(max_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return this->flags.cf || this->flags.zf;
    }
    void mark_globals_null() { this->reached(Branch::globals_null); }
    void mark_object_none() { this->reached(Branch::object_none); }
    void mark_fov_zero() { this->reached(Branch::fov_zero_default); }
    void mark_fov_min() { this->reached(Branch::fov_clamped_min); }
    void mark_fov_max() { this->reached(Branch::fov_clamped_max); }
    void mark_fov_in_range() { this->reached(Branch::fov_in_range); }
    void return_exit_clamped() {
        this->gp[Register::edi] = this->pop(0x25697u);
        this->ret(0x25698u, 8u);
        this->publish(0x25698u);
    }
    void return_exit_direct() {
        this->gp[Register::edi] = this->pop(0x256a3u);
        this->ret(0x256a4u, 8u);
        this->publish(0x256a4u);
    }
    void return_exit_default() {
        this->gp[Register::edi] = this->pop(0x256bfu);
        this->ret(0x256c0u, 8u);
        this->publish(0x256c0u);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x255e0u, 0x256c0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_texture_camera_set_object_detail
