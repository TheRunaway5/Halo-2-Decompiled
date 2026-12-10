#pragma once
// Native TU1.5 looping sound combined-routing mix-bin builder (2B9450).
// Emits 4 base speaker mix-bin (bin_id, attenuated_millibel) entries into the
// output array (arg4, count at +0x40) from primary routing parameters (arg1),
// normalizing each dB level in [-64.0, 0.0] via run_12db00 and scaling by
// 0x46A53C. Depending on mode (arg3): mode 0 appends 1 extra bin (id 0x0A),
// mode 1 appends 2 extra bins (id 0x0A) summed with secondary->gain (+0x18),
// and any other mode appends no extra bins. Returns RET 16.
#include <cstddef>
#include <cstdint>

namespace halo2::native_loop_combined_routing {

inline constexpr std::uint32_t attenuation_scale_global = 0x46a53cu;
inline constexpr std::uint32_t range_normalize_target = 0x12db00u;
inline constexpr std::uint32_t min_db_bits = 0xc2800000u; // -64.0f
inline constexpr std::uint32_t max_db_bits = 0x00000000u; // 0.0f
inline constexpr std::uint32_t aux_bin_id = 0x0au;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct RoutingInputLayout {
    std::uint32_t flags;   // +0x00 (bit 3 selects surround vs stereo bin pair)
    float gain_a;          // +0x04
    float gain_b;          // +0x08
    std::byte pad_0c[0x0cu];
    float bin_db_0;        // +0x18
    float bin_db_1;        // +0x1C
    float bin_db_2;        // +0x20
    float bin_db_3;        // +0x24
};
static_assert(offsetof(RoutingInputLayout, gain_a) == 0x04u);
static_assert(offsetof(RoutingInputLayout, gain_b) == 0x08u);
static_assert(offsetof(RoutingInputLayout, bin_db_0) == 0x18u);
static_assert(offsetof(RoutingInputLayout, bin_db_3) == 0x24u);

struct SecondaryRoutingLayout {
    std::byte pad_00[0x18u];
    float extra_db; // +0x18
};
static_assert(offsetof(SecondaryRoutingLayout, extra_db) == 0x18u);

struct MixBinEntryLayout {
    std::uint32_t bin_id;
    std::int32_t millibels;
};
static_assert(sizeof(MixBinEntryLayout) == 8u);

struct MixBinBufferLayout {
    MixBinEntryLayout entries[8]; // +0x00..+0x3F
    std::uint32_t count;          // +0x40
};
static_assert(offsetof(MixBinBufferLayout, count) == 0x40u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct loop_combined_routing {
    enum class Access : unsigned {
        out_bins_arg_read,
        count_0_read,
        in_params_arg_read,
        in_flags_read,
        in_gain_a_read,
        in_gain_b_read,
        arg1_gain_a_write,
        in_bin_db_0_read,
        arg1_gain_a_add_read,
        bin0_id_write,
        arg1_combined_write,
        count_0_val_read,
        scale_0_read,
        bin0_val_write,
        count_0_inc_read,
        count_0_inc_write,
        in_bin_db_1_read,
        bin1_id_write,
        count_1_val_read,
        scale_1_read,
        bin1_val_write,
        count_1_inc_read,
        count_1_inc_write,
        in_bin_db_2_read,
        bin2_id_write,
        count_2_val_read,
        scale_2_read,
        bin2_val_write,
        count_2_inc_read,
        count_2_inc_write,
        in_bin_db_3_read,
        bin3_id_write,
        count_3_val_read,
        scale_3_read,
        bin3_val_write,
        count_3_inc_read,
        mode_arg_read,
        count_3_inc_write,
        mode1_gain_read,
        sec_extra_db_a_read,
        mode1_scratch_a_write,
        mode1_scratch_a_add_read,
        mode1_sum_a_write,
        mode1_sum_a_read,
        bin4_mode1_id_write,
        count_4_mode1_val_read,
        scale_4_mode1_read,
        bin4_mode1_val_write,
        count_4_mode1_inc_read,
        count_4_mode1_inc_write,
        sec_extra_db_b_read,
        mode1_scratch_b_write,
        mode1_scratch_b_add_read,
        mode1_sum_b_write,
        bin5_mode1_id_write,
        mode1_sum_b_read,
        count_5_mode1_val_read,
        scale_5_mode1_read,
        bin5_mode1_val_write,
        count_5_mode1_final_read,
        count_5_mode1_final_write,
        mode0_gain_read,
        bin4_mode0_id_write,
        count_4_mode0_val_read,
        scale_4_mode0_read,
        bin4_mode0_val_write,
        count_4_mode0_rmw_read,
        count_4_mode0_rmw_write,
    };

    enum class Outcome : unsigned {
        mode_zero_single_extra_bin,
        mode_one_dual_extra_bins,
        mode_other_base_four_bins,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t secondary_ptr) {
        using enum Access;

        frame.push_initial();
        const std::uint32_t out_bins = memory.load32(out_bins_arg_read, frame.esp_off(0x1cu));
        const std::uint32_t count0 = memory.load32(
            count_0_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        frame.push_edi();
        const std::uint32_t in_params = memory.load32(in_params_arg_read, frame.esp_off(0x14u));
        const std::uint32_t flags = memory.load32(in_flags_read, at(in_params, offsetof(RoutingInputLayout, flags)));
        const std::uint32_t gain_a = memory.load32(in_gain_a_read, at(in_params, offsetof(RoutingInputLayout, gain_a)));
        const std::uint32_t gain_b = memory.load32(in_gain_b_read, at(in_params, offsetof(RoutingInputLayout, gain_b)));

        const bool surround_bit = frame.decode_surround_flag(secondary_ptr, flags);
        memory.store32(arg1_gain_a_write, frame.esp_off(0x14u), gain_a);
        const std::uint32_t db0 = memory.load32(in_bin_db_0_read, at(in_params, offsetof(RoutingInputLayout, bin_db_0)));
        const std::uint32_t gain_a_r = memory.load32(arg1_gain_a_add_read, frame.esp_off(0x14u));
        const std::uint32_t combined = frame.add_gain_and_push_bin0(gain_b, gain_a_r, db0);
        const std::uint32_t bin0_id = frame.compute_bin0_id();
        memory.store32(bin0_id_write, out_bins + count0 * 8u, bin0_id);
        frame.set_cl_one();
        memory.store32(arg1_combined_write, frame.esp_off(0x20u), combined);
        frame.call_normalize(0x2b949du, 0x2b94a2u);

        const std::uint32_t c0_val = memory.load32(count_0_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc0 = memory.load32(scale_0_read, attenuation_scale_global);
        const std::uint32_t mb0 = frame.convert_norm_to_mb(sc0);
        memory.store32(bin0_val_write, out_bins + c0_val * 8u + 4u, mb0);

        // Bin 1
        const std::uint32_t c0_prev = memory.load32(count_0_inc_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t c1 = frame.inc_ecx_and_neg_surround(c0_prev, surround_bit);
        memory.store32(count_0_inc_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c1);
        frame.copy_eax_from_ecx(c1);
        const std::uint32_t db1 = memory.load32(in_bin_db_1_read, at(in_params, offsetof(RoutingInputLayout, bin_db_1)));
        const std::uint32_t bin1_id = frame.push_bin1_and_compute_id(db1);
        memory.store32(bin1_id_write, out_bins + c1 * 8u, bin1_id);
        frame.call_normalize(0x2b94e5u, 0x2b94eau);

        const std::uint32_t c1_val = memory.load32(count_1_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc1 = memory.load32(scale_1_read, attenuation_scale_global);
        const std::uint32_t mb1 = frame.convert_norm_to_mb(sc1);
        memory.store32(bin1_val_write, out_bins + c1_val * 8u + 4u, mb1);

        // Bin 2
        const std::uint32_t c1_prev = memory.load32(count_1_inc_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t c2 = frame.inc_eax_and_test_surround(c1_prev, surround_bit);
        memory.store32(count_1_inc_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c2);
        const std::uint32_t db2 = memory.load32(in_bin_db_2_read, at(in_params, offsetof(RoutingInputLayout, bin_db_2)));
        const std::uint32_t bin2_id = frame.push_bin2_and_compute_id(db2);
        memory.store32(bin2_id_write, out_bins + c2 * 8u, bin2_id);
        frame.call_normalize(0x2b952du, 0x2b9532u);

        const std::uint32_t c2_val = memory.load32(count_2_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc2 = memory.load32(scale_2_read, attenuation_scale_global);
        const std::uint32_t mb2 = frame.convert_norm_to_mb(sc2);
        memory.store32(bin2_val_write, out_bins + c2_val * 8u + 4u, mb2);

        // Bin 3
        const std::uint32_t c2_prev = memory.load32(count_2_inc_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t c3 = frame.inc_edx(c2_prev);
        memory.store32(count_2_inc_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c3);
        const std::uint32_t db3 = memory.load32(in_bin_db_3_read, at(in_params, offsetof(RoutingInputLayout, bin_db_3)));
        const std::uint32_t bin3_id = frame.push_bin3_and_compute_id(c3, db3, surround_bit);
        memory.store32(bin3_id_write, out_bins + c3 * 8u, bin3_id);
        frame.call_normalize(0x2b9577u, 0x2b957cu);

        const std::uint32_t c3_val = memory.load32(count_3_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc3 = memory.load32(scale_3_read, attenuation_scale_global);
        const std::uint32_t mb3 = frame.convert_norm_to_mb(sc3);
        memory.store32(bin3_val_write, out_bins + c3_val * 8u + 4u, mb3);

        // Mode dispatch
        const std::uint32_t c3_prev = memory.load32(count_3_inc_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t mode = memory.load32(mode_arg_read, frame.esp_off(0x1cu));
        const std::uint32_t c4 = frame.inc_edi_and_test_mode(c3_prev, mode);
        memory.store32(count_3_inc_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c4);
        frame.copy_ecx_from_edi(c4);

        if (frame.mode_is_zero()) {
            const std::uint32_t g = memory.load32(mode0_gain_read, frame.esp_off(0x14u));
            frame.push_mode0_head(g);
            memory.store32(bin4_mode0_id_write, out_bins + c4 * 8u, aux_bin_id);
            frame.push_mode0_tail_and_call();
            const std::uint32_t c4_val = memory.load32(
                count_4_mode0_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
            const std::uint32_t sc4 = memory.load32(scale_4_mode0_read, attenuation_scale_global);
            const std::uint32_t mb4 = frame.convert_norm_to_mb(sc4);
            memory.store32(bin4_mode0_val_write, out_bins + c4_val * 8u + 4u, mb4);
            const std::uint32_t c4_rmw = memory.load32(
                count_4_mode0_rmw_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
            const std::uint32_t c5 = frame.inc_value(c4_rmw);
            memory.store32(count_4_mode0_rmw_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c5);
            frame.finish_common();
            return Outcome::mode_zero_single_extra_bin;
        }

        if (!frame.dec_mode_is_zero()) {
            frame.finish_common();
            return Outcome::mode_other_base_four_bins;
        }

        // Mode 1: two extra bins summed with secondary->extra_db
        const std::uint32_t g_saved = memory.load32(mode1_gain_read, frame.esp_off(0x14u));
        const std::uint32_t extra_a = memory.load32(
            sec_extra_db_a_read, at(secondary_ptr, offsetof(SecondaryRoutingLayout, extra_db)));
        memory.store32(mode1_scratch_a_write, frame.esp_off(0x14u), g_saved);
        const std::uint32_t g_a_in = memory.load32(mode1_scratch_a_add_read, frame.esp_off(0x14u));
        const std::uint32_t sum_a = frame.add_ss(extra_a, g_a_in);
        memory.store32(mode1_sum_a_write, frame.esp_off(0x14u), sum_a);
        const std::uint32_t sum_a_r = memory.load32(mode1_sum_a_read, frame.esp_off(0x14u));
        frame.push_mode1_a_head(sum_a_r);
        memory.store32(bin4_mode1_id_write, out_bins + c4 * 8u, aux_bin_id);
        frame.push_mode1_a_tail_and_call();

        const std::uint32_t c4_m1 = memory.load32(
            count_4_mode1_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc4_m1 = memory.load32(scale_4_mode1_read, attenuation_scale_global);
        const std::uint32_t mb4_m1 = frame.convert_norm_to_mb_edx(sc4_m1);
        memory.store32(bin4_mode1_val_write, out_bins + c4_m1 * 8u + 4u, mb4_m1);

        const std::uint32_t c4_inc = memory.load32(
            count_4_mode1_inc_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t c5_m1 = frame.inc_ebx(c4_inc);
        memory.store32(count_4_mode1_inc_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c5_m1);

        const std::uint32_t extra_b = memory.load32(
            sec_extra_db_b_read, at(secondary_ptr, offsetof(SecondaryRoutingLayout, extra_db)));
        frame.copy_eax_from_ebx(c5_m1);
        memory.store32(mode1_scratch_b_write, frame.esp_off(0x14u), g_saved);
        const std::uint32_t g_b_in = memory.load32(mode1_scratch_b_add_read, frame.esp_off(0x14u));
        const std::uint32_t sum_b = frame.add_ss(extra_b, g_b_in);
        memory.store32(mode1_sum_b_write, frame.esp_off(0x14u), sum_b);
        memory.store32(bin5_mode1_id_write, out_bins + c5_m1 * 8u, aux_bin_id);
        const std::uint32_t sum_b_r = memory.load32(mode1_sum_b_read, frame.esp_off(0x14u));
        frame.push_mode1_b_and_call(sum_b_r);

        const std::uint32_t c5_val = memory.load32(
            count_5_mode1_val_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t sc5_m1 = memory.load32(scale_5_mode1_read, attenuation_scale_global);
        const std::uint32_t mb5_m1 = frame.convert_norm_to_mb_ecx(sc5_m1);
        memory.store32(bin5_mode1_val_write, out_bins + c5_val * 8u + 4u, mb5_m1);

        const std::uint32_t c5_final = memory.load32(
            count_5_mode1_final_read, at(out_bins, offsetof(MixBinBufferLayout, count)));
        const std::uint32_t c6 = frame.pop_edi_and_inc_eax(c5_final);
        memory.store32(count_5_mode1_final_write, at(out_bins, offsetof(MixBinBufferLayout, count)), c6);
        frame.finish_mode1();
        return Outcome::mode_one_dual_extra_bins;
    }
};

} // namespace halo2::native_loop_combined_routing
