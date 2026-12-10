#pragma once
// Native TU1.5 workshop unit impervious-flag setter builtin (2AD5B0).
// Evaluates macro arguments via 0x212010; when non-null and unit_datum != -1,
// looks up the unit object via 0x4ECBD0, sets or clears bit 1 of
// unit->control_flags (+0x134), and publishes 0 to the script thread via 0x211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_unit_impervious {

inline constexpr std::uint32_t hs_function_table_global = 0x480c00u;
inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t hs_eval_args_target = 0x212010u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t unit_impervious_bit = 0x2u;
inline constexpr std::uint32_t unit_impervious_clear_mask = 0xfffffffdu;

struct HsFunctionDefLayout {
    std::byte pad_00[0x0cu];
    std::int16_t param_count; // +0x0c
    std::uint8_t param_types; // +0x0e
};
static_assert(offsetof(HsFunctionDefLayout, param_count) == 0x0cu);
static_assert(offsetof(HsFunctionDefLayout, param_types) == 0x0eu);

struct ImperviousArgsLayout {
    std::uint32_t unit_datum; // +0x00
    std::uint8_t enabled;     // +0x04
};
static_assert(offsetof(ImperviousArgsLayout, unit_datum) == 0x00u);
static_assert(offsetof(ImperviousArgsLayout, enabled) == 0x04u);

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct UnitControlLayout {
    std::byte pad_00[0x134u];
    std::uint32_t control_flags; // +0x134
};
static_assert(offsetof(UnitControlLayout, control_flags) == 0x134u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct workshop_unit_impervious {
    enum class Access : unsigned {
        fn_index_arg,
        fn_def_ptr_read,
        eval_flag_arg,
        thread_index_arg,
        param_count_read,
        unit_datum_arg_read,
        objects_array_ptr,
        objects_data_ptr,
        object_ptr_read,
        enabled_arg_read,
        control_flags_read,
        control_flags_set_write,
        control_flags_clear_write,
    };

    enum class Outcome : unsigned {
        no_args,
        invalid_unit,
        flag_set,
        flag_cleared,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t fn_idx = widen16(memory.load16(fn_index_arg, frame.fn_index_arg_addr()));
        const std::uint32_t fn_def = memory.load32(fn_def_ptr_read, hs_function_table_global + fn_idx * 4u);
        const std::uint32_t eval_flag = memory.load32(eval_flag_arg, frame.eval_flag_arg_addr());
        frame.push_esi();
        const std::uint32_t thread_idx = memory.load32(thread_index_arg, frame.thread_index_arg_addr());
        frame.push_eval_flag_and_types(eval_flag, at(fn_def, offsetof(HsFunctionDefLayout, param_types)));
        const std::uint32_t param_count = widen16(memory.load16(
            param_count_read, at(fn_def, offsetof(HsFunctionDefLayout, param_count))));

        const std::uint32_t args_ptr = frame.call_eval_args(
            at(fn_def, offsetof(HsFunctionDefLayout, param_types)), param_count, thread_idx);
        if (!frame.test_nonzero(args_ptr)) {
            frame.finish_common();
            return Outcome::no_args;
        }

        const std::uint32_t unit_datum = memory.load32(
            unit_datum_arg_read, at(args_ptr, offsetof(ImperviousArgsLayout, unit_datum)));
        if (frame.cmp_invalid_datum(unit_datum)) {
            frame.call_hs_return_common_and_finish(thread_idx);
            return Outcome::invalid_unit;
        }

        const std::uint32_t objects_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t objects_data = memory.load32(
            objects_data_ptr, at(objects_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t slot3 = frame.compute_object_triple(unit_datum);
        const std::uint32_t obj = memory.load32(
            object_ptr_read, objects_data + slot3 * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint8_t enabled = static_cast<std::uint8_t>(memory.load8(
            enabled_arg_read, at(args_ptr, offsetof(ImperviousArgsLayout, enabled))));
        const std::uint32_t flags_val = memory.load32(
            control_flags_read, at(obj, offsetof(UnitControlLayout, control_flags)));
        const std::uint32_t flags_addr = frame.add_control_flags_offset(obj);

        if (frame.test_enabled_byte(enabled)) {
            const std::uint32_t updated = frame.set_impervious_bit(flags_val);
            memory.store32(control_flags_set_write, flags_addr, updated);
            frame.call_hs_return_set_and_finish(thread_idx);
            return Outcome::flag_set;
        }

        const std::uint32_t updated = frame.clear_impervious_bit(flags_val);
        memory.store32(control_flags_clear_write, flags_addr, updated);
        frame.call_hs_return_common_and_finish(thread_idx);
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_workshop_unit_impervious
