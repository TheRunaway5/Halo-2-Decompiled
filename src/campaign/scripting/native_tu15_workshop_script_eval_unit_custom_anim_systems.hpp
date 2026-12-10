#pragma once
// Native TU1.5 HS script builtin evaluator: unit custom animation (2ACCF0).
// Evaluates 3 HS args via 212010, dispatches animation start 10F710, and
// returns void via 211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_eval_unit_custom_anim {

inline constexpr std::uint32_t kHsBuiltinsTable = 0x480c00u;
inline constexpr std::uint32_t kEvalArgsTarget = 0x212010u;
inline constexpr std::uint32_t kCustomAnimTarget = 0x10f710u;
inline constexpr std::uint32_t kHsReturnTarget = 0x211da0u;

struct workshop_script_eval_unit_custom_anim {
    enum class Access : unsigned {
        op_r, def_r, arg3_r, arg2_r, pcnt_r, ev_a2_r, ev_a0_r, ev_a1_r,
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
        const std::uint32_t arg_ecx = memory.load32(ev_a2_r, ev + 8u);
        const std::uint32_t arg_edx = memory.load32(ev_a0_r, ev + 0u);
        const std::uint32_t arg_eax = memory.load32(ev_a1_r, ev + 4u);
        port.call_anim_and_return(arg_ecx, arg_edx, arg_eax, thread);
        port.epilog();
        return Outcome::evaluated_and_called;
    }
};

} // namespace halo2::native_workshop_script_eval_unit_custom_anim
