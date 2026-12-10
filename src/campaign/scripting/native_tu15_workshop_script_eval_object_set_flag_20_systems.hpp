#pragma once
// Native TU1.5 HS script builtin evaluator (2ABEA0 -> BE130).
// Evaluates (handle, bool) HS arguments via 212010, invokes BE130,
// and returns void via 211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_eval_object_set_flag_20 {

struct HsBuiltinDefLayout {
    std::uint8_t pad0[0xc];
    std::int16_t param_count;
    std::uint16_t param_types[1];
};
static_assert(offsetof(HsBuiltinDefLayout, param_count) == 0xcu);
static_assert(offsetof(HsBuiltinDefLayout, param_types) == 0xeu);

inline constexpr std::uint32_t kHsBuiltinsTable = 0x480c00u;
inline constexpr std::uint32_t kEvalArgsTarget = 0x212010u;
inline constexpr std::uint32_t kHsReturnTarget = 0x211da0u;

struct workshop_script_eval_object_set_flag_20 {
    enum class Access : unsigned {
        op_r, def_r, arg3_r, arg2_r, pcnt_r, ev_bool_r, ev_hdl_r,
    };
    enum class Outcome : unsigned { eval_failed, evaluated_and_called };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint16_t op = std::uint16_t(memory.load16(op_r, port.esp() + 4u));
        const std::uint32_t def = memory.load32(def_r, kHsBuiltinsTable + port.sext_op(op) * 4u);
        const std::uint32_t a3 = memory.load32(arg3_r, port.esp() + 0xcu);
        port.save_esi();
        const std::uint32_t thread = memory.load32(arg2_r, port.esp() + 0xcu);
        port.push_eval_prefix(a3, def);
        const std::uint16_t pcnt = std::uint16_t(memory.load16(pcnt_r, def + 0xcu));
        const std::uint32_t ev = port.call_eval_args(pcnt, thread);
        if (!port.check_nonnull(ev)) {
            port.epilog();
            return Outcome::eval_failed;
        }
        port.zero_ecx();
        const std::uint8_t flag_b = std::uint8_t(memory.load8(ev_bool_r, ev + 4u));
        const std::uint32_t hdl = memory.load32(ev_hdl_r, ev);
        port.call_child_and_return(flag_b, hdl, thread);
        port.epilog();
        return Outcome::evaluated_and_called;
    }
};

} // namespace halo2::native_workshop_script_eval_object_set_flag_20
