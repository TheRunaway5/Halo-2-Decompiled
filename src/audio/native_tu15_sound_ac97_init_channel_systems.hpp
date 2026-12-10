#pragma once
// Native TU1.5 AC97 channel initializer (38F104).
// Under lock (383D70/383D92), stores flags (+0xC), callback (+0x10), context
// (+0x14), allocates 0x100-byte contiguous PRD table via 3879CB, translates
// physical address via *(0x41B7BC) (MmGetPhysicalAddress), optionally allocates
// 0x2000-byte ring buffer if flags bit 0 is set, resets DMA via 38EFEA on
// success, and returns S_OK (0) or E_OUTOFMEMORY (0x8007000E).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_init_channel {

struct Ac97InitChannelLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04[2];
    std::uint32_t flags;
    std::uint32_t callback;
    std::uint32_t context;
    std::uint32_t prd_table;
    std::uint32_t prd_phys;
    std::uint32_t ring_buffer;
};
static_assert(offsetof(Ac97InitChannelLayout, flags) == 0xcu);
static_assert(offsetof(Ac97InitChannelLayout, callback) == 0x10u);
static_assert(offsetof(Ac97InitChannelLayout, context) == 0x14u);
static_assert(offsetof(Ac97InitChannelLayout, prd_table) == 0x18u);
static_assert(offsetof(Ac97InitChannelLayout, prd_phys) == 0x1cu);
static_assert(offsetof(Ac97InitChannelLayout, ring_buffer) == 0x20u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kAllocContigTarget = 0x3879cbu;
inline constexpr std::uint32_t kGetPhysImportPtr = 0x41b7bcu;
inline constexpr std::uint32_t kResetDmaTarget = 0x38efeau;

struct sound_ac97_init_channel {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w,
        flags_arg_r, flags_w,
        cb_arg_r, cb_w,
        ctx_arg_r, ctx_w,
        prd_w, phys_fn_r, flags_bit0_r, prd_phys_w, ring_w,
    };
    enum class Outcome : unsigned {
        prd_alloc_failed, init_no_ring_buffer, ring_alloc_failed, init_with_ring_buffer,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint32_t fl = memory.load32(flags_arg_r, bp + 8u);
        port.push_alloc_arg_1();
        memory.store32(flags_w, ch + 0xcu, fl);
        const std::uint32_t cb = memory.load32(cb_arg_r, bp + 0xcu);
        port.push_alloc_arg_4();
        memory.store32(cb_w, ch + 0x10u, cb);
        const std::uint32_t ctx = memory.load32(ctx_arg_r, bp + 0x10u);
        port.push_alloc_prd_args();
        memory.store32(ctx_w, ch + 0x14u, ctx);

        const std::uint32_t prd = port.call_alloc_prd();
        const bool prd_failed = port.compute_hr_prd(prd);
        memory.store32(prd_w, ch + 0x18u, prd);
        if (prd_failed) {
            port.unlock_and_return();
            return Outcome::prd_alloc_failed;
        }

        port.push_prd_for_phys(prd);
        const std::uint32_t phys_fn = memory.load32(phys_fn_r, kGetPhysImportPtr);
        const std::uint32_t phys = port.call_get_phys(phys_fn);
        const std::uint8_t fl_byte = std::uint8_t(memory.load8(flags_bit0_r, bp + 8u));
        const bool want_ring = port.test_ring_flag(fl_byte);
        memory.store32(prd_phys_w, ch + 0x1cu, phys);

        if (want_ring) {
            const std::uint32_t ring = port.call_alloc_ring();
            memory.store32(ring_w, ch + 0x20u, ring);
            port.compute_hr_ring(ring);
        }

        const bool hr_neg = port.test_hr_negative();
        if (!hr_neg) port.call_reset_dma(ch);
        port.unlock_and_return();

        if (!want_ring) return Outcome::init_no_ring_buffer;
        return hr_neg ? Outcome::ring_alloc_failed : Outcome::init_with_ring_buffer;
    }
};

} // namespace halo2::native_sound_ac97_init_channel
