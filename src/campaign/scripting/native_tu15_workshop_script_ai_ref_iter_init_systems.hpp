#pragma once
// Native TU1.5 AI reference iterator initializer (27CA60).
// Decodes the 2-bit AI reference kind (EAX >> 30): kind 1 = squad group
// (stores index at iter+0x14 and tail-calls 20D070), kind 0 = single squad
// (iter+0x14 = -1, iter+0x1C = index), otherwise marks both -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_ai_ref_iter_init {

struct AiRefIteratorLayout {
    std::uint8_t pad0[0x14];
    std::uint32_t group_index;
    std::uint32_t active_squad;
    std::uint32_t single_squad_index;
};
static_assert(offsetof(AiRefIteratorLayout, group_index) == 0x14u);
static_assert(offsetof(AiRefIteratorLayout, single_squad_index) == 0x1cu);

struct workshop_script_ai_ref_iter_init {
    enum class Access : unsigned {
        grp_idx_w, single_grp_neg1_w, single_sq_idx_w, invalid_grp_w, invalid_sq_w,
    };
    enum class Outcome : unsigned { group_tail_init, single_squad_init, invalid_kind };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t iter = port.iter_ptr();
        const std::uint32_t kind = port.extract_kind();
        if (port.is_group_kind(kind)) {
            const std::uint32_t idx = port.mask_low16();
            memory.store32(grp_idx_w, iter + 0x14u, idx);
            port.tail_group_init();
            return Outcome::group_tail_init;
        }
        if (port.is_single_kind(kind)) {
            const std::uint32_t idx = port.mask_low16();
            memory.store32(single_grp_neg1_w, iter + 0x14u, 0xffffffffu);
            memory.store32(single_sq_idx_w, iter + 0x1cu, idx);
            port.ret_single();
            return Outcome::single_squad_init;
        }
        const std::uint32_t neg1 = port.set_neg1();
        memory.store32(invalid_grp_w, iter + 0x14u, neg1);
        memory.store32(invalid_sq_w, iter + 0x1cu, neg1);
        port.ret_invalid();
        return Outcome::invalid_kind;
    }
};

} // namespace halo2::native_workshop_script_ai_ref_iter_init
