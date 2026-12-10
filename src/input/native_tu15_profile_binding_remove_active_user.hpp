#pragma once
// Boundary adapter for active profile user remover, 21DCB0
// (native_tu15_profile_binding_remove_active_user_systems.hpp).
// ABI: eax=target_id -> void, RET 0.
// HALO2_REFERENCE_PROFILE_BINDING_REMOVE_ACTIVE_USER=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_REMOVE_ACTIVE_USER=1 records and replays against reference.
#include "input/native_tu15_profile_binding_remove_active_user_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_remove_active_user_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_remove_active_user;
using Access = logic::profile_binding_remove_active_user::Access;
using Outcome = logic::profile_binding_remove_active_user::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_REMOVE_ACTIVE_USER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_REMOVE_ACTIVE_USER"); return v; }
enum Branch : unsigned {
    empty_list,
    not_found,
    removed_last,
    removed_and_compacted,
    branch_count,
};
static_assert(unsigned(Outcome::removed_and_compacted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding remove active user"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21dcb0u, 0x21dcc5u, 0x21dcf9u, 0x21dcf9u, 0x21dcfbu, 0x21dd02u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_dec_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    bool push_prolog_and_is_positive(std::uint32_t count, std::uint32_t &target_id) {
        this->push(0x21dcb6u, this->gp[esi]);
        this->push(0x21dcb7u, this->gp[edi]);
        this->at(0x21dcb8u);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->at(0x21dcbau);
        this->flags.logic(count & count, 4);
        this->at(0x21dcbcu);
        this->gp[esi] = this->gp[eax];
        target_id = this->gp[esi];
        this->at(0x21dcbeu);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t init_scan_ptr(std::uint32_t base) {
        this->at(0x21dcc0u);
        this->gp[ecx] = base;
        return this->gp[ecx];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b, std::uint32_t site, std::uint32_t branch) {
        this->at(site);
        this->flags.minus(a, b, 4);
        this->at(branch);
        return this->flags.zf;
    }
    bool advance_scan(std::uint32_t &idx, std::uint32_t &cursor, std::uint32_t stride, std::uint32_t count) {
        this->at(0x21dcd0u);
        this->gp[edi] = this->flags.increment(idx, 4, false);
        idx = this->gp[edi];
        this->at(0x21dcd1u);
        this->gp[ecx] = this->flags.plus(cursor, stride, 4);
        cursor = this->gp[ecx];
        this->at(0x21dcd4u);
        this->flags.minus(idx, count, 4);
        this->at(0x21dcd6u);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_last(std::uint32_t count) {
        this->at(0x21dcdbu);
        this->gp[esi] = count + 0xffffffffu;
        return this->gp[esi];
    }
    void setup_movsd(std::uint32_t last, std::uint32_t idx, std::uint32_t stride,
                     std::uint32_t base, std::uint32_t dwords, std::uint32_t &src, std::uint32_t &dst) {
        this->at(0x21dce2u);
        this->gp[esi] = this->flags.product(last, stride);
        this->at(0x21dce5u);
        this->gp[edi] = this->flags.product(idx, stride);
        this->at(0x21dce8u);
        this->gp[esi] = this->flags.plus(this->gp[esi], base, 4);
        this->at(0x21dceeu);
        this->gp[edi] = this->flags.plus(this->gp[edi], base, 4);
        this->at(0x21dcf4u);
        this->gp[ecx] = dwords;
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step) {
        src += step;
        dst += step;
        this->gp[esi] = src;
        this->gp[edi] = dst;
        --this->gp[ecx];
    }
    std::uint32_t dec_count(std::uint32_t count) {
        this->at(0x21dd01u);
        this->gp[edx] = this->flags.increment(count, 4, true);
        return this->gp[edx];
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if (pc == 0x21dcf9u)
            this->store_after_read(pc, address, width, value);
        else
            native_profile_binding_detail::Port<State, PublishInstructions>::store(pc, address, width, value);
    }
    void finish_not_found() {
        this->gp[edi] = this->pop(0x21dcd8u);
        this->gp[esi] = this->pop(0x21dcd9u);
        this->ret(0x21dcdau, 0u);
        this->publish(0x21dcdau);
    }
    void finish_tail() {
        this->gp[edi] = this->pop(0x21dd08u);
        this->gp[esi] = this->pop(0x21dd09u);
        this->ret(0x21dd0au, 0u);
        this->publish(0x21dd0au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case count_init_read:
        case count_reload_read: this->gp[edx] = v; break;
        case entry_id_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_remove_active_user::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21dcb0u, 0x21dd0au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_remove_active_user_detail
