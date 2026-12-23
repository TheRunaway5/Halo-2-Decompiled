#pragma once
// Pure native domain logic for particle frame emitter flag bit 10 query (22B750).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_test_emitter_flag_bit10 {

struct EmitterHolder {
    std::uint32_t pad_00[2];
    std::uint32_t def_ptr;
};
static_assert(offsetof(EmitterHolder, def_ptr) == 0x8u);

struct EmitterDefFlags {
    std::uint32_t flags;
};
static_assert(offsetof(EmitterDefFlags, flags) == 0x0u);

namespace effect_particle_frame_test_emitter_flag_bit10 {

enum class Access : unsigned {
    def_ptr_r,
    flags_r,
};

enum class Outcome : unsigned {
    flag_clear,
    flag_set,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t def = memory.load32(Access::def_ptr_r, adapter.holder_ptr() + offsetof(EmitterHolder, def_ptr));
    const std::uint32_t fl = memory.load32(Access::flags_r, def + offsetof(EmitterDefFlags, flags));
    const bool is_set = adapter.extract_bit_and_finish(fl);
    return is_set ? Outcome::flag_set : Outcome::flag_clear;
}

} // namespace effect_particle_frame_test_emitter_flag_bit10
} // namespace halo2::native_effect_particle_frame_test_emitter_flag_bit10
