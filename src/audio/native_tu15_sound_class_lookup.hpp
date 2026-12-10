#pragma once
// Boundary adapter for sound class entry lookup, 228220
// (native_tu15_sound_class_lookup_systems.hpp).
// ABI: [ESP+4] = int16 class_index (RET 4); returns class entry ptr in EAX.
// HALO2_REFERENCE_SOUND_CLASS_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_SOUND_CLASS_LOOKUP=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_class_lookup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_class_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_class_lookup;
using Access = logic::sound_class_lookup::Access;
using Outcome = logic::sound_class_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CLASS_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CLASS_LOOKUP"); return v; }
enum Branch : unsigned { has_sound_globals, null_sound_globals, branch_count };
static_assert(unsigned(Outcome::null_sound_globals) == Branch::null_sound_globals);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound class lookup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x228220u, 0x228225u, 0x22822fu, 0x228239u, 0x22823cu, 0x22824au, 0x22824eu, 0x228253u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::classes_block_ptr) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool test_non_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    std::uint32_t zero_sg_ptr() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    std::uint32_t tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t class_index_arg_addr() const { return this->gp[esp] + 4u; }

    void compute_entry_ptr(std::uint32_t class_idx, std::uint32_t classes_base) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(class_idx, logic::sound_class_entry_stride);
        gp[eax] = this->flags.plus(gp[eax], classes_base, 4);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case globals_tag_ptr:
        case sound_globals_ptr:
        case sound_classes_datum:
            gp[eax] = v;
            break;
        case sound_globals_count:
        case tag_instances_ptr:
        case classes_block_ptr:
            gp[ecx] = v;
            break;
        case sound_classes_def_ptr:
            gp[edx] = v;
            break;
        case class_index_arg:
            gp[eax] = logic::widen16(v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_class_lookup::find(memory, *this);
        this->reached(unsigned(outcome));
        this->ret(0x22825bu, 4u);
        this->publish(0x22825bu);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x228220u, 0x22825bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_class_lookup_detail
