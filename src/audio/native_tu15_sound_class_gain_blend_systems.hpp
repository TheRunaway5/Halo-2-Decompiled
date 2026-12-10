#pragma once
// Native TU1.5 sound class gain blend (127CF0).
// Queries secondary (21F7F0) and primary (21F780) class dB gains for a sound
// definition (ESI), converts both to linear amplitude (220000), linearly
// interpolates by blend_t on the x87 FPU, converts back to dB (220200), and
// sums the class ducking gain (129B20) and caller gain offset.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_class_gain_blend {

struct SoundDefLayout {
    std::uint8_t pad_00[0x02];
    std::int8_t sound_class;
};
static_assert(offsetof(SoundDefLayout, sound_class) == 0x02u);

inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct sound_class_gain_blend {
    enum class Access : unsigned {
        lin_primary_write,
        lin_primary_sub_read,
        blend_t_mul_read,
        lin_primary_add_read,
        blended_lin_write,
        blended_lin_xmm_read,
        sound_class_read,
        blended_db_write,
        blended_db_xmm_read,
        ducking_db_write,
        gain_offset_read,
        ducking_db_xmm_read,
        gain_offset_rewrite,
        gain_offset_add_read,
        final_db_write,
        final_db_ret_read,
    };

    enum class Outcome : unsigned {
        blended_gain,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t sound_def = frame.prologue_push_and_get_esi();
        const std::uint32_t sec_db = frame.call_secondary_gain(sound_def);
        const std::uint32_t pri_db = frame.call_primary_gain(sound_def, sec_db);

        frame.call_db_to_linear_primary(pri_db);
        const std::uint32_t lin_pri = frame.x87_spill_pop();
        memory.store32(lin_primary_write, frame.esp_off(4u), lin_pri);

        frame.call_db_to_linear_secondary(sec_db);
        const std::uint32_t lp_sub = memory.load32(lin_primary_sub_read, frame.esp_off(4u));
        frame.x87_sub_float(lp_sub);
        const std::uint32_t blend_t = memory.load32(blend_t_mul_read, frame.esp_off(0x10u));
        frame.x87_mul_float(blend_t);
        const std::uint32_t lp_add = memory.load32(lin_primary_add_read, frame.esp_off(4u));
        const std::uint32_t blended_lin = frame.x87_add_spill_pop(lp_add);
        memory.store32(blended_lin_write, frame.esp_off(0x10u), blended_lin);

        (void)memory.load32(blended_lin_xmm_read, frame.esp_off(0x10u));
        const std::uint32_t blended_db = frame.call_linear_to_db();

        (void)memory.load8(sound_class_read, sound_def + offsetof(SoundDefLayout, sound_class));
        memory.store32(blended_db_write, frame.esp_off(4u), blended_db);
        const std::uint32_t ducking_db = frame.call_ducking_gain();

        (void)memory.load32(blended_db_xmm_read, frame.esp_off(4u));
        memory.store32(ducking_db_write, frame.esp_off(0x10u), ducking_db);
        const std::uint32_t gain_off = memory.load32(gain_offset_read, frame.esp_off(0x0cu));
        (void)memory.load32(ducking_db_xmm_read, frame.esp_off(0x10u));
        memory.store32(gain_offset_rewrite, frame.esp_off(0x0cu), gain_off);
        const std::uint32_t gain_off2 = memory.load32(gain_offset_add_read, frame.esp_off(0x0cu));
        const std::uint32_t final_db = frame.sum_db_terms(gain_off2);
        memory.store32(final_db_write, frame.esp_off(0x10u), final_db);
        (void)memory.load32(final_db_ret_read, frame.esp_off(0x10u));
        frame.finish();
        return Outcome::blended_gain;
    }
};

} // namespace halo2::native_sound_class_gain_blend
