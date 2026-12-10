#pragma once
// Boundary adapter for sound DSP image LFSR step (38DF59).
#include "audio/dsp/native_tu15_sound_dsp_image_lfsr_step_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_lfsr_step_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_lfsr_step;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_LFSR_STEP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_LFSR_STEP"); return v; }

enum Branch : unsigned { used_global_state, used_explicit_seed, output_copied, output_skipped, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image LFSR step"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38df59u, 0x38df5du, 0x38df67u, 0x38df6cu, 0x38df9eu, 0x38dfa8u, 0x38dfaeu, 0x38dfb6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_len_read) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::seed_lo_read || a == Access::global_lo_read || a == Access::out_len_read) this->gp[Register::ecx] = v;
        else if (a == Access::seed_hi_read || a == Access::global_hi_read) this->gp[Register::eax] = v;
        else if (a == Access::out_ptr_read) this->gp[Register::edi] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_edx() const { return this->gp[Register::edx]; }

    bool seed_is_zero(std::uint32_t lo, std::uint32_t hi) {
        this->gp[Register::edx] = this->flags.logic(lo | hi, 4);
        return this->flags.zf;
    }
    void shld32(std::uint32_t &dst, std::uint32_t src, std::uint32_t count) {
        const auto a = dst, b = src;
        const auto x = (a << count) | (b >> (32u - count));
        this->flags.cf = (a >> (32u - count)) & 1u;
        if (count == 1u) this->flags.of = ((x >> 31u) != this->flags.cf);
        this->flags.af = false;
        this->flags.result(x, 4);
        dst = x;
    }
    void shrd32(std::uint32_t &dst, std::uint32_t src, std::uint32_t count) {
        const auto a = dst, b = src;
        const auto x = (a >> count) | (b << (32u - count));
        this->flags.cf = (a >> (count - 1u)) & 1u;
        if (count == 1u) this->flags.of = ((a ^ x) >> 31u) != 0u;
        this->flags.af = false;
        this->flags.result(x, 4);
        dst = x;
    }
    void step_lfsr(std::uint32_t lo, std::uint32_t hi) {
        auto &gp = this->gp;
        this->push(0x38df72u, gp[Register::esi]);
        gp[Register::edx] = lo;
        gp[Register::esi] = hi;
        shld32(gp[Register::esi], gp[Register::edx], 2u);
        gp[Register::edx] = this->flags.shift(gp[Register::edx], 2u, 4);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] ^ gp[Register::ecx], 4);
        gp[Register::esi] = this->flags.logic(gp[Register::esi] ^ gp[Register::eax], 4);
        shld32(gp[Register::esi], gp[Register::edx], 1u);
        gp[Register::edx] = this->flags.shift(gp[Register::edx], 1u, 4);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = this->flags.shift(gp[Register::edx], 0x1cu, 4);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] ^ gp[Register::eax], 4);
        shrd32(gp[Register::ecx], gp[Register::eax], 1u);
        gp[Register::esi] = this->flags.logic(gp[Register::esi] ^ gp[Register::esi], 4);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] & 0x80000000u, 4);
        gp[Register::eax] = this->flags.right(gp[Register::eax], 1u, 4, false);
        this->push(0x38df9du, gp[Register::edi]);
    }
    std::uint32_t finish_lfsr_and_test_out(std::uint32_t out_ptr) {
        auto &gp = this->gp;
        gp[Register::esi] = this->flags.logic(gp[Register::esi] | gp[Register::ecx], 4);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] | gp[Register::eax], 4);
        this->flags.logic(out_ptr & out_ptr, 4);
        return gp[Register::esi];
    }
    void copy_output_bytes(std::uint32_t len) {
        auto &gp = this->gp;
        gp[Register::eax] = len;
        gp[Register::ecx] = this->flags.right(len, 2u, 4, false);
        gp[Register::esi] = logic::state_lo_addr;
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        const std::uint32_t d4 = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38dfc4u, gp[Register::esi], 4);
            this->store(0x38dfc4u, gp[Register::edi], 4, x);
            gp[Register::esi] += d4;
            gp[Register::edi] += d4;
            --gp[Register::ecx];
        }
        gp[Register::ecx] = this->flags.logic(gp[Register::eax] & 3u, 4);
        const std::uint32_t d1 = rev ? 4294967295u : 1u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38dfcbu, gp[Register::esi], 1);
            this->store(0x38dfcbu, gp[Register::edi], 1, x);
            gp[Register::esi] += d1;
            gp[Register::edi] += d1;
            --gp[Register::ecx];
        }
    }
    void epilogue_and_return() {
        this->gp[Register::edi] = this->pop(0x38dfcdu);
        this->gp[Register::esi] = this->pop(0x38dfceu);
        this->ret(0x38dfcfu, 16u);
        this->publish(0x38dfcfu);
    }
    void mark_used_global_state() { this->reached(Branch::used_global_state); }
    void mark_used_explicit_seed() { this->reached(Branch::used_explicit_seed); }
    void mark_output_copied() { this->reached(Branch::output_copied); }
    void mark_output_skipped() { this->reached(Branch::output_skipped); }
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38df59u, 0x38dfcfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_lfsr_step_detail
