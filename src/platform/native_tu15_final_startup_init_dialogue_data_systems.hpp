#pragma once
// Pure TU1.5 AI dialogue datum table and 5-channel slot buffer init (297640).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_dialogue_data {

struct DialogueChannelSlotLayout {
    std::uint32_t active_datum;
    std::uint8_t pad_04[0x48];
    std::uint16_t channel_flags;
    std::uint16_t pad_4e;
};
static_assert(offsetof(DialogueChannelSlotLayout, active_datum) == 0x0u);
static_assert(offsetof(DialogueChannelSlotLayout, channel_flags) == 0x4cu);
static_assert(sizeof(DialogueChannelSlotLayout) == 0x50u);

inline constexpr std::uint32_t ai_alloc_ptr_addr = 0x51df2cu;
inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t dialogue_table_ptr_addr = 0x510fa8u;
inline constexpr std::uint32_t dialogue_channels_ptr_addr = 0x510fa4u;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;
inline constexpr std::uint32_t channel_count = 5u;

enum class Access : unsigned {
    alloc_ptr_read, vtable_ptr_read, alloc_fn_read, flags_read, flags_write,
    cursor_read, base_read, table_ptr_write, cursor_write, local_size_write,
    channels_ptr_write, chan_flags_write, chan_datum_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto alloc = mem.template read<4>(Access::alloc_ptr_read, ai_alloc_ptr_addr);
        const auto vtbl = mem.template read<4>(Access::vtable_ptr_read, alloc);
        mem.push_esi_edi_size(alloc);
        const auto fn = mem.template read<4>(Access::alloc_fn_read, vtbl);
        const auto tbl = mem.call_alloc(fn);
        if (tbl != 0u) {
            mem.mark_allocated();
            mem.init_datum();
            const auto fl = mem.template read<1>(Access::flags_read, tbl + 0x2au);
            mem.template write<1>(Access::flags_write, tbl + 0x2au, mem.or_flag4(fl));
            mem.pop_ebx();
        } else {
            mem.mark_null_alloc();
        }
        const auto cur = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
        const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
        mem.template write<4>(Access::table_ptr_write, dialogue_table_ptr_addr, tbl);
        const auto blk = mem.bump_channels(cur, base);
        mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check_heap();
        mem.template write<4>(Access::local_size_write, mem.esp_off(0xcu), 0x190u);
        mem.call_check_heap();
        mem.pop_edi();
        mem.template write<4>(Access::channels_ptr_write, dialogue_channels_ptr_addr, blk);
        auto slot = mem.prepare_channel_loop(blk);
        do {
            mem.template write<2>(Access::chan_flags_write, slot + 0x4cu, 0u);
            mem.template write<4>(Access::chan_datum_write, slot, 0xffffffffu);
        } while (mem.advance_channel_slot(slot));
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_dialogue_data
