#pragma once
// Native TU1.5 HS script builtin evaluator: preload sound group (2B3E10).
// Evaluates tag handle argument via 212010, invokes 18D1D0, and returns via 211DA0.
#include <cstdint>

namespace halo2::native_workshop_script_eval_sound_group {

inline constexpr std::uint32_t kHsBuiltinsTable = 0x480c00u;
inline constexpr std::uint32_t kEvalArgsTarget = 0x212010u;
inline constexpr std::uint32_t kHsReturnTarget = 0x211da0u;

struct workshop_script_eval_sound_group {
    enum class Access : unsigned { op_r, def_r, arg3_r, arg2_r, pcnt_r, ev_hdl_r };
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
        const std::uint32_t hdl = memory.load32(ev_hdl_r, ev);
        port.call_child_and_return(hdl, thread);
        port.epilog();
        return Outcome::evaluated_and_called;
    }
};

} // namespace halo2::native_workshop_script_eval_sound_group
