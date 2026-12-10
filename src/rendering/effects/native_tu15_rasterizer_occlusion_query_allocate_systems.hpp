#pragma once
// Native TU1.5 rasterizer occlusion query slot allocator (20990).
// Pure logic: guards on occlusion enable/view/renderer state, searches active
// entries (0x52DFDC, stride 0x20) for a matching packed key, or allocates a
// free slot via 20E30 and packs the 5 key bitfields + optional payload copy.
#include <cstddef>
#include <cstdint>

namespace halo2::native_rasterizer_occlusion_query_allocate {

inline constexpr std::uint32_t occlusion_enabled_global = 0x52dfd8u;
inline constexpr std::uint32_t occlusion_view_global = 0x532094u;
inline constexpr std::uint32_t renderer_skip_flag_global = 0x491e27u;
inline constexpr std::uint32_t renderer_mode_global = 0x4918e8u;
inline constexpr std::uint32_t occlusion_count_global = 0x531fbcu;
inline constexpr std::uint32_t occlusion_slots_base = 0x52dfdcu;
inline constexpr std::uint32_t occlusion_slots_end = 0x531fbcu;
inline constexpr std::uint32_t slot_stride = 0x20u;
inline constexpr std::uint32_t slot_shift = 5u;
inline constexpr std::uint32_t invalid_slot = 0xffffffffu;

struct OcclusionKey {
    std::uint8_t bit0_flag;
    std::uint8_t pad[3];
    std::uint32_t field_1_2;
    std::uint32_t field_3_5;
    std::uint32_t field_6_17;
    std::uint32_t field_18_23;
};
static_assert(offsetof(OcclusionKey, bit0_flag) == 0x0u);
static_assert(offsetof(OcclusionKey, field_1_2) == 0x4u);
static_assert(offsetof(OcclusionKey, field_3_5) == 0x8u);
static_assert(offsetof(OcclusionKey, field_6_17) == 0xcu);
static_assert(offsetof(OcclusionKey, field_18_23) == 0x10u);

struct OcclusionSlot {
    std::uint32_t packed_key;
    std::uint32_t flags;
    std::uint8_t payload[0x18];
};
static_assert(sizeof(OcclusionSlot) == slot_stride);
static_assert(offsetof(OcclusionSlot, packed_key) == 0x0u);
static_assert(offsetof(OcclusionSlot, flags) == 0x4u);
static_assert(offsetof(OcclusionSlot, payload) == 0x8u);

inline constexpr std::uint32_t ret_pop_bytes = 8u;

namespace rasterizer_occlusion_query_allocate {

enum class Access : unsigned {
    occlusion_enabled_read,
    occlusion_view_read,
    renderer_skip_flag_read,
    renderer_mode_read,
    occlusion_count_read,
    scan_slot_flags_read,
    scan_slot_key_read,
    key_b0_read,
    key_f1_read,
    key_f2_read,
    key_f3_read,
    key_f4_read,
    free_slot_flags_read,
    alloc_key_b0_read,
    alloc_slot_key_read,
    alloc_slot_key_w0,
    alloc_key_f1_read,
    alloc_slot_key_w1,
    alloc_key_f2_read,
    alloc_slot_key_w2,
    alloc_key_f3_read,
    alloc_slot_key_w3,
    alloc_key_f4_read,
    alloc_slot_key_w4,
    alloc_count_read,
    alloc_count_write,
    commit_flags_read,
    arg_payload_size_read,
    commit_flags_write,
    arg_payload_ptr_read,
    copy_dword_read,
    copy_dword_write,
    copy_byte_read,
    copy_byte_write,
};

enum class Outcome : unsigned {
    disabled,
    no_active_view,
    renderer_skip,
    renderer_mode_nonzero,
    table_full,
    reused_existing_slot,
    allocated_new_slot_no_payload,
    allocated_new_slot_with_payload,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint8_t enabled = memory.load8(occlusion_enabled_read, occlusion_enabled_global);
    const std::uint32_t key_ptr = frame.push_edi_init_not_found();
    if (!frame.is_nonzero_byte(enabled)) {
        frame.finish_early();
        return Outcome::disabled;
    }
    const std::uint32_t view = memory.load32(occlusion_view_read, occlusion_view_global);
    if (frame.is_invalid(view)) {
        frame.finish_early();
        return Outcome::no_active_view;
    }
    const std::uint8_t skip_flg = memory.load8(renderer_skip_flag_read, renderer_skip_flag_global);
    if (frame.is_nonzero_byte(skip_flg)) {
        frame.finish_early();
        return Outcome::renderer_skip;
    }
    const std::uint32_t mode = memory.load32(renderer_mode_read, renderer_mode_global);
    if (frame.is_nonzero_dword(mode)) {
        frame.finish_early();
        return Outcome::renderer_mode_nonzero;
    }

    frame.push_saved_regs();
    const std::uint32_t count = memory.load32(occlusion_count_read, occlusion_count_global);
    std::uint32_t slot_idx = 0u;
    bool found_existing = false;
    if (frame.init_scan(count)) {
        std::uint32_t slot_ptr = occlusion_slots_base;
        frame.set_scan_ptr(slot_ptr);
        while (true) {
            const std::uint8_t fbyte = memory.load8(scan_slot_flags_read, slot_ptr + offsetof(OcclusionSlot, flags));
            if (frame.test_slot_active_bit(fbyte)) {
                const std::uint32_t pk = memory.load32(scan_slot_key_read, slot_ptr + offsetof(OcclusionSlot, packed_key));
                const std::uint8_t k0 = memory.load8(key_b0_read, key_ptr + offsetof(OcclusionKey, bit0_flag));
                if (frame.match_b0(pk, k0)) {
                    const std::uint32_t k1 = memory.load32(key_f1_read, key_ptr + offsetof(OcclusionKey, field_1_2));
                    if (frame.match_f1(pk, k1)) {
                        const std::uint32_t k2 = memory.load32(key_f2_read, key_ptr + offsetof(OcclusionKey, field_3_5));
                        if (frame.match_f2(pk, k2)) {
                            const std::uint32_t k3 = memory.load32(key_f3_read, key_ptr + offsetof(OcclusionKey, field_6_17));
                            if (frame.match_f3(pk, k3)) {
                                const std::uint32_t k4 = memory.load32(key_f4_read, key_ptr + offsetof(OcclusionKey, field_18_23));
                                if (frame.match_f4(pk, k4)) {
                                    found_existing = true;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (!frame.advance_scan(slot_idx, slot_ptr, count)) break;
        }
    }

    if (!found_existing) {
        slot_idx = 0u;
        std::uint32_t slot_ptr = occlusion_slots_base;
        frame.init_free_scan(slot_ptr);
        bool found_free = false;
        while (true) {
            const std::uint8_t fbyte = memory.load8(free_slot_flags_read, slot_ptr + offsetof(OcclusionSlot, flags));
            if (!frame.test_slot_active_bit(fbyte)) {
                found_free = true;
                break;
            }
            if (!frame.advance_free_scan(slot_idx, slot_ptr)) break;
        }
        if (!found_free) {
            frame.finish_table_full();
            return Outcome::table_full;
        }

        frame.call_init_slot(slot_idx);
        const std::uint8_t k0 = memory.load8(alloc_key_b0_read, key_ptr + offsetof(OcclusionKey, bit0_flag));
        std::uint32_t pk = memory.load32(alloc_slot_key_read, slot_ptr + offsetof(OcclusionSlot, packed_key));
        pk = frame.pack_b0(pk, k0);
        memory.store32(alloc_slot_key_w0, slot_ptr + offsetof(OcclusionSlot, packed_key), pk);
        const std::uint32_t k1 = memory.load32(alloc_key_f1_read, key_ptr + offsetof(OcclusionKey, field_1_2));
        pk = frame.pack_f1(pk, k1);
        memory.store32(alloc_slot_key_w1, slot_ptr + offsetof(OcclusionSlot, packed_key), pk);
        const std::uint32_t k2 = memory.load32(alloc_key_f2_read, key_ptr + offsetof(OcclusionKey, field_3_5));
        pk = frame.pack_f2(pk, k2);
        memory.store32(alloc_slot_key_w2, slot_ptr + offsetof(OcclusionSlot, packed_key), pk);
        const std::uint32_t k3 = memory.load32(alloc_key_f3_read, key_ptr + offsetof(OcclusionKey, field_6_17));
        pk = frame.pack_f3(pk, k3);
        memory.store32(alloc_slot_key_w3, slot_ptr + offsetof(OcclusionSlot, packed_key), pk);
        const std::uint32_t k4 = memory.load32(alloc_key_f4_read, key_ptr + offsetof(OcclusionKey, field_18_23));
        pk = frame.pack_f4(pk, k4);
        memory.store32(alloc_slot_key_w4, slot_ptr + offsetof(OcclusionSlot, packed_key), pk);

        const std::uint32_t cur_cnt = memory.load32(alloc_count_read, occlusion_count_global);
        if (frame.should_grow_count(slot_idx, cur_cnt)) {
            memory.store32(alloc_count_write, occlusion_count_global, slot_idx + 1u);
        }
    }

    const std::uint32_t commit_ptr = frame.compute_commit_ptr(slot_idx);
    const std::uint32_t cflags = memory.load32(commit_flags_read, commit_ptr + offsetof(OcclusionSlot, flags));
    bool copied_payload = false;
    if (frame.needs_payload_commit(cflags)) {
        const std::uint32_t payload_bytes = memory.load32(arg_payload_size_read, frame.esp_off(0x18u));
        const std::uint32_t next_flags = frame.pack_payload_flags(cflags, payload_bytes);
        memory.store32(commit_flags_write, commit_ptr + offsetof(OcclusionSlot, flags), next_flags);
        if (frame.has_positive_payload()) {
            copied_payload = true;
            const std::uint32_t src_ptr = memory.load32(arg_payload_ptr_read, frame.esp_off(0x14u));
            const std::uint32_t dwords = frame.prepare_payload_dwords(src_ptr, payload_bytes, commit_ptr);
            for (std::uint32_t i = 0u; i < dwords; ++i) {
                const std::uint32_t v = memory.load32(copy_dword_read, frame.esi_reg());
                memory.store32(copy_dword_write, frame.edi_reg(), v);
                frame.step_dword();
            }
            const std::uint32_t rem = frame.prepare_payload_bytes(payload_bytes);
            for (std::uint32_t i = 0u; i < rem; ++i) {
                const std::uint8_t v = memory.load8(copy_byte_read, frame.esi_reg());
                memory.store8(copy_byte_write, frame.edi_reg(), v);
                frame.step_byte();
            }
        }
    }

    frame.finish_ok(slot_idx);
    if (found_existing) return Outcome::reused_existing_slot;
    return copied_payload ? Outcome::allocated_new_slot_with_payload : Outcome::allocated_new_slot_no_payload;
}

} // namespace rasterizer_occlusion_query_allocate
} // namespace halo2::native_rasterizer_occlusion_query_allocate
