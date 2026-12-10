#pragma once
// Pure TU1.5 AI globals zeroing and queue slot reset (1D0250).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_reset_ai_globals {

struct AiQueueSlotLayout {
    std::uint32_t head_datum;
    std::uint32_t tail_datum;
    std::uint16_t reserved_08;
    std::uint16_t active_count;
    std::uint8_t pad_0c[0x10];
};
static_assert(offsetof(AiQueueSlotLayout, head_datum) == 0x0u);
static_assert(offsetof(AiQueueSlotLayout, tail_datum) == 0x4u);
static_assert(offsetof(AiQueueSlotLayout, active_count) == 0xau);
static_assert(sizeof(AiQueueSlotLayout) == 0x1cu);

inline constexpr std::uint32_t ai_globals_ptr_addr = 0x5020a8u;
inline constexpr std::uint32_t ai_queue_ptr_addr = 0x5020a4u;
inline constexpr std::uint32_t globals_dwords = 0xddu;
inline constexpr std::uint32_t queue_slots = 2u;

enum class Access : unsigned {
    globals_ptr_read,
    queue_ptr_read,
    slot_head_write,
    slot_tail_write,
    slot_count_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_edi();
        const auto globals = mem.template read<4>(Access::globals_ptr_read, ai_globals_ptr_addr);
        mem.zero_globals(globals);
        const auto queue = mem.template read<4>(Access::queue_ptr_read, ai_queue_ptr_addr);
        auto cur = mem.prepare_queue_loop(queue);
        do {
            mem.template write<4>(Access::slot_head_write, cur - 0xau, 0xffffffffu);
            mem.template write<4>(Access::slot_tail_write, cur - 6u, 0xffffffffu);
            mem.template write<2>(Access::slot_count_write, cur, 0u);
        } while (mem.advance_queue_slot(cur));
        mem.return_done();
    }
};

} // namespace halo2::native_final_startup_reset_ai_globals
