#pragma once
// Native TU1.5 AI squad-group tree iterator initializer (20D070).
// Initializes an AiSquadIterator (ECX) at group handle EAX by descending to
// the leftmost child in the squad-group datum table *(0x52BE80) (stride 0x38)
// and seeding current_squad_handle from leaf+0x8.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_ai_squad_iter_init {

struct AiSquadGroupNodeLayout {
    std::uint32_t pad0;
    std::uint32_t first_child_group;
    std::uint32_t first_squad;
};
static_assert(offsetof(AiSquadGroupNodeLayout, first_child_group) == 0x4u);
static_assert(offsetof(AiSquadGroupNodeLayout, first_squad) == 0x8u);

struct AiSquadIteratorLayout {
    std::uint32_t current_node;
    std::uint32_t root_node;
    std::uint32_t current_squad;
    std::uint32_t next_squad;
    std::uint32_t prev_squad;
};
static_assert(offsetof(AiSquadIteratorLayout, current_node) == 0x0u);
static_assert(offsetof(AiSquadIteratorLayout, root_node) == 0x4u);
static_assert(offsetof(AiSquadIteratorLayout, current_squad) == 0x8u);
static_assert(offsetof(AiSquadIteratorLayout, next_squad) == 0xcu);
static_assert(offsetof(AiSquadIteratorLayout, prev_squad) == 0x10u);

inline constexpr std::uint32_t kSquadGroupTableGlobal = 0x52be80u;

struct workshop_script_ai_squad_iter_init {
    enum class Access : unsigned {
        tbl_r, data_init_r, cur_init_w, root_init_w, prev_init_w, squad_init_w,
        child_init_r, data_loop_r, cur_loop_w, child_loop_r,
        cur_final_r, first_squad_r, next_squad_w,
    };
    enum class Outcome : unsigned { leaf_root, descended_children };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t tbl = memory.load32(tbl_r, kSquadGroupTableGlobal);
        const std::uint32_t iter = port.iter_ptr();
        const std::uint32_t off0 = port.mul_index_save_edi();
        const std::uint32_t base0 = memory.load32(data_init_r, tbl + 0x44u);
        std::uint32_t node = port.add_base(off0, base0);
        memory.store32(cur_init_w, iter + 0x0u, node);
        memory.store32(root_init_w, iter + 0x4u, node);
        memory.store32(prev_init_w, iter + 0x10u, 0xffffffffu);
        memory.store32(squad_init_w, iter + 0x8u, 0xffffffffu);
        std::uint32_t child = memory.load32(child_init_r, node + 4u);
        Outcome outcome = Outcome::leaf_root;
        while (port.check_valid(child)) {
            outcome = Outcome::descended_children;
            const std::uint32_t base = memory.load32(data_loop_r, tbl + 0x44u);
            node = port.compute_child_node(child, base);
            memory.store32(cur_loop_w, iter + 0x0u, node);
            child = memory.load32(child_loop_r, node + 4u);
        }
        const std::uint32_t leaf = memory.load32(cur_final_r, iter + 0x0u);
        const std::uint32_t fsquad = memory.load32(first_squad_r, leaf + 8u);
        memory.store32(next_squad_w, iter + 0xcu, fsquad);
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_workshop_script_ai_squad_iter_init
