#pragma once
// Native TU1.5 render visibility batch submitter (2CBD0).
// Pure systems logic: allocates a slot in the visibility batch table
// (0x4C6958, stride 0x20, count 0x4CD398, max 0x352), packs batch header and
// bucket descriptors (0x4CDD4C, stride 0x24, max count 0x4CE1CC), registers
// per-object visibility handles (0x4CD6F6 / 0x4CDA48 / 0x4CDD48, max 0xC0),
// computes quantized LOD/alpha fade bytes (0x4CD3A4 and draw_context+0x76/77),
// and finalizes shader/pass bindings via 44930, 2CFE0, 449D0, and 135DC0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_visibility_batch_submit {

inline constexpr std::uint32_t batch_table_base = 0x4c6958u;
inline constexpr std::uint32_t batch_count_addr = 0x4cd398u;
inline constexpr std::uint32_t secondary_count_addr = 0x4cd39cu;
inline constexpr std::uint32_t render_globals_ptr = 0x4cd3a0u;
inline constexpr std::uint32_t batch_lod_bytes_base = 0x4cd3a4u;
inline constexpr std::uint32_t batch_obj_slot_base = 0x4cd6f6u;
inline constexpr std::uint32_t obj_handles_base = 0x4cda48u;
inline constexpr std::uint32_t obj_count_addr = 0x4cdd48u;
inline constexpr std::uint32_t bucket_table_base = 0x4cdd4cu;
inline constexpr std::uint32_t bucket_render_ptr_base = 0x4cdd6cu;
inline constexpr std::uint32_t bucket_count_addr = 0x4ce1ccu;

inline constexpr std::uint32_t global_flag_full_lod_addr = 0x515ef0u;
inline constexpr std::uint32_t global_flag_near_lod_addr = 0x515ef1u;
inline constexpr std::uint32_t camera_pos_ptr = 0x4c65c0u;
inline constexpr std::uint32_t camera_basis_ptr = 0x4c6634u;
inline constexpr std::uint32_t const_neg_one_addr = 0x44aac8u;
inline constexpr std::uint32_t const_pos_one_addr = 0x45695cu;
inline constexpr std::uint32_t const_zero_addr = 0x46a0e8u;
inline constexpr std::uint32_t const_lod_scale_addr = 0x46a130u;
inline constexpr std::uint32_t const_alpha_scale_addr = 0x46a26cu;

inline constexpr std::uint32_t max_batches = 0x352u;
inline constexpr std::uint32_t max_objects = 0xc0u;
inline constexpr std::uint32_t invalid_bucket = 0x1fu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t render_globals_flag_off = 0x2a78u;

struct BatchRecord {
    std::uint32_t header_word;
    std::uint32_t geom_key;
    std::uint32_t vertex_data;
    std::uint32_t packed_meta;
    std::uint32_t draw_context;
    std::uint32_t shader_pass;
    std::uint16_t sort_key;
    std::uint8_t sub_index;
    std::uint8_t nibble_flags;
    std::uint32_t extra_ptr;
};
static_assert(offsetof(BatchRecord, header_word) == 0x00u);
static_assert(offsetof(BatchRecord, geom_key) == 0x04u);
static_assert(offsetof(BatchRecord, vertex_data) == 0x08u);
static_assert(offsetof(BatchRecord, packed_meta) == 0x0cu);
static_assert(offsetof(BatchRecord, draw_context) == 0x10u);
static_assert(offsetof(BatchRecord, shader_pass) == 0x14u);
static_assert(offsetof(BatchRecord, sort_key) == 0x18u);
static_assert(offsetof(BatchRecord, sub_index) == 0x1au);
static_assert(offsetof(BatchRecord, nibble_flags) == 0x1bu);
static_assert(offsetof(BatchRecord, extra_ptr) == 0x1cu);
static_assert(sizeof(BatchRecord) == 0x20u);

struct BucketRecord {
    std::uint32_t depth_bias;
    std::uint32_t center_x;
    std::uint32_t center_y;
    std::uint32_t center_z;
    std::uint32_t plane_0;
    std::uint32_t plane_1;
    std::uint32_t plane_2;
    std::uint32_t plane_3;
    std::uint32_t render_data;
};
static_assert(offsetof(BucketRecord, depth_bias) == 0x00u);
static_assert(offsetof(BucketRecord, center_x) == 0x04u);
static_assert(offsetof(BucketRecord, plane_0) == 0x10u);
static_assert(offsetof(BucketRecord, plane_1) == 0x14u);
static_assert(offsetof(BucketRecord, plane_2) == 0x18u);
static_assert(offsetof(BucketRecord, plane_3) == 0x1cu);
static_assert(offsetof(BucketRecord, render_data) == 0x20u);
static_assert(sizeof(BucketRecord) == 0x24u);

struct DrawContext {
    std::uint32_t id;
    std::byte pad4[0x72];
    std::uint8_t alt_alpha_byte;
    std::uint8_t base_alpha_byte;
};
static_assert(offsetof(DrawContext, alt_alpha_byte) == 0x76u);
static_assert(offsetof(DrawContext, base_alpha_byte) == 0x77u);

struct PassMeta {
    std::uint8_t pad0[0x14];
    std::uint16_t meta_bits;
    std::uint8_t pad16[0x0e];
    std::uint16_t extra_index;
};
static_assert(offsetof(PassMeta, meta_bits) == 0x14u);
static_assert(offsetof(PassMeta, extra_index) == 0x24u);

enum class Access : unsigned {
    arg_bucket_load,
    batch_cnt_load,
    batch_cnt_inc_store,
    arg_geom_key_load,
    batch_geom_key_store,
    arg_vertex_data_load,
    batch_vertex_data_store,
    arg_flags_packed_load,
    batch_header_old_load,
    arg_sub_index_load,
    batch_sub_index_store,
    arg_mat_flags_load,
    batch_meta_old_load,
    batch_header_store,
    arg_draw_ctx_load,
    batch_draw_ctx_store,
    arg_extra_ptr_load,
    arg_nibble_flags_load,
    batch_extra_ptr_store,
    batch_nibble_read1,
    batch_nibble_read2,
    batch_meta_store,
    batch_nibble_store,
    bucket_cnt_cmp_load,
    bucket_cnt_max_store,
    batch_meta_bptr_load,
    arg_render_data_bptr_load,
    bucket_render_data_store,
    batch_meta_bucket_load,
    arg_obj_handle_bucket_load,
    arg_depth_bias_load,
    arg_center_ptr_load,
    bucket_depth_bias_store,
    center_x_load,
    bucket_center_x_store,
    center_y_load,
    bucket_center_y_store,
    center_z_load,
    bucket_center_z_store,
    arg_render_data_bucket_load,
    bucket_render_data2_store,
    arg_force_full_lod_load,
    global_full_lod_load,
    arg_force_near_lod_load,
    global_near_lod_load,
    arg_bounds_radius_load,
    near_pos_one_load,
    bucket_near_p0_store,
    bucket_near_p2_store,
    near_neg_one_load,
    full_neg_one_load,
    bucket_full_p0_store,
    bucket_full_p2_store,
    full_pos_one_load,
    bucket_p1_store,
    bucket_p3_store,
    arg_sort_key_load,
    arg_obj_handle_load,
    batch_sort_key_store,
    batch_obj_slot_init_store,
    obj_cnt_cmp_load,
    batch_obj_slot_set_store,
    obj_cnt_idx_load,
    obj_handle_table_store,
    obj_cnt_inc_read,
    obj_cnt_inc_write,
    arg_lod_alpha_load,
    const_lod_scale_load,
    scratch_lod_44_store,
    scratch_lod_2c_store1,
    scratch_lod_2c_load1,
    const_zero_floor1_load,
    scratch_lod_2c_store2,
    scratch_lod_2c_load2,
    const_zero_floor2_load,
    scratch_lod_44_16ac0_load,
    batch_lod_byte_store,
    batch_draw_ctx_alpha_load,
    arg_use_alt_alpha_load,
    arg_alt_alpha_load,
    const_alpha_scale_alt_load,
    draw_ctx_alt_zero_store,
    draw_ctx_alt_val_store,
    arg_base_alpha_load,
    const_alpha_scale_base_load,
    draw_ctx_base_store,
    arg_flags_44930_load,
    pass_meta_bits_load,
    batch_meta_44930_load,
    batch_draw_ctx_2cfe0_load,
    batch_meta_44930_store,
    draw_ctx_id_load,
    batch_geom_key_2cfe0_load,
    batch_header_2cfe0_load,
    batch_geom_key_449d0_load,
    batch_header_449d0_store,
    render_globals_load,
    render_globals_flag_load,
    secondary_cnt_inc_read,
    secondary_cnt_inc_write,
    batch_header_bit6_load,
    batch_shader_pass_zero_store,
    pass_extra_idx_load,
    batch_shader_pass_set_store,
    batch_shader_pass_check_load,
    batch_header_fallback_load,
    batch_header_fallback_store,
    rollback_449d0_cnt_load,
    rollback_449d0_cnt_store,
    rollback_early_cnt_load,
    rollback_early_cnt_store,
    count,
};

template<class Memory, class Frame>
void submit_visibility_batch(Memory &memory, Frame &frame) {
    using enum Access;
    frame.save_ebx_ebp();
    const std::uint32_t bucket_arg = memory.load32(arg_bucket_load, frame.local(0x34u));
    frame.save_esi_from_eax();
    const std::uint32_t batch_idx = memory.load32(batch_cnt_load, batch_count_addr);
    const std::uint32_t next_cnt = frame.inc_and_check_batch_cap(batch_idx);
    memory.store32(batch_cnt_inc_store, batch_count_addr, next_cnt);
    if (!frame.batch_slot_and_group_valid()) {
        const std::uint32_t cur = memory.load32(rollback_early_cnt_load, batch_count_addr);
        const std::uint32_t dec = frame.rollback_early_prepare(cur);
        memory.store32(rollback_early_cnt_store, batch_count_addr, dec);
        frame.finish_rollback_early();
        return;
    }

    const std::uint32_t gkey = memory.load32(arg_geom_key_load, frame.local(0x14u));
    const std::uint32_t batch = frame.save_edi_and_compute_batch_ptr(batch_idx);
    memory.store32(batch_geom_key_store, batch + offsetof(BatchRecord, geom_key), gkey);
    const std::uint32_t vdata = memory.load32(arg_vertex_data_load, frame.local(0x1cu));
    memory.store32(batch_vertex_data_store, batch + offsetof(BatchRecord, vertex_data), vdata);
    const std::uint32_t fl_pack = memory.load32(arg_flags_packed_load, frame.local(0x14u));
    frame.pack_header_part1(fl_pack);
    const std::uint32_t old_hdr = memory.load32(batch_header_old_load, batch + offsetof(BatchRecord, header_word));
    const std::uint32_t new_hdr = frame.pack_header_part2(old_hdr);
    const std::uint32_t sub_idx = memory.load8(arg_sub_index_load, frame.local(0x2cu));
    frame.shift_shader_pass();
    memory.store8(batch_sub_index_store, batch + offsetof(BatchRecord, sub_index), sub_idx);
    const std::uint32_t mat_fl = memory.load32(arg_mat_flags_load, frame.local(0x20u));
    frame.pack_meta_fields(bucket_arg, mat_fl);
    const std::uint32_t old_meta = memory.load32(batch_meta_old_load, batch + offsetof(BatchRecord, packed_meta));
    memory.store32(batch_header_store, batch + offsetof(BatchRecord, header_word), new_hdr);
    const std::uint32_t dctx = memory.load32(arg_draw_ctx_load, frame.local(0x24u));
    memory.store32(batch_draw_ctx_store, batch + offsetof(BatchRecord, draw_context), dctx);
    const std::uint32_t extra = memory.load32(arg_extra_ptr_load, frame.local(0x30u));
    const std::uint32_t new_meta = frame.merge_meta_high_bits(old_meta);
    const std::uint32_t nib_arg = memory.load8(arg_nibble_flags_load, frame.local(0x5cu));
    memory.store32(batch_extra_ptr_store, batch + offsetof(BatchRecord, extra_ptr), extra);
    const std::uint32_t nib_old1 = memory.load8(batch_nibble_read1, batch + offsetof(BatchRecord, nibble_flags));
    const std::uint32_t nib_xor = frame.xor_nibble_byte(nib_old1, nib_arg);
    const std::uint32_t nib_old2 = memory.load8(batch_nibble_read2, batch + offsetof(BatchRecord, nibble_flags));
    memory.store32(batch_meta_store, batch + offsetof(BatchRecord, packed_meta), new_meta);
    const auto [nib_out, bucket_id] = frame.finish_nibble_and_extract_bucket(new_meta, nib_xor, nib_old2);
    memory.store8(batch_nibble_store, batch + offsetof(BatchRecord, nibble_flags), nib_out);

    if (frame.bucket_is_valid()) {
        const std::uint32_t b_plus1 = frame.compute_bucket_plus1(bucket_id);
        const std::uint32_t cur_bcnt = memory.load32(bucket_cnt_cmp_load, bucket_count_addr);
        if (frame.bucket_extends_max(cur_bcnt, b_plus1)) {
            memory.store32(bucket_cnt_max_store, bucket_count_addr, b_plus1);
        }
        const std::uint32_t meta_r = memory.load32(batch_meta_bptr_load, batch + offsetof(BatchRecord, packed_meta));
        const std::uint32_t rdata = memory.load32(arg_render_data_bptr_load, frame.local(0x40u));
        const std::uint32_t b_off = frame.extract_bucket_stride_offset(meta_r);
        memory.store32(bucket_render_data_store, bucket_render_ptr_base + b_off, rdata);
    }

    const std::uint32_t meta_b = memory.load32(batch_meta_bucket_load, batch + offsetof(BatchRecord, packed_meta));
    const std::uint32_t b_id2 = frame.extract_bucket_for_populate(meta_b);
    if (frame.bucket_is_valid()) {
        const std::uint32_t oh_check = memory.load32(arg_obj_handle_bucket_load, frame.local(0x34u));
        if (frame.obj_handle_valid(oh_check)) {
            const std::uint32_t dbias = memory.load32(arg_depth_bias_load, frame.local(0x58u));
            const std::uint32_t b_idx_scaled = frame.scale_bucket_idx9(b_id2);
            const std::uint32_t cptr = memory.load32(arg_center_ptr_load, frame.local(0x60u));
            const std::uint32_t bptr = frame.compute_bucket_ptr(b_idx_scaled);
            memory.store32(bucket_depth_bias_store, bptr + offsetof(BucketRecord, depth_bias), dbias);
            const std::uint32_t cx = memory.load32(center_x_load, cptr + 0x00u);
            const std::uint32_t b_center = frame.set_edx_bucket_center(bptr);
            memory.store32(bucket_center_x_store, b_center + 0x00u, cx);
            const std::uint32_t cy = memory.load32(center_y_load, cptr + 0x04u);
            memory.store32(bucket_center_y_store, b_center + 0x04u, cy);
            const std::uint32_t cz = memory.load32(center_z_load, cptr + 0x08u);
            memory.store32(bucket_center_z_store, b_center + 0x08u, cz);
            const std::uint32_t rdata2 = memory.load32(arg_render_data_bucket_load, frame.local(0x40u));
            memory.store32(bucket_render_data2_store, bptr + offsetof(BucketRecord, render_data), rdata2);

            bool force_full = frame.byte_nonzero(
                memory.load8(arg_force_full_lod_load, frame.local(0x44u)));
            if (!force_full) {
                force_full = frame.byte_nonzero(
                    memory.load8(global_full_lod_load, global_flag_full_lod_addr));
            }
            if (force_full) {
                frame.note_force_full_lod();
                const std::uint32_t neg1 = memory.load32(full_neg_one_load, const_neg_one_addr);
                memory.store32(bucket_full_p0_store, bptr + offsetof(BucketRecord, plane_0), neg1);
                memory.store32(bucket_full_p2_store, bptr + offsetof(BucketRecord, plane_2), neg1);
                const std::uint32_t pos1 = memory.load32(full_pos_one_load, const_pos_one_addr);
                memory.store32(bucket_p1_store, bptr + offsetof(BucketRecord, plane_1), pos1);
                memory.store32(bucket_p3_store, bptr + offsetof(BucketRecord, plane_3), pos1);
            } else {
                bool force_near = frame.byte_nonzero(
                    memory.load8(arg_force_near_lod_load, frame.local(0x48u)));
                if (!force_near) {
                    force_near = frame.byte_nonzero(
                        memory.load8(global_near_lod_load, global_flag_near_lod_addr));
                }
                if (force_near) {
                    frame.note_force_near_lod();
                    const std::uint32_t pos1 = memory.load32(near_pos_one_load, const_pos_one_addr);
                    memory.store32(bucket_near_p0_store, bptr + offsetof(BucketRecord, plane_0), pos1);
                    memory.store32(bucket_near_p2_store, bptr + offsetof(BucketRecord, plane_2), pos1);
                    const std::uint32_t neg1 = memory.load32(near_neg_one_load, const_neg_one_addr);
                    memory.store32(bucket_p1_store, bptr + offsetof(BucketRecord, plane_1), neg1);
                    memory.store32(bucket_p3_store, bptr + offsetof(BucketRecord, plane_3), neg1);
                } else {
                    frame.set_esi_bucket_planes(bptr);
                    const std::uint32_t brad = memory.load32(arg_bounds_radius_load, frame.local(0x64u));
                    frame.call_compute_planes(brad);
                }
            }
        }
    }

    const std::uint32_t skey = memory.load16(arg_sort_key_load, frame.local(0x28u));
    const std::uint32_t obj_h = memory.load32(arg_obj_handle_load, frame.local(0x34u));
    frame.cmp_obj_handle(obj_h);
    memory.store16(batch_sort_key_store, batch + offsetof(BatchRecord, sort_key), skey);
    memory.store8(batch_obj_slot_init_store, batch_obj_slot_base + batch_idx, 0xffu);
    if (frame.obj_handle_non_invalid()) {
        const std::uint32_t ocnt = memory.load32(obj_cnt_cmp_load, obj_count_addr);
        if (frame.obj_count_below_cap(ocnt)) {
            memory.store8(batch_obj_slot_set_store, batch_obj_slot_base + batch_idx, ocnt & 0xffu);
            const std::uint32_t oidx = memory.load32(obj_cnt_idx_load, obj_count_addr);
            memory.store32(obj_handle_table_store, obj_handles_base + oidx * 4u, obj_h);
            const std::uint32_t old_oc = memory.load32(obj_cnt_inc_read, obj_count_addr);
            memory.store32(obj_cnt_inc_write, obj_count_addr, frame.inc32(old_oc));
        }
    }

    // Quantized LOD fade byte (0x4CD3A4[batch_idx]).
    (void)memory.load32(arg_lod_alpha_load, frame.local(0x38u));
    const std::uint32_t lod_scaled = frame.mul_xmm2_mem(memory.load32(const_lod_scale_load, const_lod_scale_addr));
    memory.store32(scratch_lod_44_store, frame.local(0x44u), lod_scaled);
    memory.store32(scratch_lod_2c_store1, frame.local(0x2cu), lod_scaled);
    (void)memory.load32(scratch_lod_2c_load1, frame.local(0x2cu));
    frame.floor_xmm0_against_zero(memory.load32(const_zero_floor1_load, const_zero_addr));
    std::uint32_t lod_byte = 0u;
    if (frame.lod_floor_negative()) {
        lod_byte = frame.zero_eax_lod();
    } else {
        memory.store32(scratch_lod_2c_store2, frame.local(0x2cu), lod_scaled);
        (void)memory.load32(scratch_lod_2c_load2, frame.local(0x2cu));
        frame.floor_xmm0_against_zero(memory.load32(const_zero_floor2_load, const_zero_addr));
        if (frame.lod_floor_above_255()) {
            lod_byte = frame.set_eax_255();
        } else {
            const std::uint32_t fl_arg = memory.load32(scratch_lod_44_16ac0_load, frame.local(0x44u));
            lod_byte = frame.call_quantize_16ac0(fl_arg);
        }
    }
    memory.store8(batch_lod_byte_store, batch_lod_bytes_base + batch_idx, lod_byte & 0xffu);

    // Optional draw-context alpha byte (+0x76 or +0x77).
    const std::uint32_t dctx_a = memory.load32(batch_draw_ctx_alpha_load, batch + offsetof(BatchRecord, draw_context));
    if (frame.draw_ctx_and_obj_valid(dctx_a, obj_h)) {
        const std::uint32_t use_alt = memory.load8(arg_use_alt_alpha_load, frame.local(0x4cu));
        if (frame.use_alt_alpha(use_alt)) {
            (void)memory.load32(arg_alt_alpha_load, frame.local(0x50u));
            frame.mul_xmm0_and_cvtt_alpha(memory.load32(const_alpha_scale_alt_load, const_alpha_scale_addr));
            if (frame.alpha_is_negative()) {
                memory.store8(draw_ctx_alt_zero_store, dctx_a + offsetof(DrawContext, alt_alpha_byte),
                    frame.zero_eax_alpha());
            } else {
                memory.store8(draw_ctx_alt_val_store, dctx_a + offsetof(DrawContext, alt_alpha_byte),
                    frame.clamp_alpha_255());
            }
        } else {
            (void)memory.load32(arg_base_alpha_load, frame.local(0x54u));
            frame.mul_xmm0_and_cvtt_alpha(memory.load32(const_alpha_scale_base_load, const_alpha_scale_addr));
            const std::uint32_t ab = frame.clamp_alpha_0_255();
            memory.store8(draw_ctx_base_store, dctx_a + offsetof(DrawContext, base_alpha_byte), ab);
        }
    }

    // Finalize pass metadata via 44930, 2CFE0, 449D0.
    const std::uint32_t fl_44 = memory.load32(arg_flags_44930_load, frame.local(0x14u));
    const std::uint32_t pass_meta = frame.call_lookup_pass_44930_first(fl_44, batch_idx);
    const std::uint32_t mbits = memory.load16(pass_meta_bits_load, pass_meta + offsetof(PassMeta, meta_bits));
    const std::uint32_t cur_meta = memory.load32(batch_meta_44930_load, batch + offsetof(BatchRecord, packed_meta));
    const std::uint32_t upd_meta = frame.merge_pass_meta_top3(mbits, cur_meta);
    const std::uint32_t dctx_2c = memory.load32(batch_draw_ctx_2cfe0_load, batch + offsetof(BatchRecord, draw_context));
    frame.test_dctx_2cfe0(dctx_2c);
    memory.store32(batch_meta_44930_store, batch + offsetof(BatchRecord, packed_meta), upd_meta);
    if (frame.dctx_2cfe0_nonnull()) {
        (void)memory.load32(draw_ctx_id_load, dctx_2c + offsetof(DrawContext, id));
    } else {
        frame.set_eax_invalid_for_2cfe0();
    }
    (void)memory.load32(batch_geom_key_2cfe0_load, batch + offsetof(BatchRecord, geom_key));
    const std::uint32_t hash_top = frame.call_hash_2cfe0(upd_meta);

    const std::uint32_t hdr_2c = memory.load32(batch_header_2cfe0_load, batch + offsetof(BatchRecord, header_word));
    const std::uint32_t gkey_44 = memory.load32(batch_geom_key_449d0_load, batch + offsetof(BatchRecord, geom_key));
    const std::uint32_t final_hdr = frame.prepare_449d0(hash_top, hdr_2c, gkey_44, batch_idx);
    memory.store32(batch_header_449d0_store, batch + offsetof(BatchRecord, header_word), final_hdr);
    if (!frame.call_commit_449d0()) {
        const std::uint32_t cur = memory.load32(rollback_449d0_cnt_load, batch_count_addr);
        const std::uint32_t dec = frame.rollback_449d0_prepare(cur);
        memory.store32(rollback_449d0_cnt_store, batch_count_addr, dec);
        frame.finish_rollback_449d0();
        return;
    }

    const std::uint32_t rglob = memory.load32(render_globals_load, render_globals_ptr);
    const std::uint32_t rflag = memory.load32(render_globals_flag_load, rglob + render_globals_flag_off);
    if (frame.render_globals_flag_zero(rflag)) {
        const std::uint32_t old_sc = memory.load32(secondary_cnt_inc_read, secondary_count_addr);
        memory.store32(secondary_cnt_inc_write, secondary_count_addr, frame.inc32(old_sc));
    }

    const std::uint32_t hdr_b6 = memory.load32(batch_header_bit6_load, batch + offsetof(BatchRecord, header_word));
    if (!frame.header_has_bit6(hdr_b6)) {
        frame.finish_normal_set_ax(batch_idx);
        return;
    }

    const std::uint32_t pmeta2 = frame.call_lookup_pass_44930_second(hdr_b6, batch_idx);
    memory.store32(batch_shader_pass_zero_store, batch + offsetof(BatchRecord, shader_pass), 0u);
    const std::uint32_t eidx = memory.load16(pass_extra_idx_load, pmeta2 + offsetof(PassMeta, extra_index));
    if (frame.extra_index_nonzero(eidx, rglob)) {
        const std::uint32_t spass = frame.call_resolve_135dc0(eidx);
        memory.store32(batch_shader_pass_set_store, batch + offsetof(BatchRecord, shader_pass), spass);
    }

    const std::uint32_t spass_chk = memory.load32(batch_shader_pass_check_load, batch + offsetof(BatchRecord, shader_pass));
    if (frame.shader_pass_nonnull(spass_chk, batch_idx)) {
        frame.finish_normal_keep_ax();
        return;
    }

    const std::uint32_t hdr_fb = memory.load32(batch_header_fallback_load, batch + offsetof(BatchRecord, header_word));
    memory.store32(batch_header_fallback_store, batch + offsetof(BatchRecord, header_word),
        frame.clear_bit6_set_bit0(hdr_fb));
    frame.finish_bit6_fallback();
}

} // namespace halo2::native_render_visibility_batch_submit
