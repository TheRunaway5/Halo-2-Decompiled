#pragma once
// Boundary adapter for sound permutation chooser, 21FA80
// (native_tu15_sound_perm_choose_next_systems.hpp).
// ABI: EDI = sound_def_ptr, [ESP+4] = pitch_range_index -> AX = perm_index (RET 4).
// HALO2_REFERENCE_SOUND_PERM_CHOOSE_NEXT=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_CHOOSE_NEXT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_perm_choose_next_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_perm_choose_next_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_choose_next;
using Access = logic::sound_perm_choose_next::Access;
using Outcome = logic::sound_perm_choose_next::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_CHOOSE_NEXT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_CHOOSE_NEXT"); return v; }
enum Branch : unsigned {
    used_cached_next,
    picked_random_perm,
    branch_count,
};
static_assert(unsigned(Outcome::picked_random_perm) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm choose next"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21fa80u, // first_pitch_range_read
    0x21fa86u, // arg_pitch_range_idx_read
    0x21fa92u, // sound_gestalt_read
    0x21fa97u, // pitch_ranges_ptr_read
    0x21fad5u, // sound_rng_ptr_read
    0x21fae5u, // local_played_mask_write
    0x21fb00u, // local_played_mask_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_played_mask_read) + 1u);

template<class State, class Child> struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t sound_def_ptr() const { return this->gp[edi]; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }

    void push_ebx_ebp() {
        this->push(0x21fa84u, this->gp[ebx]);
        this->push(0x21fa85u, this->gp[ebp]);
    }

    std::uint32_t compute_pitch_range_index3(std::uint16_t first_pr, std::uint32_t pr_idx_arg) {
        const std::uint32_t first_sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_pr)));
        const std::uint32_t arg_sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(pr_idx_arg))));
        this->gp[ecx] = arg_sext;
        const std::uint32_t sum = this->flags.plus(first_sext, arg_sext, 4);
        this->gp[eax] = sum;
        const std::uint32_t idx3 = sum + sum * 2u;
        this->gp[edx] = idx3;
        return idx3;
    }

    std::uint32_t push_esi_resolve_pitch_range(std::uint32_t pr_base, std::uint32_t scaled3) {
        this->push(0x21fa9au, this->gp[esi]);
        this->gp[ebx] = pr_base + scaled3 * 4u;
        return this->gp[ebx];
    }

    void call_get_next_played_initial(std::uint32_t sound_def, std::uint32_t pr_ptr) {
        this->push(0x21fa9eu, sound_def);
        this->push(0x21fa9fu, pr_ptr);
        this->call(0x21faa0u, 0x21faa5u, 0x21fde0u, [&](State &v) { child(v, 0x21fde0u); });
    }

    bool check_cached_next_and_push_sound_def(std::uint32_t sound_def) {
        this->flags.minus(this->gp[eax] & 0xffffu, logic::invalid_perm16, 2);
        const bool has_cached = !this->flags.zf;
        this->push(0x21faa9u, sound_def);
        return has_cached;
    }

    void consume_cached_next_and_finish(std::uint32_t sound_def, std::uint32_t pr_ptr) {
        this->push(0x21faacu, pr_ptr);
        this->call(0x21faadu, 0x21fab2u, 0x21fde0u, [&](State &v) { child(v, 0x21fde0u); });
        this->push(0x21fab2u, logic::invalid_perm32);
        this->push(0x21fab4u, sound_def);
        this->push(0x21fab5u, pr_ptr);
        this->gp[esi] = this->gp[eax];
        this->call(0x21fab8u, 0x21fabdu, 0x21fd20u, [&](State &v) { child(v, 0x21fd20u); });
        this->push(0x21fabdu, this->gp[esi]);
        this->push(0x21fabeu, sound_def);
        this->push(0x21fabfu, pr_ptr);
        this->call(0x21fac0u, 0x21fac5u, 0x21fcc0u, [&](State &v) { child(v, 0x21fcc0u); });
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | (this->gp[esi] & 0xffffu);
        this->gp[esi] = this->pop(0x21fac8u);
        this->gp[ebp] = this->pop(0x21fac9u);
        this->gp[ebx] = this->pop(0x21facau);
        this->ret(0x21facbu, logic::ret_pop_bytes);
        this->publish(0x21facbu);
    }

    void call_read_played_mask(std::uint32_t pr_ptr) {
        this->gp[edx] = pr_ptr;
        this->call(0x21fad0u, 0x21fad5u, 0x21fed0u, [&](State &v) { child(v, 0x21fed0u); });
    }

    void prepare_random_selection_calls(std::uint32_t rng_base, std::uint32_t sound_def, std::uint32_t pr_ptr) {
        this->push(0x21fadbu, 0u);
        this->push(0x21faddu, 0u);
        this->gp[edx] = this->flags.plus(rng_base, logic::sound_rng_seed_offset, 4);
        this->push(0x21fae2u, this->gp[edx]);
        this->push(0x21fae3u, sound_def);
        this->push(0x21fae4u, pr_ptr);
    }

    void call_get_last_and_select_weighted(std::uint32_t sound_def, std::uint32_t pr_idx_arg, std::uint32_t pr_ptr) {
        this->call(0x21fae9u, 0x21faeeu, 0x21fd80u, [&](State &v) { child(v, 0x21fd80u); });
        this->gp[esi] = this->gp[esp] + 0x1cu;
        this->gp[ecx] = pr_idx_arg;
        this->push(0x21faf4u, this->gp[eax]);
        this->gp[eax] = sound_def;
        this->call(0x21faf7u, 0x21fafcu, 0x21fb20u, [&](State &v) { child(v, 0x21fb20u); });
        this->gp[edx] = pr_ptr;
        this->gp[esi] = this->gp[eax];
    }

    void write_mask_and_last_played_and_finish(std::uint32_t updated_mask, std::uint32_t sound_def, std::uint32_t pr_ptr) {
        this->push(0x21fb04u, updated_mask);
        this->push(0x21fb05u, sound_def);
        this->call(0x21fb06u, 0x21fb0bu, 0x21ff70u, [&](State &v) { child(v, 0x21ff70u); });
        this->push(0x21fb0bu, this->gp[esi]);
        this->push(0x21fb0cu, sound_def);
        this->push(0x21fb0du, pr_ptr);
        this->call(0x21fb0eu, 0x21fb13u, 0x21fcc0u, [&](State &v) { child(v, 0x21fcc0u); });
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | (this->gp[esi] & 0xffffu);
        this->gp[esi] = this->pop(0x21fb16u);
        this->gp[ebp] = this->pop(0x21fb17u);
        this->gp[ebx] = this->pop(0x21fb18u);
        this->ret(0x21fb19u, logic::ret_pop_bytes);
        this->publish(0x21fb19u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == first_pitch_range_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == arg_pitch_range_idx_read) this->gp[ebp] = value;
        else if (a == sound_gestalt_read || a == local_played_mask_read) this->gp[eax] = value;
        else if (a == pitch_ranges_ptr_read) this->gp[ecx] = value;
        else if (a == sound_rng_ptr_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_choose_next::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x21fa80u, 0x21fb19u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Child>(v, c, t, child);
        });
}
} // namespace halo2::native_sound_perm_choose_next_detail
