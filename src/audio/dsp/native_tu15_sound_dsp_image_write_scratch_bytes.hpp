#pragma once
// Boundary adapter for sound DSP image write scratch bytes (38DE59).
#include "audio/dsp/native_tu15_sound_dsp_image_write_scratch_bytes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_write_scratch_bytes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_write_scratch_bytes;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_WRITE_SCRATCH_BYTES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_WRITE_SCRATCH_BYTES"); return v; }

enum Branch : unsigned { df_forward, df_reverse, tail_bytes, aligned_only, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image write scratch bytes"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x38de5bu, 0x38de5eu, 0x38de63u, 0x38de68u, 0x38de6au };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::off_arg_read) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::buf_desc_read) this->gp[Register::eax] = v;
        else if (a == Access::len_arg_read) this->gp[Register::ecx] = v;
        else if (a == Access::src_arg_read) this->gp[Register::esi] = v;
        else if (a == Access::dst_base_read) this->gp[Register::edi] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t move_ecx_to_eax() { this->gp[Register::eax] = this->gp[Register::ecx]; return this->gp[Register::eax]; }
    void push_esi() { this->push(0x38de62u, this->gp[Register::esi]); }
    void push_edi() { this->push(0x38de67u, this->gp[Register::edi]); }
    void copy_bytes_and_return(std::uint32_t base, std::uint32_t off, std::uint32_t len) {
        auto &gp = this->gp;
        gp[Register::edi] = this->flags.plus(base, off, 4);
        gp[Register::eax] = len;
        gp[Register::ecx] = this->flags.right(len, 2u, 4, false);
        const bool rev = (this->s.other_flags & 1024u) != 0u;
        this->reached(rev ? Branch::df_reverse : Branch::df_forward);
        const std::uint32_t d4 = rev ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38de73u, gp[Register::esi], 4);
            this->store(0x38de73u, gp[Register::edi], 4, x);
            gp[Register::esi] += d4;
            gp[Register::edi] += d4;
            --gp[Register::ecx];
        }
        gp[Register::ecx] = this->flags.logic(gp[Register::eax] & 3u, 4);
        this->reached(gp[Register::ecx] ? Branch::tail_bytes : Branch::aligned_only);
        const std::uint32_t d1 = rev ? 4294967295u : 1u;
        while (gp[Register::ecx]) {
            const auto x = this->read(0x38de7au, gp[Register::esi], 1);
            this->store(0x38de7au, gp[Register::edi], 1, x);
            gp[Register::esi] += d1;
            gp[Register::edi] += d1;
            --gp[Register::ecx];
        }
        gp[Register::edi] = this->pop(0x38de7cu);
        gp[Register::esi] = this->pop(0x38de7du);
        this->ret(0x38de7eu, 12u);
        this->publish(0x38de7eu);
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38de59u, 0x38de7eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_write_scratch_bytes_detail
