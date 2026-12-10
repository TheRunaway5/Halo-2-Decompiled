#pragma once
// Native TU1.5 AI squad-group tree iterator step (20D0D0).
// Advances an AiSquadIterator (ECX) across squad lists and group tree nodes
// (sibling +0xC / parent +0x10 / child +0x4 in *(0x52BE80)), returning the
// next squad datum pointer from *(0x52BE7C) (stride 0x98) or nullptr.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_ai_squad_iter_next {

struct AiSquadGroupNodeLayout {
    std::uint32_t pad0;
    std::uint32_t first_child_group;
    std::uint32_t first_squad;
    std::uint32_t next_sibling_group;
    std::uint32_t parent_group;
};
static_assert(offsetof(AiSquadGroupNodeLayout, first_child_group) == 0x4u);
static_assert(offsetof(AiSquadGroupNodeLayout, first_squad) == 0x8u);
static_assert(offsetof(AiSquadGroupNodeLayout, next_sibling_group) == 0xcu);
static_assert(offsetof(AiSquadGroupNodeLayout, parent_group) == 0x10u);

struct AiSquadRecordLayout {
    std::uint8_t pad0[0x74];
    std::int16_t next_squad_in_group;
};
static_assert(offsetof(AiSquadRecordLayout, next_squad_in_group) == 0x74u);

inline constexpr std::uint32_t kSquadGroupTableGlobal = 0x52be80u;
inline constexpr std::uint32_t kSquadTableGlobal = 0x52be7cu;

struct workshop_script_ai_squad_iter_next {
    enum class Access : unsigned {
        cur_entry_r, grp_tbl_r, next_sq_r, cur_cmp_r, root_cmp_r,
        sibling_r, cur_parent_r, parent_hdl_r, grp_data_up_r, cur_up_w,
        grp_data_sib_r, cur_sib_w, child_sib_r, cur_after_sib_r,
        first_sq_r, next_sq_w, cur_loop_r,
        cur_zero_w,
        yield_sq_r, sq_tbl_r, sq_data_r, prev_sq_r, prev_sq_w, cur_sq_w, sq_next_r, next_sq_yield_w,
    };
    enum class Outcome : unsigned {
        null_exhausted,
        reached_root_end,
        yielded_direct,
        climbed_or_sibling_yielded,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t iter = port.iter_ptr();
        const std::uint32_t cur0 = memory.load32(cur_entry_r, iter + 0x0u);
        port.prolog_save();
        if (!port.check_nonzero(cur0)) {
            port.epilog_null();
            return Outcome::null_exhausted;
        }
        const std::uint32_t grp_tbl = memory.load32(grp_tbl_r, kSquadGroupTableGlobal);
        port.init_neg1_esi();
        bool moved = false;
        for (;;) {
            const std::uint32_t next_sq = memory.load32(next_sq_r, iter + 0xcu);
            if (port.check_not_neg1(next_sq)) {
                const std::uint32_t sq_hdl = memory.load32(yield_sq_r, iter + 0xcu);
                const std::uint32_t sq_tbl = memory.load32(sq_tbl_r, kSquadTableGlobal);
                const std::uint32_t sq_data = memory.load32(sq_data_r, sq_tbl + 0x44u);
                const std::uint32_t prev_sq = memory.load32(prev_sq_r, iter + 8u);
                const std::uint32_t sq_ptr = port.compute_squad_ptr(sq_hdl, sq_data);
                memory.store32(prev_sq_w, iter + 0x10u, prev_sq);
                memory.store32(cur_sq_w, iter + 8u, sq_hdl);
                const std::uint16_t raw_next = std::uint16_t(memory.load16(sq_next_r, sq_ptr + offsetof(AiSquadRecordLayout, next_squad_in_group)));
                const std::uint32_t next_ext = port.pop_edi_sign_extend(raw_next);
                memory.store32(next_sq_yield_w, iter + 0xcu, next_ext);
                port.epilog_yield();
                return moved ? Outcome::climbed_or_sibling_yielded : Outcome::yielded_direct;
            }
            moved = true;
            const std::uint32_t cur = memory.load32(cur_cmp_r, iter + 0x0u);
            const std::uint32_t root = memory.load32(root_cmp_r, iter + 4u);
            if (port.check_eq(cur, root)) {
                port.pop_edi_for_end();
                memory.store32(cur_zero_w, iter + 0x0u, 0u);
                port.epilog_end_root();
                return Outcome::reached_root_end;
            }
            std::uint32_t sib = memory.load32(sibling_r, cur + 0xcu);
            std::uint32_t node = cur;
            if (!port.check_not_neg1(sib)) {
                const std::uint32_t cur2 = memory.load32(cur_parent_r, iter + 0x0u);
                const std::uint32_t par = memory.load32(parent_hdl_r, cur2 + 0x10u);
                const std::uint32_t gdata = memory.load32(grp_data_up_r, grp_tbl + 0x44u);
                node = port.compute_group_node(par, gdata);
                memory.store32(cur_up_w, iter + 0x0u, node);
            } else {
                std::uint32_t h = sib;
                for (;;) {
                    const std::uint32_t gdata = memory.load32(grp_data_sib_r, grp_tbl + 0x44u);
                    node = port.compute_group_node(h, gdata);
                    memory.store32(cur_sib_w, iter + 0x0u, node);
                    h = memory.load32(child_sib_r, node + 4u);
                    if (!port.check_not_neg1(h)) break;
                }
                node = memory.load32(cur_after_sib_r, iter + 0x0u);
            }
            const std::uint32_t fsq = memory.load32(first_sq_r, node + 8u);
            memory.store32(next_sq_w, iter + 0xcu, fsq);
            const std::uint32_t cur_chk = memory.load32(cur_loop_r, iter + 0x0u);
            if (!port.check_nonzero(cur_chk)) {
                port.epilog_null();
                return Outcome::null_exhausted;
            }
        }
    }
};

} // namespace halo2::native_workshop_script_ai_squad_iter_next
