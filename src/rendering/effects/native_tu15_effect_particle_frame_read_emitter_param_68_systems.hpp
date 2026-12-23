#pragma once
// Pure native domain logic for particle frame emitter parameter getter (22B700).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_read_emitter_param_68 {

struct EmitterHolder {
    std::uint32_t pad_00[2];
    std::uint32_t def_ptr;
};
static_assert(offsetof(EmitterHolder, def_ptr) == 0x8u);

struct EmitterDef {
    std::uint8_t pad_00[0x68u];
    std::uint32_t value;
};
static_assert(offsetof(EmitterDef, value) == 0x68u);

namespace effect_particle_frame_read_emitter_param_68 {

enum class Access : unsigned {
    def_ptr_r,
    field_r,
};

enum class Outcome : unsigned {
    loaded,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t def = memory.load32(Access::def_ptr_r, adapter.holder_ptr() + offsetof(EmitterHolder, def_ptr));
    memory.load32(Access::field_r, def + offsetof(EmitterDef, value));
    adapter.finish();
    return Outcome::loaded;
}

} // namespace effect_particle_frame_read_emitter_param_68
} // namespace halo2::native_effect_particle_frame_read_emitter_param_68
