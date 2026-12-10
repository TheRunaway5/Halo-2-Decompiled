#pragma once
// Boundary adapter for Havok 6x128-bit vector block copy, 2F1DA0
// (native_tu15_havok_copy_vec6_systems.hpp).
// ABI: ECX = dst, [ESP+4] = src -> EAX = dst (RET 4).
// HALO2_REFERENCE_HAVOK_COPY_VEC6=1 restores the translated body.
// HALO2_VERIFY_HAVOK_COPY_VEC6=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_copy_vec6_systems.hpp"

namespace halo2::native_havok_copy_vec6_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_copy_vec6;
using Access = logic::havok_copy_vec6::Access;
using Outcome = logic::havok_copy_vec6::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_COPY_VEC6"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_COPY_VEC6"); return v; }
enum Branch : unsigned { copied, branch_count };
static_assert(unsigned(Outcome::copied) == Branch::copied);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok copy vec6"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::src_arg_read: return 0x2f1da2u;
        case Access::vec0_read: return 0x2f1da6u;
        case Access::vec0_write: return 0x2f1da9u;
        case Access::vec1_read: return 0x2f1dacu;
        case Access::vec1_write: return 0x2f1db0u;
        case Access::vec2_read: return 0x2f1db4u;
        case Access::vec2_write: return 0x2f1db8u;
        case Access::vec3_read: return 0x2f1dbcu;
        case Access::vec3_write: return 0x2f1dc0u;
        case Access::vec4_read: return 0x2f1dc4u;
        case Access::vec4_write: return 0x2f1dc8u;
        case Access::vec5_read: return 0x2f1dccu;
        case Access::vec5_write: return 0x2f1dd0u;
        }
        return 0x2f1da0u;
    }

    void save_dst_in_eax(std::uint32_t dst) { this->gp[eax] = dst; }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::src_arg_read) {
            this->gp[ecx] = value;
        }
    }

    void loaded_vector(Access, std::uint32_t, __m128 value) {
        this->s.xmm[0] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->ret(0x2f1dd4u, cleanup_bytes);
        this->publish(0x2f1dd4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_copy_vec6::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2f1da0u, 0x2f1dd4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_havok_copy_vec6_detail
