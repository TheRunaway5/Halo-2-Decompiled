#pragma once
// Native TU1.5 render object shader/category mask table initializer (16780).
// Clears 27 global mask words at 0x491878..0x4918E0, builds a 15-entry lookup
// table on the stack, and populates category bitmasks across 94 (0x5E) static
// descriptor records starting at 0x4489CA (stride 0xC).
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_init_category_masks {

struct CategoryDescriptorLayout {
    std::uint8_t category_index; // -1 from cursor (0x4489c9)
    std::int8_t bit_index;       // +0 from cursor (0x4489ca)
    std::uint8_t pad0[5];
    std::uint8_t mask_flags;     // +6 from cursor
    std::uint8_t extra_flag;     // +7 from cursor
    std::uint8_t pad1[3];
};
static_assert(offsetof(CategoryDescriptorLayout, category_index) == 0u);
static_assert(offsetof(CategoryDescriptorLayout, bit_index) == 1u);
static_assert(offsetof(CategoryDescriptorLayout, mask_flags) == 7u);
static_assert(offsetof(CategoryDescriptorLayout, extra_flag) == 8u);
static_assert(sizeof(CategoryDescriptorLayout) == 0xcu);

inline constexpr std::uint32_t kDescriptorCursorStart = 0x4489cau;
inline constexpr std::uint32_t kDescriptorCount = 0x5eu;
inline constexpr std::uint32_t kExtraMaskBase = 0x4918b4u;

struct render_object_init_category_masks {
    enum class Access : unsigned {
        g4918dc_w, g4918e0_w, g4918d4_w, g4918cc_w, g4918d8_w, g4918d0_w,
        g4918c4_w, g4918bc_w, g4918c8_w, g4918c0_w, g4918b4_w, g4918ac_w,
        g4918b8_w, g4918b0_w, g4918a4_w, g49189c_w, g4918a8_w, g4918a0_w,
        g491894_w, g49188c_w,
        s08_w, s0c_w, s10_w, s14_w, s18_w,
        g491888_w, g491884_w, g491880_w, g491878_w, g49187c_w,
        s1c_w, s20_w, s24_w, s28_w, s2c_w,
        s30_w, s34_w, s38_w, s3c_w, s40_w,
        s44_w, s48_w, s4c_w, s50_w, s54_w,
        g491898_w, g491890_w,
        b0_flag_r, b0_bit_r, b0_cat_r, b0_ptr_r, b0_mask_r, b0_mask_w,
        b1_flag_r, b1_bit_r, b1_cat_r, b1_ptr_r, b1_mask_r, b1_mask_w,
        b2_flag_r, b2_bit_r, b2_cat_r, b2_ptr_r, b2_mask_r, b2_mask_w,
        b3_flag_r, b3_bit_r, b3_cat_r, b3_ptr_r, b3_mask_r, b3_mask_w,
        b4_flag_r, b4_bit_r, b4_cat_r, b4_ptr_r, b4_mask_r, b4_mask_w,
        ex_flag_r, ex_cat_r, ex_bit_r, ex_mask_r, ex_mask_w,
    };

    enum class Outcome : unsigned {
        populated_none_extra,
        populated_with_masks,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        const std::uint32_t sp = port.esp();

        memory.store32(g4918dc_w, 0x4918dcu, 0u);
        port.zero_edx();
        memory.store32(g4918e0_w, 0x4918e0u, 0u);
        memory.store32(g4918d4_w, 0x4918d4u, 0u);
        memory.store32(g4918cc_w, 0x4918ccu, 0u);
        memory.store32(g4918d8_w, 0x4918d8u, 0u);
        memory.store32(g4918d0_w, 0x4918d0u, 0u);
        memory.store32(g4918c4_w, 0x4918c4u, 0u);
        memory.store32(g4918bc_w, 0x4918bcu, 0u);
        memory.store32(g4918c8_w, 0x4918c8u, 0u);
        memory.store32(g4918c0_w, 0x4918c0u, 0u);
        memory.store32(g4918b4_w, 0x4918b4u, 0u);
        memory.store32(g4918ac_w, 0x4918acu, 0u);
        memory.store32(g4918b8_w, 0x4918b8u, 0u);
        memory.store32(g4918b0_w, 0x4918b0u, 0u);
        memory.store32(g4918a4_w, 0x4918a4u, 0u);
        memory.store32(g49189c_w, 0x49189cu, 0u);
        memory.store32(g4918a8_w, 0x4918a8u, 0u);
        memory.store32(g4918a0_w, 0x4918a0u, 0u);
        memory.store32(g491894_w, 0x491894u, 0u);
        memory.store32(g49188c_w, 0x49188cu, 0u);

        memory.store32(s08_w, sp + 0x08u, 0u);
        memory.store32(s0c_w, sp + 0x0cu, 0u);
        memory.store32(s10_w, sp + 0x10u, 0u);
        memory.store32(s14_w, sp + 0x14u, 0u);
        memory.store32(s18_w, sp + 0x18u, 0u);

        memory.store32(g491888_w, 0x491888u, 0u);
        memory.store32(g491884_w, 0x491884u, 0u);
        memory.store32(g491880_w, 0x491880u, 0u);
        memory.store32(g491878_w, 0x491878u, 0u);
        memory.store32(g49187c_w, 0x49187cu, 0u);

        memory.store32(s1c_w, sp + 0x1cu, 0x49188cu);
        memory.store32(s20_w, sp + 0x20u, 0x4918acu);
        memory.store32(s24_w, sp + 0x24u, 0x4918a4u);
        memory.store32(s28_w, sp + 0x28u, 0x49189cu);
        memory.store32(s2c_w, sp + 0x2cu, 0x491894u);
        memory.store32(s30_w, sp + 0x30u, 0x4918bcu);
        memory.store32(s34_w, sp + 0x34u, 0x4918dcu);
        memory.store32(s38_w, sp + 0x38u, 0x4918d4u);
        memory.store32(s3c_w, sp + 0x3cu, 0x4918ccu);
        memory.store32(s40_w, sp + 0x40u, 0x4918c4u);
        memory.store32(s44_w, sp + 0x44u, 0x49187cu);
        memory.store32(s48_w, sp + 0x48u, 0x491888u);
        memory.store32(s4c_w, sp + 0x4cu, 0x491884u);
        memory.store32(s50_w, sp + 0x50u, 0x491880u);
        memory.store32(s54_w, sp + 0x54u, 0x491878u);

        memory.store32(g491898_w, 0x491898u, 0u);
        memory.store32(g491890_w, 0x491890u, 0u);

        std::uint32_t cur = port.begin_loop();
        Outcome outcome = Outcome::populated_none_extra;

        const auto set_bit_lane = [&](Access flag_r, Access bit_r, Access cat_r, Access ptr_r, Access mask_r, Access mask_w,
                                      std::uint8_t flag_mask, std::uint32_t stack_base_off) {
            const std::uint8_t fl = std::uint8_t(memory.load8(flag_r, cur + 6u));
            if (!port.test_flag(fl, flag_mask)) return;
            outcome = Outcome::populated_with_masks;
            const std::uint8_t raw_bit = std::uint8_t(memory.load8(bit_r, cur));
            const std::uint8_t raw_cat = std::uint8_t(memory.load8(cat_r, cur + 0xffffffffu));
            const std::uint32_t ptr_off = port.compute_table_offset(raw_bit, raw_cat);
            const std::uint32_t base_ptr = memory.load32(ptr_r, sp + stack_base_off + ptr_off);
            const std::uint32_t dst_addr = port.compute_bit_dest(base_ptr);
            const std::uint32_t old_v = memory.load32(mask_r, dst_addr);
            const std::uint32_t new_v = port.or_bit(old_v);
            memory.store32(mask_w, dst_addr, new_v);
        };

        for (std::uint32_t i = 0u; i < kDescriptorCount; ++i) {
            set_bit_lane(b0_flag_r, b0_bit_r, b0_cat_r, b0_ptr_r, b0_mask_r, b0_mask_w, 0x01u, 0x08u);
            set_bit_lane(b1_flag_r, b1_bit_r, b1_cat_r, b1_ptr_r, b1_mask_r, b1_mask_w, 0x02u, 0x0cu);
            set_bit_lane(b2_flag_r, b2_bit_r, b2_cat_r, b2_ptr_r, b2_mask_r, b2_mask_w, 0x04u, 0x10u);
            set_bit_lane(b3_flag_r, b3_bit_r, b3_cat_r, b3_ptr_r, b3_mask_r, b3_mask_w, 0x08u, 0x14u);
            set_bit_lane(b4_flag_r, b4_bit_r, b4_cat_r, b4_ptr_r, b4_mask_r, b4_mask_w, 0x10u, 0x18u);

            const std::uint8_t ex_fl = std::uint8_t(memory.load8(ex_flag_r, cur + 7u));
            if (port.test_extra_flag(ex_fl)) {
                const std::uint8_t ex_cat = std::uint8_t(memory.load8(ex_cat_r, cur + 0xffffffffu));
                if (port.check_cat_eq2(ex_cat)) {
                    outcome = Outcome::populated_with_masks;
                    const std::uint8_t ex_bit = std::uint8_t(memory.load8(ex_bit_r, cur));
                    const std::uint32_t word_off = port.compute_extra_bit(ex_bit);
                    const std::uint32_t old_v = memory.load32(ex_mask_r, kExtraMaskBase + word_off);
                    const std::uint32_t dst_addr = port.finalize_extra_or(kExtraMaskBase + word_off, old_v);
                    memory.store32(ex_mask_w, dst_addr, port.extra_or_value());
                }
            }
            cur = port.advance_cursor();
        }
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_init_category_masks
