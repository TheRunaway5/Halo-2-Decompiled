#pragma once
// Pure native logic for DirectSound core subsystem initialization (0x003876D1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_initialize_core {

inline constexpr std::uint32_t kAllocObjectTarget = 0x383d5fu;
inline constexpr std::uint32_t kConstructSettingsTarget = 0x386d4au;
inline constexpr std::uint32_t kConstructApuTarget = 0x38871cu;
inline constexpr std::uint32_t kInitApuTarget = 0x389378u;
inline constexpr std::uint32_t kAllocTrackedTarget = 0x387a32u;
inline constexpr std::uint32_t kCreateBufferTarget = 0x387239u;
inline constexpr std::uint32_t kSetBufferDataTarget = 0x386d2au;
inline constexpr std::uint32_t kPlayBufferTarget = 0x3857bfu;
inline constexpr std::uint32_t kDefaultSubmixFormatAddr = 0x38f864u;
inline constexpr std::uint32_t kAllocTagDsob = 0x626f5344u;

struct DirectSoundCoreState {
    std::uint8_t pad0[0x8];
    std::uint32_t core_settings_ptr;
    std::uint32_t apu_core_ptr;
    std::uint8_t pad1[0x8];
    std::uint32_t mix_bin_buffers[4];
    std::uint32_t shared_silent_buf_ptr;
};
static_assert(offsetof(DirectSoundCoreState, core_settings_ptr) == 0x8u);
static_assert(offsetof(DirectSoundCoreState, apu_core_ptr) == 0xcu);
static_assert(offsetof(DirectSoundCoreState, mix_bin_buffers) == 0x18u);
static_assert(offsetof(DirectSoundCoreState, shared_silent_buf_ptr) == 0x28u);

namespace sound_sdk_initialize_core {

enum class Access : unsigned {
    arg_core_r,
    core_settings_w,
    core_settings_pass_r,
    apu_core_w,
    desc_mixbins_ptr_w,
    desc_size_w,
    desc_fmt_w,
    mixbins_count_w,
    mixbins_entries_w,
    silent_buf_w,
    loop_base_init_w,
    loop_base_r,
    pair_bin_w,
    last_bin_r,
    mixbins_count_dec_r,
    mixbins_count_dec_w,
    silent_buf_r,
    created_buf1_r,
    created_buf2_r,
    loop_base_inc_r,
    loop_base_inc_w,
};

enum class Outcome : unsigned {
    oom_settings,
    oom_apu,
    apu_init_failed,
    oom_silent_buf,
    mixbin_loop_finished,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_and_alloc_settings();
    const std::uint32_t settings_ptr = control.construct_settings_if_allocated();
    control.push_ebx_esi();
    const std::uint32_t core = memory.load32(Access::arg_core_r, ebp + 8u);
    memory.store32(Access::core_settings_w, core + std::uint32_t(offsetof(DirectSoundCoreState, core_settings_ptr)), settings_ptr);
    if (control.settings_oom(settings_ptr)) {
        control.finish();
        return Outcome::oom_settings;
    }

    const std::uint32_t apu_raw = control.alloc_apu();
    std::uint32_t apu_ptr = 0u;
    if (control.test_allocated(apu_raw)) {
        const std::uint32_t sptr = memory.load32(Access::core_settings_pass_r, core + std::uint32_t(offsetof(DirectSoundCoreState, core_settings_ptr)));
        apu_ptr = control.construct_apu(apu_raw, sptr);
    } else {
        control.zero_ecx();
    }
    const bool apu_oom = control.apu_to_hresult(apu_ptr);
    memory.store32(Access::apu_core_w, core + std::uint32_t(offsetof(DirectSoundCoreState, apu_core_ptr)), apu_ptr);
    if (apu_oom) {
        control.finish();
        return Outcome::oom_apu;
    }

    if (control.init_apu_failed()) {
        control.finish();
        return Outcome::apu_init_failed;
    }

    control.zero_local_descriptors(ebp);
    control.push_silent_zero_flag();
    const std::uint32_t mb_desc_addr = control.set_eax(ebp - 8u);
    memory.store32(Access::desc_mixbins_ptr_w, ebp - 0x10u, mb_desc_addr);
    control.push_silent_size();
    const std::uint32_t mb_entries_addr = control.set_eax(ebp - 0x60u);
    control.push_silent_tag();
    memory.store32(Access::desc_size_w, ebp - 0x20u, 0x18u);
    memory.store32(Access::desc_fmt_w, ebp - 0x14u, kDefaultSubmixFormatAddr);
    memory.store32(Access::mixbins_count_w, ebp - 8u, 8u);
    memory.store32(Access::mixbins_entries_w, ebp - 4u, mb_entries_addr);
    const std::uint32_t silent = control.call_alloc_silent();
    memory.store32(Access::silent_buf_w, core + std::uint32_t(offsetof(DirectSoundCoreState, shared_silent_buf_ptr)), silent);
    if (control.silent_oom(silent)) {
        control.finish();
        return Outcome::oom_silent_buf;
    }

    control.zero_edi();
    memory.store32(Access::loop_base_init_w, ebp + 8u, 0u);
    std::uint32_t slot_ptr = control.init_buf_slot_ptr(core);
    for (;;) {
        const std::uint32_t base_bin = memory.load32(Access::loop_base_r, ebp + 8u);
        if (!control.below_32(base_bin)) break;
        control.zero_eax();
        std::uint32_t idx = 0u;
        for (;;) {
            const std::uint32_t bin_id = control.compute_bin_id(base_bin, idx);
            memory.store32(Access::pair_bin_w, ebp - 0x60u + idx * 8u, bin_id);
            if (!control.step_bin_idx(idx)) break;
        }
        const std::uint32_t last_bin = memory.load32(Access::last_bin_r, ebp - 0x28u);
        if (control.equals_31(last_bin)) {
            const std::uint32_t cnt = memory.load32(Access::mixbins_count_dec_r, ebp - 8u);
            memory.store32(Access::mixbins_count_dec_w, ebp - 8u, control.dec32(cnt));
        }
        if (control.create_buffer_ok(ebp - 0x20u, slot_ptr, core)) {
            const std::uint32_t sbuf = memory.load32(Access::silent_buf_r, core + std::uint32_t(offsetof(DirectSoundCoreState, shared_silent_buf_ptr)));
            const std::uint32_t b1 = memory.load32(Access::created_buf1_r, slot_ptr);
            if (control.set_buffer_data_ok(sbuf, b1)) {
                const std::uint32_t b2 = memory.load32(Access::created_buf2_r, slot_ptr);
                control.play_buffer(b2);
            }
        }
        const std::uint32_t cur_base = memory.load32(Access::loop_base_inc_r, ebp + 8u);
        memory.store32(Access::loop_base_inc_w, ebp + 8u, control.add8(cur_base));
        if (!control.advance_slot_and_check_hr(slot_ptr)) break;
    }
    control.finish();
    return Outcome::mixbin_loop_finished;
}

} // namespace sound_sdk_initialize_core
} // namespace halo2::native_sound_sdk_initialize_core
