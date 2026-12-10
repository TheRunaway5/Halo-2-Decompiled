#pragma once
// Boundary adapter for shadow sort array swap, 166C30
// (native_tu15_shadow_array_swap_systems.hpp).
// ABI: AX = first index, CX = second index, EDX = descriptor; EBX, ESI, EDI saved.
// HALO2_REFERENCE_SHADOW_ARRAY_SWAP=1 restores the translated body.
// HALO2_VERIFY_SHADOW_ARRAY_SWAP=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/shadows/native_tu15_shadow_array_swap_systems.hpp"

namespace halo2::native_shadow_array_swap_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_shadow_array_swap;
using Access = logic::shadow_array_swap::Access;
using Outcome = logic::shadow_array_swap::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SHADOW_ARRAY_SWAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SHADOW_ARRAY_SWAP"); return v; }
enum Branch : unsigned { swapped, branch_count };
static_assert(unsigned(Outcome::swapped) == Branch::swapped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Shadow array swap"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x166c32u, 0x166c3bu, 0x166c3fu, 0x166c42u, 0x166c45u, 0x166c48u,
    0x166c4bu, 0x166c4eu, 0x166c52u, 0x166c56u, 0x166c5au, 0x166c5du,
    0x166c61u, 0x166c64u, 0x166c67u, 0x166c6au, 0x166c6du, 0x166c70u,
    0x166c73u, 0x166c76u, 0x166c7au, 0x166c7eu, 0x166c82u, 0x166c85u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_index_second_write) + 1u);

inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case primary_keys_ptr_a:
        case primary_keys_ptr_b:
        case primary_indices_ptr_a:
        case primary_indices_ptr_b:
        case secondary_keys_ptr_a:
        case secondary_keys_ptr_b:
        case secondary_indices_ptr_a:
            gp[esi] = v;
            break;
        case secondary_indices_ptr_b:
            gp[eax] = v;
            break;
        case primary_key_second_read:
        case secondary_key_second_read:
            gp[ebx] = v;
            break;
        case primary_key_first_read:
        case secondary_key_first_read:
            gp[edi] = v;
            break;
        case primary_index_first_read:
        case secondary_index_first_read:
            set_low_word(gp[edi], v);
            break;
        case primary_index_second_read:
        case secondary_index_second_read:
            set_low_word(gp[ebx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void widened_indices(std::uint32_t first, std::uint32_t second) {
        this->gp[eax] = first;
        this->gp[ecx] = second;
    }

    void save_edi() { this->push(0x166c3eu, this->gp[edi]); }

    void run() {
        auto &gp = this->gp;
        this->push(0x166c30u, gp[ebx]);
        this->push(0x166c31u, gp[esi]);
        Memory<Adapter> memory{*this};
        const auto outcome = logic::shadow_array_swap::swap(
            memory, *this, gp[edx], static_cast<std::uint16_t>(gp[eax]), static_cast<std::uint16_t>(gp[ecx]));
        this->reached(unsigned(outcome));
        gp[edi] = this->pop(0x166c89u);
        gp[esi] = this->pop(0x166c8au);
        gp[ebx] = this->pop(0x166c8bu);
        this->ret(0x166c8cu, 0u);
        this->publish(0x166c8cu);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x166c30u, 0x166c8cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_shadow_array_swap_detail
