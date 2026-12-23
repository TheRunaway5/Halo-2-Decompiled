#pragma once
// Pure native domain logic for AI firing-position membership check (1BEC60).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_point_in_firing_position_set {

inline constexpr std::uint32_t kFiringSetArrayPtrAddr = 0x50eef4u;
inline constexpr std::uint32_t kFiringSetStride = 0xc4u;

namespace ai_object_callbacks_point_in_firing_position_set {

enum class Access : unsigned {
    arr_hdr_r,
    arr_data_r,
    arg_lo_r,
    pack_lo_w,
    arg_hi_r,
    entry_count_r,
    pack_hi_w,
    packed_key_r,
    slot_key_r,
};

enum class Outcome : unsigned {
    empty_set,
    not_found,
    found,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t hdr = memory.load32(Access::arr_hdr_r, kFiringSetArrayPtrAddr);
    const std::uint32_t off = adapter.compute_entry_off_and_push_ebx();
    const std::uint32_t data = memory.load32(Access::arr_data_r, hdr + 0x44u);
    const std::uint16_t lo = memory.load16(Access::arg_lo_r, adapter.esp_off(8u));
    const std::uint32_t entry = adapter.add_entry_ptr(off, data);
    memory.store16(Access::pack_lo_w, adapter.esp_off(8u), lo);
    const std::uint16_t hi = memory.load16(Access::arg_hi_r, adapter.esp_off(0xcu));
    adapter.push_esi();
    const std::uint8_t cnt8 = memory.load8(Access::entry_count_r, entry + 0x53u);
    const std::int16_t cnt = adapter.sign_extend_cnt(cnt8);
    memory.store16(Access::pack_hi_w, adapter.esp_off(0xeu), hi);
    if (!adapter.init_loop_and_has_entries(cnt)) {
        adapter.finish_no_edi();
        return Outcome::empty_set;
    }
    adapter.push_edi();
    const std::uint32_t key = memory.load32(Access::packed_key_r, adapter.esp_off(0x10u));
    for (;;) {
        const std::uint32_t idx = adapter.sign_extend_idx();
        const std::uint32_t slot = memory.load32(Access::slot_key_r, entry + 0x3eu + idx * 4u);
        if (adapter.matches_key(key, slot)) {
            adapter.finish_found();
            return Outcome::found;
        }
        if (!adapter.inc_and_continue(cnt)) {
            adapter.finish_not_found();
            return Outcome::not_found;
        }
    }
}

} // namespace ai_object_callbacks_point_in_firing_position_set
} // namespace halo2::native_ai_object_callbacks_point_in_firing_position_set
