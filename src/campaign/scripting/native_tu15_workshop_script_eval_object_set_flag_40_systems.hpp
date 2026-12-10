#pragma once
// Native TU1.5 HS script builtin evaluator: object_set_flag_40 (2ABCA0).
// Evaluates HS arguments via 212010, looks up object datum in *(0x4ECBD0),
// sets or clears bit 0x40 at object+0x10B, and returns via 211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_eval_object_set_flag_40 {

struct HsBuiltinDefLayout {
    std::uint8_t pad0[0xc];
    std::int16_t param_count;
    std::uint16_t param_types[1];
};
static_assert(offsetof(HsBuiltinDefLayout, param_count) == 0xcu);
static_assert(offsetof(HsBuiltinDefLayout, param_types) == 0xeu);

inline constexpr std::uint32_t kHsBuiltinsTable = 0x480c00u;
inline constexpr std::uint32_t kObjectTableGlobal = 0x4ecbd0u;
inline constexpr std::uint32_t kEvalArgsTarget = 0x212010u;
inline constexpr std::uint32_t kHsReturnTarget = 0x211da0u;

struct workshop_script_eval_object_set_flag_40 {
    enum class Access : unsigned {
        op_read, def_ptr_r, arg3_r, arg2_r, param_cnt_r,
        ev_handle_r, obj_tbl_r, obj_data_r, obj_ptr_r, ev_bool_r,
        fl_set_r, fl_set_w, fl_clr_r, fl_clr_w,
    };
    enum class Outcome : unsigned { eval_failed, invalid_obj, flag_set, flag_cleared };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint16_t op = std::uint16_t(memory.load16(op_read, port.esp() + 4u));
        const std::uint32_t def = memory.load32(def_ptr_r, kHsBuiltinsTable + port.sext_op(op) * 4u);
        const std::uint32_t a3 = memory.load32(arg3_r, port.esp() + 0xcu);
        port.save_esi();
        const std::uint32_t thread = memory.load32(arg2_r, port.esp() + 0xcu);
        port.push_eval_prefix(a3, def);
        const std::uint16_t pcnt = std::uint16_t(memory.load16(param_cnt_r, def + 0xcu));
        const std::uint32_t ev = port.call_eval_args(pcnt, thread);
        if (!port.check_nonnull(ev)) {
            port.epilog_common();
            return Outcome::eval_failed;
        }
        const std::uint32_t hdl = memory.load32(ev_handle_r, ev);
        if (!port.check_valid(hdl)) {
            port.call_return_common(thread);
            port.epilog_common();
            return Outcome::invalid_obj;
        }
        const std::uint32_t tbl = memory.load32(obj_tbl_r, kObjectTableGlobal);
        const std::uint32_t data = memory.load32(obj_data_r, tbl + 0x44u);
        const std::uint32_t off = port.compute_slot_off(hdl);
        const std::uint32_t obj = memory.load32(obj_ptr_r, data + off + 8u);
        const std::uint8_t en = std::uint8_t(memory.load8(ev_bool_r, ev + 4u));
        const std::uint32_t base = port.add_10a(obj);
        if (port.check_nonzero8(en)) {
            const std::uint8_t cur = std::uint8_t(memory.load8(fl_set_r, base + 1u));
            memory.store8(fl_set_w, base + 1u, port.or_40(cur));
            port.call_return_set(thread);
            port.epilog_set();
            return Outcome::flag_set;
        }
        const std::uint8_t cur = std::uint8_t(memory.load8(fl_clr_r, base + 1u));
        memory.store8(fl_clr_w, base + 1u, port.and_bf(cur));
        port.call_return_common(thread);
        port.epilog_common();
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_workshop_script_eval_object_set_flag_40
