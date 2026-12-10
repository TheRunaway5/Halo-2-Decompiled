#pragma once
// Native TU1.5 renderer target storage initializer (1D750).
// Allocates and configures all 18 built-in Halo 2 Xbox render target slots
// (primary 640x480 backbuffer + aliased sub-targets, 512x512 reflection/bloom
// pool + sub-targets, and 64x64 auxiliary target) via run_1daf0 and run_1df00.
// Returns AL = 1 on complete success, or 0 on any failed step (RET 0).
#include <cstdint>

namespace halo2::native_renderer_target_storage_init {

inline constexpr std::uint32_t primary_pool_base_global = 0x4c1498u;
inline constexpr std::uint32_t primary_pool_cursor_global = 0x4c149cu;
inline constexpr std::uint32_t aux_pool_base_global = 0x4c1958u;
inline constexpr std::uint32_t aux_pool_cursor_global = 0x4c195cu;

inline constexpr std::uint32_t backing_alloc_target = 0x1daf0u;
inline constexpr std::uint32_t slot_configure_target = 0x1df00u;

struct renderer_target_storage_init {
    enum class Access : unsigned {
        cursor_read,
        base_read,
        cursor_write,
        barrier_cursor_zero_write,
    };

    enum class Outcome : unsigned {
        all_targets_initialized,
        failed_in_phase1,
        failed_in_phase2,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ebx();

        bool phase1_ok = false;
        do {
            // 1. Primary 640x480 slot 1
            if (!frame.call_alloc(0x1d751u, 0x1d761u, 0u, 1u, 0x280u, 1u, 0x1e0u)) break;

            // 2. Slot 5: primary pool + cursor, advance cursor += 0x4B000 (add)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d76eu, primary_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d773u, primary_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_add_push(0x1d77bu, base, cur, 0x4b000u, 0xf0u, 0x140u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1d791u, primary_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d796u, 0x1d79du, 5u)) break;
            }
            // 3. Slot 6: primary pool + cursor, advance cursor += 0x4B000 (lea)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d7aau, primary_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d7afu, primary_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_lea_push(0x1d7b8u, base, cur, 0x4b000u, 0xf0u, 0x140u, 1u, false);
                memory.store32(cursor_write, frame.pc_at(0x1d7ceu, primary_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d7d3u, 0x1d7dau, 6u)) break;
            }
            // 4. Aux 512x512 slot 9 (leaves EBX = 0x200)
            if (!frame.call_alloc(0x1d7e7u, 0x1d7f7u, 1u, 1u, 0x200u, 9u, 0x200u)) break;

            // 5. Slot 0xA: aux pool + cursor, advance += 0x10000 (add)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d804u, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d809u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_add_push(0x1d811u, base, cur, 0x10000u, 0x80u, 0x80u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1d827u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d82cu, 0x1d833u, 0xau)) break;
            }
            // 6. Slot 0xB: aux pool + cursor, advance += 0x10000 (lea)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d840u, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d845u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_lea_push(0x1d84eu, base, cur, 0x10000u, 0x80u, 0x80u, 1u, false);
                memory.store32(cursor_write, frame.pc_at(0x1d864u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d869u, 0x1d870u, 0xbu)) break;
            }
            // 7. Slot 0xC: aux pool + cursor, advance += 0x10000 (add)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d87du, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d882u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_add_push(0x1d88au, base, cur, 0x10000u, 0x80u, 0x80u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1d8a0u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d8a5u, 0x1d8acu, 0xcu)) break;
            }
            // 8. Slot 7: aux base reset, cursor = 0x16800 (edx base)
            {
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d8b9u, aux_pool_base_global));
                frame.base_reset_push(0x1d8bfu, base, 1u, 1u, 0x78u, 0xa0u, 7u, 2u);
                memory.store32(cursor_write, frame.pc_at(0x1d8d4u, aux_pool_cursor_global), 0x16800u);
                if (!frame.call_config_only(0x1d8deu)) break;
            }
            // 9. Slot 8: aux pool + cursor, advance += 0x16800 (add)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d8ebu, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d8f0u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_add_push(0x1d8f8u, base, cur, 0x16800u, 0x78u, 0xa0u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1d90bu, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d910u, 0x1d917u, 8u)) break;
            }
            // 10. Slot 0x13: aux pool + cursor, advance += 0x4B000 (lea)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d924u, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d929u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_lea_push(0x1d932u, base, cur, 0x4b000u, 0xf0u, 0x140u, 1u, false);
                memory.store32(cursor_write, frame.pc_at(0x1d948u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d94du, 0x1d954u, 0x13u)) break;
            }
            // 11. Slot 0xD: aux base direct (3 mips, 256x256, linear=0)
            {
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d961u, aux_pool_base_global));
                frame.base_reset_push(0x1d966u, base, 3u, 0u, 0x100u, 0x100u, 0xdu, 0u);
                if (!frame.call_config_only(0x1d97eu)) break;
            }
            // 12. Slot 0x15: aux base reset (512x256, linear=0), cursor = 0x80000 (ecx base)
            {
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d987u, aux_pool_base_global));
                frame.base_reset_push(0x1d98du, base, 1u, 0u, 0x100u, 0x200u, 0x15u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1d9a1u, aux_pool_cursor_global), 0x80000u);
                if (!frame.call_config_only(0x1d9abu)) break;
            }
            // 13. Slot 0x16: aux pool + cursor, advance += 0x80000 (lea, linear=0, width=ebx=0x200)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1d9b4u, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1d9b9u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_lea_push(0x1d9c2u, base, cur, 0x80000u, 0x100u, 0x200u, 0u, true);
                memory.store32(cursor_write, frame.pc_at(0x1d9d4u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1d9d9u, 0x1d9e0u, 0x16u)) break;
            }
            phase1_ok = true;
        } while (false);

        const bool ok_after_barrier = frame.barrier_set_al_and_test(phase1_ok);
        memory.store32(barrier_cursor_zero_write, aux_pool_cursor_global, 0u);
        if (!ok_after_barrier) {
            frame.finish_fail();
            return Outcome::failed_in_phase1;
        }

        // Phase 2 (5 steps)
        do {
            // 14. Slot 0x19: aux base reset, cursor = 0x4B000 (eax base)
            {
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1da01u, aux_pool_base_global));
                frame.base_reset_push(0x1da06u, base, 1u, 1u, 0xf0u, 0x140u, 0x19u, 0u);
                memory.store32(cursor_write, frame.pc_at(0x1da1eu, aux_pool_cursor_global), 0x4b000u);
                if (!frame.call_config_only(0x1da28u)) break;
            }
            // 15. Slot 0x1A: aux pool + cursor, advance += 0x4B000 (add)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1da35u, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1da3au, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_add_push(0x1da42u, base, cur, 0x4b000u, 0xf0u, 0x140u, 1u);
                memory.store32(cursor_write, frame.pc_at(0x1da58u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1da5du, 0x1da64u, 0x1au)) break;
            }
            // 16. Slot 0x1B: aux pool + cursor, advance += 0x4B000 (lea)
            {
                const std::uint32_t cur = memory.load32(cursor_read, frame.pc_at(0x1da6du, aux_pool_cursor_global));
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1da72u, aux_pool_base_global));
                const std::uint32_t next_cur = frame.sub_alloc_lea_push(0x1da7bu, base, cur, 0x4b000u, 0xf0u, 0x140u, 1u, false);
                memory.store32(cursor_write, frame.pc_at(0x1da91u, aux_pool_cursor_global), next_cur);
                if (!frame.call_config_finish(0x1da96u, 0x1da9du, 0x1bu)) break;
            }
            // 17. Slot 0x17: primary base direct (320x240, linear=1)
            {
                const std::uint32_t base = memory.load32(base_read, frame.pc_at(0x1daa6u, primary_pool_base_global));
                frame.base_reset_push(0x1daabu, base, 1u, 1u, 0xf0u, 0x140u, 0x17u, 0u);
                if (!frame.call_config_only(0x1dac3u)) break;
            }
            // 18. Slot 0xF: alloc 64x64
            if (!frame.call_alloc(0x1daccu, 0x1dad9u, 0u, 0u, 0x40u, 0xfu, 0x40u)) break;

            frame.finish_ok();
            return Outcome::all_targets_initialized;
        } while (false);

        frame.finish_fail();
        return Outcome::failed_in_phase2;
    }
};

} // namespace halo2::native_renderer_target_storage_init
