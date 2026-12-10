#pragma once
// Native TU1.5 AI clump statistics rollup (20A830).
// Pure systems logic: recursively rolls up descendant clumps and each clump's
// linked prop list into counts (+0x24/+0x2C), weighted average (+0x26/+0x30),
// max alert level (+0x34), flagged byte (+0x28), and initial count snapshot
// (+0x2A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_stats_rollup {

inline constexpr std::uint32_t ai_clumps_array_ptr = 0x52be80u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t frame_size = 0x0cu;
inline constexpr std::uint32_t clump_stride = 0x38u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_count16 = 0xffffu;
inline constexpr std::uint32_t prop_flag_shift = 4u;
inline constexpr std::uint8_t prop_flag_mask = 0x01u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ClumpRecord {
    std::byte pad0[0x04];
    std::uint32_t first_child_clump;
    std::uint32_t first_prop;
    std::uint32_t next_sibling_clump;
    std::byte pad10[0x14];
    std::int16_t count_a;
    std::int16_t weight_sum;
    std::uint8_t flagged_byte;
    std::byte pad29[0x01];
    std::int16_t initial_count_a;
    std::int16_t count_b;
    std::byte pad2e[0x02];
    std::uint32_t avg_value;
    std::int16_t max_alert_level;
    std::byte pad36[0x02];
};
static_assert(offsetof(ClumpRecord, first_child_clump) == 0x04u);
static_assert(offsetof(ClumpRecord, first_prop) == 0x08u);
static_assert(offsetof(ClumpRecord, next_sibling_clump) == 0x0cu);
static_assert(offsetof(ClumpRecord, count_a) == 0x24u);
static_assert(offsetof(ClumpRecord, weight_sum) == 0x26u);
static_assert(offsetof(ClumpRecord, flagged_byte) == 0x28u);
static_assert(offsetof(ClumpRecord, initial_count_a) == 0x2au);
static_assert(offsetof(ClumpRecord, count_b) == 0x2cu);
static_assert(offsetof(ClumpRecord, avg_value) == 0x30u);
static_assert(offsetof(ClumpRecord, max_alert_level) == 0x34u);
static_assert(sizeof(ClumpRecord) == clump_stride);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint8_t flags_2;
    std::byte pad3[0x05];
    std::int16_t weight;
    std::int16_t count_a;
    std::byte padc[0x04];
    std::uint32_t value;
    std::byte pad14[0x02];
    std::int16_t count_b;
    std::byte pad18[0x0e];
    std::int8_t alert_level;
    std::byte pad27[0x4d];
    std::int16_t next_clump_prop;
    std::byte pad76[0x22];
};
static_assert(offsetof(PropRecord, flags_2) == 0x02u);
static_assert(offsetof(PropRecord, weight) == 0x08u);
static_assert(offsetof(PropRecord, count_a) == 0x0au);
static_assert(offsetof(PropRecord, value) == 0x10u);
static_assert(offsetof(PropRecord, count_b) == 0x16u);
static_assert(offsetof(PropRecord, alert_level) == 0x26u);
static_assert(offsetof(PropRecord, next_clump_prop) == 0x74u);
static_assert(sizeof(PropRecord) == prop_stride);

enum class Access : unsigned {
    clumps_ptr_init,
    clumps_data_init,
    handle_arg_load,
    first_child_load,
    local_flag_init,
    local_zero_18,
    local_zero_14,
    clump_max_alert_init,
    clump_weight_init,
    local_weighted_sum_init,
    clumps_ptr_child,
    clumps_data_child,
    child_flagged_load,
    child_count_a_load,
    child_count_b_load,
    local_flag_read,
    local_flag_write,
    child_alert_load,
    self_alert_cmp_child,
    self_alert_store_child,
    child_weight_add_load,
    self_weight_read_child,
    self_weight_write_child,
    child_weight_pos_check,
    child_weight_sext_load,
    child_avg_load,
    local_weighted_sum_add_child,
    local_weighted_sum_store_child,
    child_next_sibling_load,
    local_weighted_sum_reload,
    local_flag_reload,
    first_prop_load,
    props_ptr_load,
    props_data_load,
    prop_count_a_load,
    prop_count_b_load,
    prop_flags2_load,
    prop_weight_add_load,
    self_weight_read_prop,
    self_weight_write_prop,
    prop_weight_pos_check,
    prop_weight_sext_load,
    prop_value_load,
    local_weighted_sum_store_prop,
    prop_alert_load,
    self_alert_cmp_prop,
    self_alert_store_prop,
    prop_next_load,
    final_weight_load,
    prev_count_b_load,
    avg_value_store,
    prev_count_a_load,
    initial_count_a_from_total,
    initial_count_a_from_prev,
    final_count_a_store,
    final_count_b_store,
    final_flagged_store,
    count,
};

template<class Memory, class Frame>
void rollup_clump_stats(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t clumps_array = memory.load32(clumps_ptr_init, ai_clumps_array_ptr);
    const std::uint32_t clumps_data = memory.load32(clumps_data_init, clumps_array + offsetof(DataArray, data));
    frame.zero_xmm0_and_save_regs();
    const std::uint32_t handle = memory.load32(handle_arg_load, frame.local(0x1cu));
    const std::uint32_t clump = frame.compute_clump_ptr(handle, clumps_data);
    std::uint32_t child = memory.load32(first_child_load, clump + offsetof(ClumpRecord, first_child_clump));
    frame.init_accumulators_and_compare_child(child);
    memory.store8(local_flag_init, frame.local(0x20u), frame.flag_byte());
    memory.store32(local_zero_18, frame.local(0x18u), 0u);
    memory.store32(local_zero_14, frame.local(0x14u), 0u);
    memory.store16(clump_max_alert_init, clump + offsetof(ClumpRecord, max_alert_level), 0u);
    memory.store16(clump_weight_init, clump + offsetof(ClumpRecord, weight_sum), 0u);
    memory.store32(local_weighted_sum_init, frame.local(0x10u), frame.xmm0_bits());
    frame.zero_counts();

    if (frame.has_child_clumps()) {
        for (;;) {
            frame.recurse_child(child);
            const std::uint32_t c_arr = memory.load32(clumps_ptr_child, ai_clumps_array_ptr);
            const std::uint32_t c_data = memory.load32(clumps_data_child, c_arr + offsetof(DataArray, data));
            const std::uint32_t c_off = frame.scale_child_offset(child);
            const std::uint32_t c_flag = memory.load8(
                child_flagged_load, c_off + c_data + offsetof(ClumpRecord, flagged_byte));
            frame.add_count_a(memory.load16(child_count_a_load, c_off + c_data + offsetof(ClumpRecord, count_a)));
            frame.add_count_b(memory.load16(child_count_b_load, c_off + c_data + offsetof(ClumpRecord, count_b)));
            const std::uint32_t child_ptr = frame.add_child_base(c_off, c_data);

            const std::uint32_t cur_flag = memory.load8(local_flag_read, frame.local(0x20u));
            memory.store8(local_flag_write, frame.local(0x20u), frame.or_flag_byte(cur_flag, c_flag));

            const std::uint32_t child_alert = memory.load16(
                child_alert_load, child_ptr + offsetof(ClumpRecord, max_alert_level));
            const std::uint32_t cur_alert = memory.load16(
                self_alert_cmp_child, clump + offsetof(ClumpRecord, max_alert_level));
            if (frame.alert_greater(child_alert, cur_alert)) {
                memory.store16(self_alert_store_child, clump + offsetof(ClumpRecord, max_alert_level), child_alert);
            }

            const std::uint32_t child_weight = memory.load16(
                child_weight_add_load, child_ptr + offsetof(ClumpRecord, weight_sum));
            const std::uint32_t cur_weight = memory.load16(
                self_weight_read_child, clump + offsetof(ClumpRecord, weight_sum));
            memory.store16(self_weight_write_child, clump + offsetof(ClumpRecord, weight_sum),
                frame.add_weight16(cur_weight, child_weight));

            const std::uint32_t chk_weight = memory.load16(
                child_weight_pos_check, child_ptr + offsetof(ClumpRecord, weight_sum));
            if (frame.weight_positive(chk_weight)) {
                const std::uint32_t w_sext = frame.sextend_weight_ecx(
                    memory.load16(child_weight_sext_load, child_ptr + offsetof(ClumpRecord, weight_sum)));
                const std::uint32_t c_avg = memory.load32(
                    child_avg_load, child_ptr + offsetof(ClumpRecord, avg_value));
                const std::uint32_t cur_sum = memory.load32(local_weighted_sum_add_child, frame.local(0x10u));
                const std::uint32_t new_sum = frame.accumulate_child_weighted(w_sext, c_avg, cur_sum);
                memory.store32(local_weighted_sum_store_child, frame.local(0x10u), new_sum);
            }

            child = memory.load32(child_next_sibling_load, child_ptr + offsetof(ClumpRecord, next_sibling_clump));
            if (!frame.more_child_clumps(child)) break;
        }
        (void)memory.load32(local_weighted_sum_reload, frame.local(0x10u));
        (void)memory.load8(local_flag_reload, frame.local(0x20u));
        frame.zero_ecx();
    }

    std::uint32_t prop_handle = memory.load32(first_prop_load, clump + offsetof(ClumpRecord, first_prop));
    if (frame.has_props(prop_handle)) {
        const std::uint32_t props_array = memory.load32(props_ptr_load, ai_props_array_ptr);
        for (;;) {
            const std::uint32_t props_data = memory.load32(props_data_load, props_array + offsetof(DataArray, data));
            const std::uint32_t prop_off = frame.scale_prop_offset(prop_handle);
            frame.add_count_a(memory.load16(prop_count_a_load, prop_off + props_data + offsetof(PropRecord, count_a)));
            frame.add_count_b(memory.load16(prop_count_b_load, prop_off + props_data + offsetof(PropRecord, count_b)));
            const std::uint32_t prop_ptr = frame.add_prop_base_and_zero_ecx(prop_off, props_data);
            const std::uint32_t flags_2 = memory.load8(prop_flags2_load, prop_ptr + offsetof(PropRecord, flags_2));
            frame.merge_prop_flag(flags_2);

            const std::uint32_t prop_weight = memory.load16(prop_weight_add_load, prop_ptr + offsetof(PropRecord, weight));
            const std::uint32_t cur_weight = memory.load16(
                self_weight_read_prop, clump + offsetof(ClumpRecord, weight_sum));
            memory.store16(self_weight_write_prop, clump + offsetof(ClumpRecord, weight_sum),
                frame.add_weight16(cur_weight, prop_weight));

            const std::uint32_t chk_weight = memory.load16(prop_weight_pos_check, prop_ptr + offsetof(PropRecord, weight));
            if (frame.weight_positive(chk_weight)) {
                const std::uint32_t w_sext = frame.sextend_weight_ecx(
                    memory.load16(prop_weight_sext_load, prop_ptr + offsetof(PropRecord, weight)));
                const std::uint32_t prop_val = memory.load32(prop_value_load, prop_ptr + offsetof(PropRecord, value));
                const std::uint32_t new_sum = frame.accumulate_prop_weighted(w_sext, prop_val);
                memory.store32(local_weighted_sum_store_prop, frame.local(0x10u), new_sum);
                frame.copy_xmm1_to_xmm0();
            }

            const std::uint32_t prop_alert = frame.sextend_alert8_cx(
                memory.load8(prop_alert_load, prop_ptr + offsetof(PropRecord, alert_level)));
            const std::uint32_t cur_alert = memory.load16(
                self_alert_cmp_prop, clump + offsetof(ClumpRecord, max_alert_level));
            if (frame.alert_greater(prop_alert, cur_alert)) {
                memory.store16(self_alert_store_prop, clump + offsetof(ClumpRecord, max_alert_level), prop_alert);
            }

            prop_handle = frame.sextend_next_prop(
                memory.load16(prop_next_load, prop_ptr + offsetof(PropRecord, next_clump_prop)));
            if (!frame.more_props(prop_handle)) break;
        }
        frame.zero_ecx();
    }

    const std::uint32_t final_weight = memory.load16(final_weight_load, clump + offsetof(ClumpRecord, weight_sum));
    frame.finalize_average(final_weight);

    const std::uint32_t prev_b = memory.load16(prev_count_b_load, clump + offsetof(ClumpRecord, count_b));
    frame.compare_prev_b_invalid(prev_b);
    memory.store32(avg_value_store, clump + offsetof(ClumpRecord, avg_value), frame.xmm0_bits());
    if (frame.should_update_initial_count_a(prev_b)) {
        const std::uint32_t prev_a = memory.load16(prev_count_a_load, clump + offsetof(ClumpRecord, count_a));
        if (frame.prev_a_is_invalid(prev_a)) {
            memory.store16(initial_count_a_from_total, clump + offsetof(ClumpRecord, initial_count_a), frame.count_a());
        } else {
            memory.store16(initial_count_a_from_prev, clump + offsetof(ClumpRecord, initial_count_a), prev_a);
        }
    }

    frame.pop_edi();
    memory.store16(final_count_a_store, clump + offsetof(ClumpRecord, count_a), frame.count_a());
    memory.store16(final_count_b_store, clump + offsetof(ClumpRecord, count_b), frame.count_b());
    memory.store8(final_flagged_store, clump + offsetof(ClumpRecord, flagged_byte), frame.flag_byte());
    frame.finish();
}

} // namespace halo2::native_ai_clump_stats_rollup
