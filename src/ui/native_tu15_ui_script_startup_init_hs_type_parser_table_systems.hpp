#pragma once
// Pure native logic for HS type parser function table initialization (0x00212470).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_hs_type_parser_table {

inline constexpr std::uint32_t kParserTableBaseAddr = 0x50263cu;
inline constexpr std::uint32_t kDefaultParserDwords = 0x39u;
inline constexpr std::uint32_t kDefaultParserFn = 0x212330u;
inline constexpr std::uint32_t kBoolParserFn = 0x2122c0u;
inline constexpr std::uint32_t kEnumParserFn = 0x212380u;
inline constexpr std::uint32_t kTagRefParserFn = 0x212440u;
inline constexpr std::uint32_t kObjectRefParserFn = 0x212400u;

struct HsTypeParserOverrides {
    std::uint32_t address;
    std::uint32_t handler;
};
static_assert(offsetof(HsTypeParserOverrides, address) == 0x0u);
static_assert(offsetof(HsTypeParserOverrides, handler) == 0x4u);

namespace ui_script_startup_init_hs_type_parser_table {

enum class Access : unsigned {
    default_fill_w,
    bool_0_w,
    bool_1_w,
    enum_0_w,
    enum_1_w,
    enum_2_w,
    enum_3_w,
    enum_4_w,
    enum_5_w,
    tag_0_w,
    tag_1_w,
    tag_2_w,
    tag_3_w,
    tag_4_w,
    tag_5_w,
    special_0_w,
    special_1_w,
    special_2_w,
    special_3_w,
    special_4_w,
    special_5_w,
    special_6_w,
    special_7_w,
    obj_0_w,
    obj_1_w,
    obj_2_w,
    obj_3_w,
    obj_4_w,
    obj_5_w,
    final_override_w,
};

enum class Outcome : unsigned {
    initialized_forward,
    initialized_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter_and_prepare_fill();
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = kParserTableBaseAddr;
    for (std::uint32_t left = kDefaultParserDwords; left > 0u; --left) {
        memory.store32(Access::default_fill_w, dst, kDefaultParserFn);
        dst += step;
        control.step_fill(dst, left - 1u);
    }
    control.set_bool_handler();
    memory.store32(Access::bool_0_w, 0x502738u, kBoolParserFn);
    memory.store32(Access::bool_1_w, 0x502740u, kBoolParserFn);
    control.set_enum_handler();
    memory.store32(Access::enum_0_w, 0x5028c8u, kEnumParserFn);
    memory.store32(Access::enum_1_w, 0x5028ccu, kEnumParserFn);
    memory.store32(Access::enum_2_w, 0x5028d0u, kEnumParserFn);
    memory.store32(Access::enum_3_w, 0x5028d4u, kEnumParserFn);
    memory.store32(Access::enum_4_w, 0x5028d8u, kEnumParserFn);
    memory.store32(Access::enum_5_w, 0x5028dcu, kEnumParserFn);
    control.set_tag_handler();
    memory.store32(Access::tag_0_w, 0x504118u, kTagRefParserFn);
    memory.store32(Access::tag_1_w, 0x50411cu, kTagRefParserFn);
    memory.store32(Access::tag_2_w, 0x504120u, kTagRefParserFn);
    memory.store32(Access::tag_3_w, 0x504124u, kTagRefParserFn);
    memory.store32(Access::tag_4_w, 0x504128u, kTagRefParserFn);
    memory.store32(Access::tag_5_w, 0x50412cu, kTagRefParserFn);
    control.set_object_handler();
    memory.store32(Access::special_0_w, 0x50273cu, 0x2122e0u);
    memory.store32(Access::special_1_w, 0x502744u, 0x212300u);
    memory.store32(Access::special_2_w, 0x502834u, 0x212340u);
    memory.store32(Access::special_3_w, 0x502838u, 0x212360u);
    memory.store32(Access::special_4_w, 0x502928u, 0x2123a0u);
    memory.store32(Access::special_5_w, 0x502930u, 0x2123e0u);
    memory.store32(Access::special_6_w, 0x502a20u, 0x2123c0u);
    memory.store32(Access::special_7_w, 0x502a24u, 0x2123d0u);
    memory.store32(Access::obj_0_w, 0x504130u, kObjectRefParserFn);
    memory.store32(Access::obj_1_w, 0x504134u, kObjectRefParserFn);
    memory.store32(Access::obj_2_w, 0x504138u, kObjectRefParserFn);
    memory.store32(Access::obj_3_w, 0x50413cu, kObjectRefParserFn);
    memory.store32(Access::obj_4_w, 0x504140u, kObjectRefParserFn);
    memory.store32(Access::obj_5_w, 0x504144u, kObjectRefParserFn);
    memory.store32(Access::final_override_w, 0x50409cu, 0x27cbb0u);
    control.finish();
    return backward ? Outcome::initialized_backward : Outcome::initialized_forward;
}

} // namespace ui_script_startup_init_hs_type_parser_table
} // namespace halo2::native_ui_script_startup_init_hs_type_parser_table
