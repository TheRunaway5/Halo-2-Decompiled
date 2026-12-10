#pragma once
// Pure native logic for CTF tracked objective objects teardown (0x00160F10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_clear_tracked_objects {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kUnregisterTrackedTarget = 0x160b70u;
inline constexpr std::uint32_t kDeleteObjectTarget = 0xba570u;

struct TrackedSnapshotBuffer {
    std::uint32_t datums[8];
};
static_assert(offsetof(TrackedSnapshotBuffer, datums) == 0x0u);
static_assert(sizeof(TrackedSnapshotBuffer) == 0x20u);

namespace ctf_activation_clear_tracked_objects {

enum class Access : unsigned {
    globals_r,
    count_r,
    entry_datum_r,
    snapshot_w,
    snapshot_r,
};

enum class Outcome : unsigned {
    empty_tracked,
    cleared_tracked,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    std::uint32_t count = memory.load32(Access::count_r, eg + 0xc18u);
    std::uint32_t snap_count = 0u;
    if (control.alloc_frame_and_test(count)) {
        std::uint32_t cursor = control.add_eax_c1c(eg);
        do {
            const std::uint32_t d = memory.load32(Access::entry_datum_r, cursor);
            memory.store32(Access::snapshot_w, control.esp() + 8u + snap_count * 4u, d);
            snap_count = control.inc_esi(snap_count);
            cursor = control.add_eax_10(cursor);
            count = control.dec_ecx(count);
        } while (!control.is_zero());
    }
    if (!control.begin_delete_loop(snap_count)) {
        control.finish_no_ebx();
        return Outcome::empty_tracked;
    }
    std::uint32_t idx = 0u;
    do {
        const std::uint32_t d = memory.load32(Access::snapshot_r, control.esp() + 0xcu + idx * 4u);
        control.call_unregister_and_delete(d);
        idx = control.inc_edi(idx);
    } while (control.lt_snap(idx, snap_count));
    control.finish_pop_ebx();
    return Outcome::cleared_tracked;
}

} // namespace ctf_activation_clear_tracked_objects
} // namespace halo2::native_ctf_activation_clear_tracked_objects
