#pragma once
// Native TU1.5 HS script builtin render param setter (2B64B0).
// Evaluates single HS argument via 212010, writes 4-byte field at
// *(0x515EC4)+0x10, and returns void via 211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_eval_set_render_param_10 {

struct RenderParamStateLayout {
    std::uint32_t pad0;
    std::uint32_t param_04;
    std::uint32_t pad1[2];
    std::uint32_t param_10;
    std::uint32_t pad2;
    std::uint8_t param_18;
};
static_assert(offsetof(RenderParamStateLayout, param_04) == 0x4u);
static_assert(offsetof(RenderParamStateLayout, param_10) == 0x10u);
static_assert(offsetof(RenderParamStateLayout, param_18) == 0x18u);

inline constexpr std::uint32_t kHsBuiltinsTable = 0x480c00u;
inline constexpr std::uint32_t kRenderParamPtrGlobal = 0x515ec4u;
inline constexpr std::uint32_t kEvalArgsTarget = 0x212010u;
inline constexpr std::uint32_t kHsReturnTarget = 0x211da0u;

struct workshop_script_eval_set_render_param_10 {
    enum class Access : unsigned {
        op_r, def_r, arg3_r, arg2_r, pcnt_r, ev_val_r, state_ptr_r, param_w,
    };
    enum class Outcome : unsigned { eval_failed, param_written };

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
        const std::uint32_t val = std::uint32_t(memory.load32(ev_val_r, ev));
        const std::uint32_t state = memory.load32(state_ptr_r, kRenderParamPtrGlobal);
        memory.store32(param_w, state + 0x10u, val);
        port.call_return(thread);
        port.epilog();
        return Outcome::param_written;
    }
};

} // namespace halo2::native_workshop_script_eval_set_render_param_10
