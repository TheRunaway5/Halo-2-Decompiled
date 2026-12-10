#pragma once
// Native TU1.5 campaign completion player roster packer (154F80).
// Copies global player header fields and iterates active player datum slots
// into the level-transition player snapshot table (up to 16 entries).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_pack_players {

struct TransitionOptionsLayout {
    std::uint8_t pad0[0x268];
    std::uint32_t header_dword;
    std::uint32_t header_block[0x18];
    std::uint8_t header_byte;
    std::uint8_t header_tail6[6];
    std::uint8_t pad1[1];
    std::uint32_t player_entries_area[0x390];
};
static_assert(offsetof(TransitionOptionsLayout, header_dword) == 0x268u);
static_assert(offsetof(TransitionOptionsLayout, header_block) == 0x26cu);
static_assert(offsetof(TransitionOptionsLayout, header_byte) == 0x2ccu);
static_assert(offsetof(TransitionOptionsLayout, header_tail6) == 0x2cdu);
static_assert(offsetof(TransitionOptionsLayout, player_entries_area) == 0x2d4u);

struct PackedPlayerRecordLayout {
    std::uint8_t valid;
    std::uint8_t team_bit;
    std::uint16_t field_02;
    std::uint32_t field_04;
    std::uint32_t sub6_lo;
    std::uint16_t sub6_hi;
    std::uint16_t vec3_words[6];
    std::uint8_t pad1[2];
    std::uint32_t profile_words[0x24];
};
static_assert(offsetof(PackedPlayerRecordLayout, field_02) == 0x2u);
static_assert(offsetof(PackedPlayerRecordLayout, field_04) == 0x4u);
static_assert(offsetof(PackedPlayerRecordLayout, sub6_lo) == 0x8u);
static_assert(offsetof(PackedPlayerRecordLayout, vec3_words) == 0xeu);

struct DatumTableLayout {
    std::uint8_t pad0[0x24];
    std::uint32_t stride;
    std::uint8_t pad1[0x38 - 0x28];
    std::uint32_t count;
    std::uint8_t pad2[0x44 - 0x3c];
    std::uint32_t data_base;
    std::uint32_t bitmap_base;
};
static_assert(offsetof(DatumTableLayout, stride) == 0x24u);
static_assert(offsetof(DatumTableLayout, count) == 0x38u);
static_assert(offsetof(DatumTableLayout, data_base) == 0x44u);
static_assert(offsetof(DatumTableLayout, bitmap_base) == 0x48u);

inline constexpr std::uint32_t kPlayerGlobalsPtr = 0x4f54f0u;
inline constexpr std::uint32_t kPlayerDatumTablePtr = 0x4f54f4u;

struct campaign_completion_pack_players {
    enum class Access : unsigned {
        globals_ptr_read,
        header_dword_read,
        header_dword_write,
        header_copy_read,
        header_copy_write,
        header_byte_read,
        header_byte_write,
        tail4_read,
        tail4_write,
        tail2_read,
        tail2_write,
        count_zero_write,
        area_zero_write,
        table_ptr_scan_read,
        table_count_read,
        table_bitmap_ptr_read,
        bitmap_word_read,
        table_ptr_entry_read,
        table_stride_read,
        table_data_ptr_read,
        packed_count_cmp_read,
        packed_count_inc_read,
        entry_valid_write,
        src_flags_read,
        packed_count_write,
        entry_team_bit_write,
        src_vec0_read,
        entry_vec0_write,
        src_vec1_read,
        entry_vec1_write,
        src_vec2_read,
        entry_vec2_write,
        src_sub4_read,
        entry_sub4_write,
        src_sub2_read,
        entry_sub2_write,
        src_u16_read,
        entry_u16_write,
        src_u32_read,
        entry_u32_write,
        profile_copy_read,
        profile_copy_write,
    };

    enum class Outcome : unsigned {
        packed_none,
        packed_some,
        packed_capped_at_16,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t dest_opt = port.prolog_and_dest();
        const std::uint32_t globals = memory.load32(globals_ptr_read, kPlayerGlobalsPtr);
        const std::uint32_t hdr_dw = memory.load32(header_dword_read, globals + 0x2cu);
        port.save_ebx();
        memory.store32(header_dword_write, dest_opt + offsetof(TransitionOptionsLayout, header_dword), hdr_dw);
        std::uint32_t src = 0u, dst = 0u;
        port.prepare_header_copy(globals, dest_opt, src, dst);
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x18u; ++i) {
            const std::uint32_t w = memory.load32(header_copy_read, src);
            memory.store32(header_copy_write, dst, w);
            port.step_movsd(src, dst, step4);
        }
        const std::uint8_t hb = std::uint8_t(memory.load8(header_byte_read, globals + 0x90u));
        memory.store8(header_byte_write, dest_opt + offsetof(TransitionOptionsLayout, header_byte), hb);
        const std::uint32_t src_tail = port.add_globals_91(globals);
        const std::uint32_t t4 = memory.load32(tail4_read, src_tail);
        const std::uint32_t dst_tail = port.set_dst_tail(dest_opt);
        memory.store32(tail4_write, dst_tail, t4);
        const std::uint16_t t2 = std::uint16_t(memory.load16(tail2_read, src_tail + 4u));
        const std::uint32_t area_base = port.set_area_base(dest_opt);
        memory.store16(tail2_write, dst_tail + 4u, t2);
        port.prepare_area_zero(area_base, dst);
        memory.store32(count_zero_write, port.esp() + 0x10u, 0u);
        for (std::uint32_t i = 0u; i < 0x390u; ++i) {
            memory.store32(area_zero_write, dst, 0u);
            port.step_stosd(dst, step4);
        }
        port.init_loop_state(area_base);

        Outcome outcome = Outcome::packed_none;
        for (;;) {
            std::uint32_t idx = port.next_candidate_index();
            if (!port.check_nonnegative(idx)) break;
            const std::uint32_t tbl = memory.load32(table_ptr_scan_read, kPlayerDatumTablePtr);
            const std::uint32_t cnt = memory.load32(table_count_read, tbl + offsetof(DatumTableLayout, count));
            if (!port.check_below_count(idx, cnt)) break;
            const std::uint32_t bmp = memory.load32(table_bitmap_ptr_read, tbl + offsetof(DatumTableLayout, bitmap_base));
            bool found = false;
            for (;;) {
                const std::uint32_t word_off = port.prepare_bit_test(idx);
                const std::uint32_t bits = memory.load32(bitmap_word_read, bmp + word_off);
                if (port.bit_is_set(bits)) {
                    found = true;
                    break;
                }
                if (!port.increment_scan_index(idx, cnt)) break;
            }
            if (!found) break;
            if (!port.check_valid_index(idx)) break;
            const std::uint32_t tbl2 = memory.load32(table_ptr_entry_read, kPlayerDatumTablePtr);
            const std::uint32_t stride = memory.load32(table_stride_read, tbl2 + offsetof(DatumTableLayout, stride));
            const std::uint32_t data_base = memory.load32(table_data_ptr_read, tbl2 + offsetof(DatumTableLayout, data_base));
            const std::uint32_t entry_ptr = port.compute_entry_ptr(stride, idx, data_base);
            if (entry_ptr == 0u) break;
            const std::uint32_t packed = memory.load32(packed_count_cmp_read, port.esp() + 0x10u);
            if (!port.check_under_16(packed)) {
                outcome = Outcome::packed_capped_at_16;
                break;
            }
            outcome = Outcome::packed_some;
            const std::uint32_t cur_packed = memory.load32(packed_count_inc_read, port.esp() + 0x10u);
            const std::uint32_t rec = port.set_rec_ptr();
            memory.store8(entry_valid_write, rec, 1u);
            const std::uint8_t flags_b = std::uint8_t(memory.load8(src_flags_read, entry_ptr + 2u));
            const std::uint32_t next_packed = port.shift_and_inc_packed(flags_b, cur_packed);
            memory.store32(packed_count_write, port.esp() + 0x10u, next_packed);
            const std::uint8_t team_bit = port.advance_cursor_and_mask_bit();
            memory.store8(entry_team_bit_write, rec + 1u, team_bit);

            const std::uint32_t v0 = memory.load32(src_vec0_read, port.lea_src(entry_ptr, 4u));
            const std::uint32_t dst_v = port.lea_dst(rec, 0xeu);
            memory.store32(entry_vec0_write, dst_v, v0);
            const std::uint32_t v1 = memory.load32(src_vec1_read, entry_ptr + 8u);
            memory.store32(entry_vec1_write, dst_v + 4u, v1);
            const std::uint32_t v2 = memory.load32(src_vec2_read, entry_ptr + 0xcu);
            memory.store32(entry_vec2_write, dst_v + 8u, v2);

            const std::uint32_t s4 = memory.load32(src_sub4_read, port.lea_src(entry_ptr, 0x14u));
            const std::uint32_t dst_s = port.lea_dst(rec, 8u);
            memory.store32(entry_sub4_write, dst_s, s4);
            const std::uint16_t s2 = std::uint16_t(memory.load16(src_sub2_read, entry_ptr + 0x18u));
            memory.store16(entry_sub2_write, dst_s + 4u, s2);

            const std::uint16_t u16 = std::uint16_t(memory.load16(src_u16_read, entry_ptr + 0x1cu));
            memory.store16(entry_u16_write, rec + 2u, u16);
            const std::uint32_t u32 = memory.load32(src_u32_read, entry_ptr + 0x20u);
            memory.store32(entry_u32_write, rec + 4u, u32);

            port.prepare_profile_copy(entry_ptr, rec, src, dst);
            for (std::uint32_t i = 0u; i < 0x24u; ++i) {
                const std::uint32_t w = memory.load32(profile_copy_read, src);
                memory.store32(profile_copy_write, dst, w);
                port.step_movsd(src, dst, step4);
            }
        }
        port.finish();
        return outcome;
    }
};

} // namespace halo2::native_campaign_completion_pack_players
