#pragma once
// Boundary adapter for AC97 sound page release wrapper, 387A1A
// (native_tu15_sound_ac97_page_release_systems.hpp).
// ABI: [ESP+4] = page_ptr; calls [0x41B644], subtracts EAX from [[0x3912A0]],
// tail-calls [0x41B60C].
// HALO2_REFERENCE_SOUND_AC97_PAGE_RELEASE=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_PAGE_RELEASE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_page_release_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_page_release_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_page_release;
using Access = logic::sound_ac97_page_release::Access;
using Outcome = logic::sound_ac97_page_release::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_PAGE_RELEASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_PAGE_RELEASE"); return v; }
enum Branch : unsigned { released, branch_count };
static_assert(unsigned(Outcome::released) == Branch::released);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 page release"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x387a1au, 0x387a1eu, 0x387a24u, 0x387a2au, 0x387a2au, 0x387a2cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_pages_fn) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t page_ptr_arg_addr() const { return this->gp[esp] + 4u; }
    void push_page_ptr(std::uint32_t page_ptr) { this->push(0x387a1au, page_ptr); }

    std::uint32_t call_query_pages(std::uint32_t target) {
        auto child = [&](State &v) { dispatch(v, target, 0x387a1eu, false); };
        this->call(0x387a1eu, 0x387a24u, target, child);
        return this->gp[eax];
    }

    std::uint32_t sub_page_count(std::uint32_t prev_count, std::uint32_t released_pages) {
        return this->flags.minus(prev_count, released_pages, 4);
    }

    void tail_call_free(std::uint32_t target) {
        this->reached(Branch::released);
        this->at(0x387a2cu);
        this->enter(target, [&](State &v) { dispatch(v, target, 0x387a2cu, true); });
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::page_counter_ptr) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        (void)logic::sound_ac97_page_release::release(memory, *this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x387a1au, 0x387a2cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_sound_ac97_page_release_detail
