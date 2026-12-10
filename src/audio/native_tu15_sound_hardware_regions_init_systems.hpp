#pragma once
// Native TU1.5 sound APU hardware memory regions initialization (38E996).
// Populates 16 contiguous APU region (size, alignment) descriptors on the stack
// (summing voice table sizes at 0x390B70..0x390B77 and querying APU scratch via
// run_38f53e), acquires or constructs the global allocator singleton at 0x3911EC
// (via 0x38524F or 0x387A32 + run_38a57d), then allocates all 16 regions via
// 0x38E71C into 0x391360..0x39145F and registers slack space via run_38a603.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_hardware_regions_init {

inline constexpr std::uint32_t voice_size_table_global = 0x390b70u;
inline constexpr std::uint32_t allocator_singleton_global = 0x3911ecu;
inline constexpr std::uint32_t region_table_base = 0x391360u;
inline constexpr std::uint32_t region_size_table_base = 0x391368u;
inline constexpr std::uint32_t region_slack_flag_base = 0x39136cu;

inline constexpr std::uint32_t scratch_size_target = 0x38f53eu;
inline constexpr std::uint32_t allocator_addref_target = 0x38524fu;
inline constexpr std::uint32_t pool_alloc_target = 0x387a32u;
inline constexpr std::uint32_t allocator_init_target = 0x38a57du;
inline constexpr std::uint32_t region_alloc_target = 0x38e71cu;
inline constexpr std::uint32_t allocator_add_block_target = 0x38a603u;

inline constexpr std::uint32_t allocator_pool_tag = 0x626f5344u; // 'DSob'
inline constexpr std::uint32_t allocator_object_bytes = 0x1cu;
inline constexpr std::uint32_t e_outofmemory = 0x8007000eu;
inline constexpr std::uint32_t e_outofmemory_mask = 0x7ff8fff2u;
inline constexpr std::uint32_t region_count = 16u;
inline constexpr std::uint32_t region_stride = 0x10u;
inline constexpr std::uint32_t region_table_bytes = region_count * region_stride; // 0x100
inline constexpr std::uint32_t page_align_bias = 0xfffu;
inline constexpr std::uint32_t page_shift = 0xcu;
inline constexpr std::uint32_t extra_scratch_pages = 4u;

struct HardwareStorageObjLayout {
    std::byte pad_00[0x08u];
    std::uint32_t allocator_ptr; // +0x08
};
static_assert(offsetof(HardwareStorageObjLayout, allocator_ptr) == 0x08u);

struct RegionEntryLayout {
    std::uint32_t virtual_addr; // +0x00
    std::uint32_t physical_addr;// +0x04
    std::uint32_t byte_size;    // +0x08
    std::uint32_t slack_failed; // +0x0C
};
static_assert(offsetof(RegionEntryLayout, byte_size) == 0x08u);
static_assert(offsetof(RegionEntryLayout, slack_failed) == 0x0cu);
static_assert(sizeof(RegionEntryLayout) == region_stride);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_hardware_regions_init {
    enum class Access : unsigned {
        local_this_write,
        local_hr_init_write,
        desc_write_0,
        desc_write_1,
        voice_table_read,
        desc_write_2,
        desc_write_rest,
        scratch_size_write,
        scratch_pt_write,
        singleton_read,
        scratch_align_a_write,
        scratch_align_b_write,
        obj_alloc_reuse_write,
        obj_alloc_new_write,
        local_hr_oom_write,
        local_hr_loop_read,
        desc_size_read,
        desc_align_read,
        region_size_store,
        local_hr_alloc_write,
        region_size_reload,
        local_this_reload,
        region_base_read,
        obj_alloc_read,
        region_slack_write,
        local_hr_return_read,
    };

    enum class Outcome : unsigned {
        reused_allocator_succeeded,
        created_allocator_succeeded,
        allocator_oom_failed,
        region_alloc_failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t obj_ptr) {
        using enum Access;

        frame.prologue(obj_ptr);
        memory.store32(local_this_write, frame.ebp_off(0x70u), obj_ptr);
        memory.store32(local_hr_init_write, frame.ebp_off(0x74u), 0u);
        memory.store32(desc_write_0, frame.ebp_off(0xfffffff0u), 0x2000u);
        memory.store32(desc_write_1, frame.ebp_off(0xfffffff4u), 0x1000u);

        std::uint32_t voice_sum = frame.zero_voice_sum();
        for (std::uint32_t off = 0u;;) {
            const std::uint32_t v = memory.load32(voice_table_read, voice_size_table_global + off);
            voice_sum = frame.accum_voice_sum(voice_sum, v);
            if (!frame.advance_voice_off(off)) {
                break;
            }
        }
        memory.store32(desc_write_2, frame.ebp_off(0xfffffff8u), voice_sum);

        const std::uint32_t voice_pt_bytes = frame.compute_voice_pt_bytes(voice_sum);
        memory.store32(desc_write_rest, frame.ebp_off(0x08u), 0x8000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x0cu), 0x8000u);
        frame.set_esi_4000();
        const std::uint32_t pt_shifted = frame.shift_voice_pt(voice_pt_bytes);
        memory.store32(desc_write_rest, frame.ebp_off(0xfffffffcu), 0x1000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x00u), extra_scratch_pages);
        memory.store32(desc_write_rest, frame.ebp_off(0x04u), 0x1000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x10u), 0x4020u);
        memory.store32(desc_write_rest, frame.ebp_off(0x14u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x18u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x1cu), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x20u), 0x10000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x24u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x28u), 0x2000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x2cu), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x30u), 0x2000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x34u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x38u), 0x10u);
        memory.store32(desc_write_rest, frame.ebp_off(0x3cu), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x40u), pt_shifted);
        memory.store32(desc_write_rest, frame.ebp_off(0x44u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x48u), 0x1000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x4cu), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x50u), 0xc000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x54u), 0x4000u);
        memory.store32(desc_write_rest, frame.ebp_off(0x58u), 0x1060u);
        memory.store32(desc_write_rest, frame.ebp_off(0x5cu), 0x4000u);

        const std::uint32_t raw_scratch = frame.call_scratch_size();
        const std::uint32_t aligned_scratch = frame.compute_scratch_bytes(raw_scratch);
        memory.store32(scratch_size_write, frame.ebp_off(0x60u), aligned_scratch);
        const std::uint32_t scratch_pt = frame.compute_scratch_pt(aligned_scratch);
        memory.store32(scratch_pt_write, frame.ebp_off(0x68u), scratch_pt);

        const std::uint32_t singleton = memory.load32(singleton_read, allocator_singleton_global);
        const bool has_singleton = frame.test_singleton(singleton);
        memory.store32(scratch_align_a_write, frame.ebp_off(0x64u), 0x4000u);
        memory.store32(scratch_align_b_write, frame.ebp_off(0x6cu), 0x4000u);

        bool reused_alloc = false;
        bool alloc_oom = false;
        if (has_singleton) {
            const std::uint32_t ref_ptr = frame.call_addref_singleton(singleton);
            memory.store32(
                obj_alloc_reuse_write, at(obj_ptr, offsetof(HardwareStorageObjLayout, allocator_ptr)), ref_ptr);
            reused_alloc = true;
        } else {
            const std::uint32_t mem = frame.call_pool_alloc();
            std::uint32_t constructed = 0u;
            if (frame.test_nonnull(mem)) {
                constructed = frame.call_init_allocator(mem);
            } else {
                constructed = frame.zero_eax();
            }
            memory.store32(
                obj_alloc_new_write, at(obj_ptr, offsetof(HardwareStorageObjLayout, allocator_ptr)), constructed);
            const std::uint32_t hr = frame.compute_alloc_hr(constructed);
            memory.store32(local_hr_oom_write, frame.ebp_off(0x74u), hr);
            alloc_oom = (constructed == 0u);
        }

        std::uint32_t desc_cursor = frame.begin_region_loop();
        std::uint32_t reg_off = 0u;
        bool region_failed = false;

        for (;;) {
            const std::uint32_t cur_hr = memory.load32(local_hr_loop_read, frame.ebp_off(0x74u));
            if (frame.hr_is_failed(cur_hr)) {
                break;
            }
            const std::uint32_t req_size = memory.load32(desc_size_read, desc_cursor + 0xfffffffcu);
            frame.push_alloc_flags();
            const std::uint32_t req_align = memory.load32(desc_align_read, desc_cursor);
            const std::uint32_t entry_ptr = frame.prepare_region_alloc(req_align, reg_off);
            memory.store32(region_size_store, region_size_table_base + reg_off, req_size);
            const std::uint32_t alloc_hr = frame.call_region_alloc();
            const bool ok = frame.test_alloc_hr(alloc_hr);
            memory.store32(local_hr_alloc_write, frame.ebp_off(0x74u), alloc_hr);
            if (ok) {
                const std::uint32_t stored_sz = memory.load32(region_size_reload, region_size_table_base + reg_off);
                frame.push_block_sizes(stored_sz);
                const std::uint32_t saved_this = memory.load32(local_this_reload, frame.ebp_off(0x70u));
                const std::uint32_t base_va = memory.load32(region_base_read, entry_ptr);
                frame.push_region_base(base_va);
                const std::uint32_t alloc_obj = memory.load32(
                    obj_alloc_read, at(saved_this, offsetof(HardwareStorageObjLayout, allocator_ptr)));
                const std::uint32_t added = frame.call_add_block(alloc_obj);
                const std::uint32_t slack_fail = frame.negate_bool_to_flag(added);
                memory.store32(region_slack_write, region_slack_flag_base + reg_off, slack_fail);
            } else {
                region_failed = true;
            }
            if (!frame.advance_region_loop(reg_off, desc_cursor)) {
                break;
            }
        }

        (void)memory.load32(local_hr_return_read, frame.ebp_off(0x74u));
        frame.finish();

        if (alloc_oom) return Outcome::allocator_oom_failed;
        if (region_failed) return Outcome::region_alloc_failed;
        return reused_alloc ? Outcome::reused_allocator_succeeded : Outcome::created_allocator_succeeded;
    }
};

} // namespace halo2::native_sound_hardware_regions_init
