#pragma once
// Boundary adapter for sandbox object attachment update, 16B4E8
// (native_tu15_sandbox_object_attachment_systems.hpp).
// EAX = slot index, two stack arguments [EBP+8], [EBP+C] (RET 8).
// Direct children: 1E5A50, 1E11B0, 144CB0, 1D3F90 (all RET 0).
// Dispatched children: CFB40, B87B0, 1E1620, 11E060 (RET 0), 145560 (RET 4),
// 1E1390 (RET 16).
// HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT=1 restores the translated body.
// HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries.hpp"
#include "gameplay/objects/native_tu15_frame_attachment_inputs.hpp"
#include "gameplay/objects/native_tu15_frame_gather.hpp"
#include "gameplay/objects/native_tu15_sandbox_object_attachment_systems.hpp"
#include <cmath>
#include <iterator>

namespace halo2::native_sandbox_object_attachment_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sandbox_object_attachment;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT");
    return value;
}

enum Branch : unsigned {
    no_unit_handle,
    flag_c_clear,
    flag_101c_set,
    no_parent_handle,
    cfb40_blocked,
    b87b0_false,
    sub_81_zero,
    weight_below_eps,
    iter_done,
    iter_neg1,
    iter_zero,
    variant_neg,
    variant_oob,
    lookup_null,
    lookup_found,
    tag_a_none,
    tag_b_none,
    marker_a_none,
    marker_b_none,
    count_a_nonpos,
    count_b_nonpos,
    attached,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Sandbox object attachment"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x16b4fbu, 0x16b501u, 0x16b507u, 0x16b510u, 0x16b51au, 0x16b527u,
    0x16b540u, 0x16b546u, 0x16b554u, 0x16b558u, 0x16b564u, 0x16b574u,
    0x16b58cu, 0x16b591u, 0x16b596u, 0x16b5b3u, 0x16b5bdu, 0x16b5c7u,
    0x16b5d2u, 0x16b5d7u, 0x16b5e3u, 0x16b5e9u, 0x16b5f7u, 0x16b5fbu,
    0x16b601u, 0x16b604u, 0x16b607u, 0x16b60fu, 0x16b613u, 0x16b61au,
    0x16b62cu, 0x16b62fu, 0x16b642u, 0x16b645u, 0x16b64au, 0x16b650u,
    0x16b654u, 0x16b65cu, 0x16b661u, 0x16b669u, 0x16b67eu, 0x16b681u,
    0x16b693u, 0x16b697u, 0x16b69bu, 0x16b6a6u, 0x16b6acu, 0x16b6afu,
    0x16b6d1u, 0x16b6d8u, 0x16b6ebu, 0x16b6eeu, 0x16b6f1u, 0x16b6f4u,
    0x16b6f7u, 0x16b701u, 0x16b70cu, 0x16b719u, 0x16b71cu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class Dispatch, class Direct, class Spill>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Direct &direct;
    Spill &spill_fn;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Dispatch &disp, Direct &dir, Spill &spill)
        : Port<State>(state, cursor, trace, {}),
          dispatch(disp), direct(dir), spill_fn(spill) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case slot_unit_handle:
        case tags_table:
        case marker_b_ptr:
        case arg_out_nodes: gp[ebx] = value; break;
        case objects_table_1:
        case objects_data_1:
        case slot_variant_index:
        case objects_table_2:
        case objects_data_2:
        case reload_tag_a_2:
        case reload_marker_a_idx:
        case arg_parent_nodes: gp[ecx] = value; break;
        case unit_entry_1:
        case scenario_table:
        case scenario_variants_ptr:
        case variant_tag_a:
        case slot_parent_handle_2:
        case parent_entry:
        case parent_tag_handle:
        case reload_tag_a_1:
        case tag_a_def:
        case reload_tag_a_def_2:
        case reload_tag_a_3:
        case reload_marker_source: gp[eax] = value; break;
        case unit_sub_offset: gp[ebx] = sx16(value); break;
        case parent_tag_def:
        case lookup_tag_b:
        case reload_slot_ptr: gp[esi] = value; break;
        case load_iter_marker_a:
        case load_iter_marker_b:
        case marker_a_ptr: gp[edi] = value; break;
        case reload_tag_a_def_1:
        case tag_a_markers_ptr:
        case tag_b_def:
        case tag_b_markers_ptr: gp[edx] = value; break;
        case marker_b_node_index: gp[eax] = value & 0xffu; break;
        case marker_a_node_index: gp[esi] = value & 0xffu; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t ebp_slot(std::int32_t delta) const { return this->gp[ebp] + std::uint32_t(delta); }
    std::uint32_t esp_slot(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.slot_ptr = gp[esi];
        kept.unit_or_sub = gp[ebx];
        kept.mask_or_marker = gp[edi];
    }

    void routed(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) {
            if ((site != 0x16b533u && site != 0x16b61eu) || this->trace ||
                !native_frame_integer_queries::complete(v, site, t)) dispatch(v, t, site);
        };
        this->call_routed(route, pc, pc + 5u, target);
        refresh(kept);
    }

    void call_dir(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        this->call(pc, pc + 5u, target, [&](State &v) { direct(v, target); });
        refresh(kept);
    }

    void open_frame() {
        auto &gp = this->gp;
        this->push(0x16b4e8u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.minus(gp[esp], 0x94u, 4);
        this->push(0x16b4f1u, gp[ebx]);
        this->push(0x16b4f2u, gp[esi]);
    }

    std::uint32_t compute_slot_ptr(std::uint32_t idx, std::uint32_t base) {
        auto &gp = this->gp;
        gp[esi] = this->flags.product(idx, logic::slot_stride);
        return gp[esi] = this->flags.plus(gp[esi], base, 4);
    }

    bool equals_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(no_unit_handle); return true; }
        return false;
    }

    bool bit0_set(std::uint32_t b, bool is_suppress) {
        this->flags.logic((b & 0xffu) & 1u, 1);
        const bool set = !this->flags.zf;
        if (!is_suppress && !set) this->reached(flag_c_clear);
        if (is_suppress && set) this->reached(flag_101c_set);
        return set;
    }

    bool parent_is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(no_parent_handle); return true; }
        return false;
    }

    bool check_cfb40_blocked(Kept &kept) {
        this->gp[eax] = kept.unit_or_sub;
        routed(0x16b533u, 0xcfb40u, kept);
        this->test8(this->gp[eax]);
        if (!this->flags.zf) { this->reached(cfb40_blocked); return true; }
        return false;
    }

    void save_edi_and_init_mask(Kept &kept) {
        this->push(0x16b549u, this->gp[edi]);
        kept.mask_or_marker = this->gp[edi] = logic::handle_mask;
    }

    std::uint32_t unit_header_offset(std::uint32_t handle, std::uint32_t mask) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.logic(handle & mask, 4);
        return gp[eax] = 3u * gp[ebx];
    }

    std::uint32_t compute_sub_ptr(std::uint32_t unit, std::uint32_t) {
        return this->gp[ebx] = this->flags.plus(this->gp[ebx], unit, 4);
    }

    std::uint32_t marker_source_addr(std::uint32_t slot_ptr) {
        return this->gp[eax] = slot_ptr + logic::slot_field::marker_source;
    }

    bool check_b87b0_ok(Kept &kept, std::uint32_t manager) {
        const auto value = native_frame_attachment_inputs::evaluate(
            *this, native_frame_attachment_inputs::Manager{manager});
        if (value) this->previous = 0x16b567u;
        else routed(0x16b567u, 0xb87b0u, kept);
        this->test8(value.value_or(this->gp[eax]));
        if (this->flags.zf) { this->reached(b87b0_false); return false; }
        return true;
    }

    bool sub_flag81_zero(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 0u, 1);
        if (this->flags.zf) { this->reached(sub_81_zero); return true; }
        return false;
    }

    std::uint32_t eval_weight_1e1620(Kept &kept, std::uint32_t duration) {
        const auto address = kept.unit_or_sub + 0x80u;
        this->gp[eax] = address;
        if (const auto weight = native_frame_attachment_inputs::evaluate(
                *this, native_frame_attachment_inputs::Transition{address, duration})) {
            this->previous = 0x16b587u;
            return *weight;
        }
        routed(0x16b587u, 0x1e1620u, kept);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void push_abs_weight(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.status &= ~0x200u;
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
    }

    bool weight_below_epsilon(std::uint32_t eps_bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(eps_bits)));
        fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(weight_below_eps);
            return true;
        }
        return false;
    }

    void init_iterator_1e5a50(Kept &kept) {
        this->gp[eax] = ebp_slot(-0x2c);
        call_dir(0x16b5a9u, 0x1e5a50u, kept);
    }

    bool next_iterator_1d3f90(std::uint32_t, Kept &kept) {
        this->gp[ecx] = ebp_slot(-0x2c);
        call_dir(0x16b722u, 0x1d3f90u, kept);
        this->test8(this->gp[eax]);
        if (this->flags.zf) { this->reached(iter_done); return false; }
        return true;
    }

    bool iter_is_neg1(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(iter_neg1); return true; }
        return false;
    }

    bool iter_is_zero(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        if (this->flags.zf) { this->reached(iter_zero); return true; }
        return false;
    }

    bool variant_index_negative(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        if (this->flags.sf != this->flags.of) { this->reached(variant_neg); return true; }
        return false;
    }

    bool variant_index_oob(std::uint32_t idx, std::uint32_t count) {
        this->flags.minus(idx, count, 4);
        if (this->flags.sf == this->flags.of) { this->reached(variant_oob); return true; }
        return false;
    }

    std::uint32_t prepare_variant_lookup(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edx] = idx;
        return gp[ecx] = this->flags.product(idx, 0xbcu);
    }

    std::uint32_t parent_header_offset(std::uint32_t handle, std::uint32_t mask) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & mask, 4);
        return gp[eax] = 3u * gp[eax];
    }

    std::uint32_t tag_table_offset(std::uint32_t tag, std::uint32_t mask) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(tag & mask, 4);
        return gp[eax] = this->flags.shift(gp[eax], 4u, 4);
    }

    std::uint32_t lookup_11e060(Kept &kept) {
        routed(0x16b61eu, 0x11e060u, kept);
        return this->gp[eax];
    }

    bool lookup_is_null(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        const bool is_null = this->flags.zf;
        this->reached(is_null ? lookup_null : lookup_found);
        return is_null;
    }

    std::uint32_t set_esi_none() { return this->gp[esi] = this->flags.logic(this->gp[esi] | logic::none, 4); }

    bool tag_a_is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(tag_a_none); return true; }
        return false;
    }

    bool tag_b_is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(tag_b_none); return true; }
        return false;
    }

    std::uint32_t mask_tag_a(std::uint32_t v, std::uint32_t mask) {
        return this->gp[eax] = this->flags.logic(v & mask, 4);
    }

    std::uint32_t shift_tag_a(std::uint32_t v) {
        return this->gp[eax] = this->flags.shift(v, 4u, 4);
    }

    std::uint32_t find_marker_a_1e11b0(Kept &kept) {
        call_dir(0x16b657u, 0x1e11b0u, kept);
        return this->gp[eax];
    }

    void prepare_marker_b(std::uint32_t tag_b) { this->gp[ecx] = tag_b; }

    std::uint32_t find_marker_b_1e11b0(Kept &kept) {
        call_dir(0x16b664u, 0x1e11b0u, kept);
        return this->gp[eax];
    }

    bool marker_a_is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(marker_a_none); return true; }
        return false;
    }

    bool marker_b_is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        if (this->flags.zf) { this->reached(marker_b_none); return true; }
        return false;
    }

    std::uint32_t marker_a_entry_and_tag_b_off(std::uint32_t m_a, std::uint32_t markers_a, std::uint32_t tag_b) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(tag_b & logic::handle_mask, 4);
        gp[ecx] = 3u * m_a;
        gp[ecx] = markers_a + 4u * gp[ecx];
        gp[esi] = this->flags.shift(gp[esi], 4u, 4);
        return gp[ecx];
    }

    std::uint32_t tag_b_offset() const { return this->gp[esi]; }

    std::uint32_t marker_b_entry(std::uint32_t m_b, std::uint32_t markers_b) {
        auto &gp = this->gp;
        gp[eax] = 3u * m_b;
        return gp[eax] = markers_b + 4u * gp[eax];
    }

    bool count_a_positive(std::uint32_t c) {
        this->flags.minus(c, 0u, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(count_a_nonpos);
            return false;
        }
        return true;
    }

    bool count_b_positive(std::uint32_t c) {
        this->flags.minus(c, 0u, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(count_b_nonpos);
            return false;
        }
        return true;
    }

    void build_marker_matrices(std::uint32_t ma, std::uint32_t mb, Kept &kept) {
        auto &gp = this->gp;
        if constexpr (std::is_convertible_v<State *, native_frame_gather::State *>) {
            const auto *provider = native_frame_gather::Provider::current;
            native_frame_gather::MarkerPosition last;
            if (provider && provider->reset && this->cursor && !this->trace && gp[edi] == ma && gp[ebx] == mb &&
                provider->reset(provider->context, this->s, this->cursor, {gp[esp], gp[ebp], ma, mb}, last)) {
                // The second 144CB0 leaves the pointer to its translation
                // and the final two copied words. ADD ESP,12 in 144910
                // sets the last arithmetic flags. Both RETs preserve them.
                gp[eax] = ebp_slot(-0x60) + 0x28u;
                gp[ecx] = last.z;
                gp[edx] = last.y;
                gp[esi] = mb + 4u;
                this->flags.plus(gp[esp] - 20u, 12u, 4);
                this->s.gp = gp;
                this->s.flags = this->flags;
                this->previous = 0x16b6ccu;
                refresh(kept);
                return;
            }
        }

        gp[ecx] = ma + 0x10u;
        gp[esi] = ma + 0x04u;
        gp[edx] = ebp_slot(-0x94);
        call_dir(0x16b6beu, 0x144cb0u, kept);
        gp[ecx] = mb + 0x10u;
        gp[esi] = mb + 0x04u;
        gp[edx] = ebp_slot(-0x60);
        call_dir(0x16b6ccu, 0x144cb0u, kept);
    }

    void compose_145560(Memory<Adapter> &memory, std::uint32_t parent_nodes, std::uint32_t marker, Kept &kept) {
        auto &gp = this->gp;
        bool composed = false;
        if constexpr (std::is_convertible_v<State *, native_frame_gather::State *>) {
            // Recheck after the two 144CB0 children. They can change the
            // frame, mark a store observable or retire the required owner.
            const auto *provider = native_frame_gather::Provider::current;
            if (provider && provider->attachment && this->cursor && !this->trace && gp[ebx] == marker)
                composed = provider->attachment(provider->context, this->s, this->cursor,
                    {gp[esp], gp[ebp], parent_nodes, marker, gp[eax]});
        }
        if (!composed) {
            gp[eax] = ebp_slot(-0x60);
            this->push(0x16b6d7u, gp[eax]);
            (void)memory.load8(Access::marker_b_node_index, marker + 2u);
        }
        gp[eax] = this->flags.product(gp[eax], 0x34u);
        gp[ecx] = parent_nodes + gp[eax] + 0x0cu;
        gp[edx] = ebp_slot(-0x60);
        if (!composed) return routed(0x16b6e6u, 0x145560u, kept);
        gp[eax] = gp[edx];
        this->s.gp = gp;
        this->s.flags = this->flags;
        this->previous = 0x16b6e6u;
        refresh(kept);
    }

    void push_field48(std::uint32_t val) { this->push(0x16b6eeu, val); }

    void push_weight_x87(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.status &= ~0x200u;
    }

    void prepare_1e1390_stack(std::uint32_t out_nodes) {
        auto &gp = this->gp;
        this->push(0x16b6fbu, gp[ecx]);
        gp[eax] = gp[edx];
        gp[ebx] = this->flags.plus(out_nodes, 0x0cu, 4);
    }

    std::uint32_t spill_weight_x87() { return spill_fn(this->s.fp.st(0), this->s.fp.status); }
    void pop_weight_x87() { this->s.fp.pop(); }

    void push_1e1390_tail() {
        auto &gp = this->gp;
        this->push(0x16b704u, gp[eax]);
        gp[eax] = ebp_slot(-0x94);
        this->push(0x16b70bu, gp[eax]);
    }

    void publish_1e1390(Kept &kept) {
        routed(0x16b70fu, 0x1e1390u, kept);
        this->reached(attached);
    }

    void restore_mask_and_slot_ptr_head(Kept &kept) {
        kept.mask_or_marker = this->gp[edi] = logic::handle_mask;
    }

    void finish_with_edi() {
        this->gp[edi] = this->pop(0x16b72fu);
        finish_early_no_edi();
    }

    void finish_early_no_edi() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x16b730u);
        gp[ebx] = this->pop(0x16b731u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x16b732u);
        this->ret(0x16b733u, 8u);
        this->publish(0x16b733u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_attachment(memory, *this, this->gp[eax]);
    }
};

template<class State, class Reference, class Dispatch, class Direct, class Spill>
bool bridge(State &state, Reference reference, Dispatch dispatch, Direct direct, Spill spill) {
    return run_owner(state, 0x16b4e8u, 0x16b733u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Direct, Spill>{v, cursor, trace, dispatch, direct, spill};
        });
}

} // namespace halo2::native_sandbox_object_attachment_detail
