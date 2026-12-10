#pragma once
// Boundary adapter for AI prop zone-iterator initializer, 20D180
// (native_tu15_ai_prop_zone_iter_init_systems.hpp).
// Register args: DX = prop_index, ESI = ZoneIterator*; stack args: [esp+4]
// area_flags, [esp+8] mode; RET 8.
// Shared across source_ai_frame and source_campaign_runtime.
// HALO2_REFERENCE_AI_PROP_ZONE_ITER_INIT=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ZONE_ITER_INIT=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_zone_iter_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_zone_iter_init_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_zone_iter_init;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ZONE_ITER_INIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ZONE_ITER_INIT");
    return value;
}

enum Branch : unsigned {
    prop_invalid_early,
    prop_no_squad,
    squad_ptr_null,
    squad_no_redirect,
    squad_redirect_invalid,
    squad_redirect_follow,
    squad_area_flag2_clear,
    squad_area_flag0_set,
    squad_areas_group_a,
    squad_areas_group_b,
    squad_areas_empty_or_flag0,
    squad_area_type2_found,
    squad_area_type2_miss_or_flag0,
    no_squad_bsp_invalid,
    no_squad_bsp_zones_pos,
    no_squad_bsp_zones_zero,
    mode_is_two,
    mode_is_one,
    mode_other,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop zone iter init"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20d22fu, 0x20d18du, 0x20d193u, 0x20d1a9u, 0x20d1b5u, 0x20d1c1u, 0x20d1c9u, 0x20d1d1u,
    0x20d1e2u, 0x20d1e5u, 0x20d1e9u, 0x20d1efu, 0x20d1f4u, 0x20d1fbu, 0x20d20eu, 0x20d21bu,
    0x20d22au, 0x20d237u, 0x20d23au, 0x20d24cu, 0x20d24cu, 0x20d253u, 0x20d259u, 0x20d265u,
    0x20d26cu, 0x20d270u, 0x20d276u, 0x20d27cu, 0x20d282u, 0x20d289u, 0x20d295u, 0x20d299u,
    0x20d29eu, 0x20d2a2u, 0x20d2acu, 0x20d2b0u, 0x20d2b4u, 0x20d2bbu, 0x20d2c9u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State>
struct Adapter : Port<State> {
    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace)
        : Port<State>(state, cursor, trace, {}) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case props_array_load:
        case scenario_bsps_load:
            gp[eax] = value;
            break;
        case props_data_load:
        case squad_area_count_load:
            gp[ebp] = value;
            break;
        case prop_squad_idx_load:
        case arg_area_flags_word_load:
        case arg_mode_word_load:
            gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu);
            break;
        case scenario_chain_load:
        case scenario_sqdefs_load:
        case bsp_zone_count_load:
            gp[edi] = value;
            break;
        case squad_redirect_load:
            gp[edi] = (gp[edi] & 0xffff0000u) | (value & 0xffffu);
            break;
        case arg_area_flags_byte_load:
            gp[edx] = (gp[edx] & 0xffffff00u) | (value & 0xffu);
            break;
        case prop_triggered_load:
            gp[ecx] = (gp[ecx] & 0xffffff00u) | (value & 0xffu);
            break;
        case squad_areas_a_ptr_load:
        case squad_areas_b_ptr_load:
            gp[ebx] = value;
            break;
        case scenario_nosquad_load:
        case iter_bsp_reload:
            gp[ecx] = value;
            break;
        case sqdef_bsp_load:
            gp[edx] = (gp[edx] & 0xffff0000u) | (value & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t iter_ptr() const { return this->gp[esi]; }
    std::uint32_t bx_word() const { return this->gp[ebx] & 0xffffu; }
    std::uint32_t dx_word() const { return this->gp[edx] & 0xffffu; }

    bool save_ebx_and_validate_prop() {
        auto &gp = this->gp;
        this->push(0x20d180u, gp[ebx]);
        gp[ebx] = this->flags.logic(gp[ebx] | logic::invalid_handle, 4);
        this->flags.minus(gp[edx] & 0xffffu, gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::prop_invalid_early);
            return false;
        }
        return true;
    }

    void finish_invalid() {
        this->gp[ebx] = this->pop(0x20d233u);
        this->ret(0x20d234u, 8u);
        this->publish(0x20d234u);
    }

    void save_ebp() { this->push(0x20d192u, this->gp[ebp]); }
    void save_edi() { this->push(0x20d196u, this->gp[edi]); }

    std::uint32_t scale_prop_idx(std::uint32_t prop_idx) {
        auto &gp = this->gp;
        gp[ecx] = prop_idx & 0xffffu;
        gp[ecx] = this->flags.product(gp[ecx], logic::prop_stride);
        return gp[ecx];
    }

    std::uint32_t add_prop_base(std::uint32_t poff, std::uint32_t pdata) {
        this->gp[ecx] = this->flags.plus(poff, pdata, 4);
        return this->gp[ecx];
    }

    bool prop_has_squad(std::uint32_t sq_idx) {
        this->flags.minus(sq_idx & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::prop_no_squad);
            return false;
        }
        return true;
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    std::uint32_t sextend_and_scale_squad(std::uint32_t sq_idx) {
        auto &gp = this->gp;
        gp[eax] = sextend16(sq_idx);
        gp[eax] = this->flags.product(gp[eax], logic::squad_stride);
        return gp[eax];
    }

    std::uint32_t add_squad_base(std::uint32_t sq_off, std::uint32_t squads) {
        this->gp[eax] = this->flags.plus(sq_off, squads, 4);
        return this->gp[eax];
    }

    bool squad_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::squad_ptr_null);
            return false;
        }
        return true;
    }

    bool squad_has_redirect(std::uint32_t sfl) {
        this->flags.logic((sfl & 0xffu) & logic::squad_redirect_bit, 1);
        if (this->flags.zf) {
            this->reached(Branch::squad_no_redirect);
            return false;
        }
        return true;
    }

    void zero_edi() { this->gp[edi] = this->flags.logic(0u, 4); }

    bool redirect_valid(std::uint32_t redir) {
        this->flags.minus(redir & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::squad_redirect_invalid);
            return false;
        }
        return true;
    }

    std::uint32_t follow_redirect(std::uint32_t redir) {
        this->reached(Branch::squad_redirect_follow);
        this->gp[edx] = this->gp[edi];
        return redir & 0xffffu;
    }

    void test_squad_ptr(std::uint32_t sq) { this->flags.logic(sq, 4); }
    bool has_resolved_squad() const { return !this->flags.zf; }

    void test_area_flag2(std::uint32_t af) {
        this->flags.logic((af & 0xffu) & logic::area_flag_bit2, 1);
    }

    bool need_type2_area_scan(std::uint32_t af) {
        if (this->flags.zf) {
            this->reached(Branch::squad_area_flag2_clear);
            return false;
        }
        this->flags.logic((af & 0xffu) & logic::area_flag_bit0, 1);
        if (!this->flags.zf) {
            this->reached(Branch::squad_area_flag0_set);
            return false;
        }
        return true;
    }

    std::uint32_t select_area_count_ptr(std::uint32_t trig, std::uint32_t sq) {
        this->flags.logic(trig & 0xffu, 1);
        this->gp[edi] = sq + offsetof(logic::SquadRecord, group_b_count);
        if (this->flags.zf) {
            this->reached(Branch::squad_areas_group_a);
            this->gp[edi] = sq + offsetof(logic::SquadRecord, group_a_count);
        } else {
            this->reached(Branch::squad_areas_group_b);
        }
        return this->gp[edi];
    }

    bool area_count_positive(std::uint32_t cnt) {
        this->gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(cnt, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::squad_areas_empty_or_flag0);
            return false;
        }
        return true;
    }

    std::uint32_t test_trig_and_sextend_i(std::uint32_t trig, std::uint32_t i) {
        this->flags.logic(trig & 0xffu, 1);
        this->gp[edi] = sextend16(i);
        return this->gp[edi];
    }

    bool use_group_a() const { return this->flags.zf; }

    bool area_type_is_two(std::uint32_t etype, std::uint32_t entry_ptr) {
        this->flags.minus(etype & 0xffffu, logic::area_ref_type_two, 2);
        this->gp[edi] = entry_ptr;
        if (this->flags.zf) {
            this->reached(Branch::squad_area_type2_found);
            return true;
        }
        return false;
    }

    std::uint32_t inc_area_i(std::uint32_t i, std::uint32_t cnt) {
        auto &gp = this->gp;
        gp[edx] = this->flags.increment(i, 4, false);
        gp[edi] = sextend16(gp[edx]);
        this->flags.minus(gp[edi], cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::squad_area_type2_miss_or_flag0);
        }
        return gp[edx];
    }

    bool area_loop_continue() const { return this->flags.sf != this->flags.of; }

    std::uint32_t or_area_flag0(std::uint32_t old_af) {
        return this->flags.logic(old_af | logic::area_flag_bit0, 4);
    }

    std::uint32_t scale_sqdef(std::uint32_t prop_idx) {
        auto &gp = this->gp;
        gp[eax] = prop_idx & 0xffffu;
        gp[eax] = this->flags.product(gp[eax], logic::squad_def_stride);
        return gp[eax];
    }

    std::uint32_t add_sqdef_base(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        return this->gp[eax];
    }

    bool sqdef_bsp_valid(std::uint32_t bsp) {
        this->flags.minus(bsp & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::no_squad_bsp_invalid);
            return false;
        }
        return true;
    }

    std::uint32_t scale_bsp(std::uint32_t b_idx) {
        this->gp[ecx] = this->flags.product(b_idx, logic::bsp_entry_stride);
        return this->gp[ecx];
    }

    std::uint32_t compute_next_idx_from_zone_count(std::uint32_t zcnt) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(zcnt, 4);
        const bool gt0 = !this->flags.zf && (this->flags.sf == this->flags.of);
        this->reached(gt0 ? Branch::no_squad_bsp_zones_pos : Branch::no_squad_bsp_zones_zero);
        gp[edx] = (gp[edx] & 0xffffff00u) | (gt0 ? 1u : 0u);
        gp[edx] = this->flags.increment(gp[edx], 4, true);
        return gp[edx] & 0xffffu;
    }

    void cmp_mode_two_and_pop_edi(std::uint32_t mode) {
        this->flags.minus(mode & 0xffffu, 2u, 2);
        this->gp[edi] = this->pop(0x20d2abu);
    }

    void pop_ebp() { this->gp[ebp] = this->pop(0x20d2b8u); }

    bool mode_is_two() {
        if (this->flags.zf) {
            this->reached(Branch::mode_is_two);
            return true;
        }
        return false;
    }

    void finish_mode_two() {
        this->gp[ebx] = this->pop(0x20d2bfu);
        this->ret(0x20d2c0u, 8u);
        this->publish(0x20d2c0u);
    }

    bool mode_is_one(std::uint32_t mode) {
        this->flags.minus(mode & 0xffffu, 1u, 2);
        if (this->flags.zf) {
            this->reached(Branch::mode_is_one);
            return true;
        }
        this->reached(Branch::mode_other);
        return false;
    }

    void finish_common() {
        this->gp[ebx] = this->pop(0x20d2ccu);
        this->ret(0x20d2cdu, 8u);
        this->publish(0x20d2cdu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::init_prop_zone_iterator(memory, *this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20d180u, 0x20d2cdu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State>{v, cursor, trace};
        });
}

} // namespace halo2::native_ai_prop_zone_iter_init_detail
