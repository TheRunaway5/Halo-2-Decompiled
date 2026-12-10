#pragma once
// Native TU1.5 render object visibility state initializer (157E10).
// Zeroes 0x143 dwords at 0x4F5508, allocates 4-byte state (-> 0x4F5504, byte[0]=0)
// and 0x78-byte state (-> 0x51DF6C) from the scratch heap via 166A80.
#include <cstdint>

namespace halo2::native_render_object_init_visibility_state {

inline constexpr std::uint32_t kZeroTableDest = 0x4f5508u;
inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kFlagPtrGlobal = 0x4f5504u;
inline constexpr std::uint32_t kStatePtrGlobal = 0x51df6cu;

struct render_object_init_visibility_state {
    enum class Access : unsigned {
        zero_table_write,
        heap_off1_read, heap_base1_read, heap_off1_write, alloc1_size_write,
        flag_byte_clear_write,
        heap_off2_read, heap_base2_read, flag_ptr_write, heap_off2_write, alloc2_size_write,
        state_ptr_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t dst = port.prolog_and_begin_zero();
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x143u; ++i) {
            memory.store32(zero_table_write, dst, 0u);
            port.step_stosd(dst, step4);
        }
        const std::uint32_t off1 = memory.load32(heap_off1_read, kHeapOffsetGlobal);
        const std::uint32_t base1 = memory.load32(heap_base1_read, kHeapBaseGlobal);
        const std::uint32_t ptr1 = port.bump_heap1(off1, base1);
        memory.store32(heap_off1_write, kHeapOffsetGlobal, off1 + 4u);
        port.prepare_reg1();
        memory.store32(alloc1_size_write, port.esp() + 0xcu, 4u);
        port.call_register(0x157e48u, 0x157e4du);
        memory.store8(flag_byte_clear_write, ptr1, 0u);

        const std::uint32_t off2 = memory.load32(heap_off2_read, kHeapOffsetGlobal);
        const std::uint32_t base2 = memory.load32(heap_base2_read, kHeapBaseGlobal);
        memory.store32(flag_ptr_write, kFlagPtrGlobal, ptr1);
        const std::uint32_t ptr2 = port.bump_heap2(off2, base2);
        memory.store32(heap_off2_write, kHeapOffsetGlobal, off2 + 0x78u);
        port.prepare_reg2();
        memory.store32(alloc2_size_write, port.esp() + 0xcu, 0x78u);
        port.call_register(0x157e7du, 0x157e82u);
        port.restore_edi();
        memory.store32(state_ptr_write, kStatePtrGlobal, ptr2);
        port.epilog();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_visibility_state
