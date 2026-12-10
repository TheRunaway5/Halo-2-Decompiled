#pragma once
// Native TU1.5 cloth instance deleter (1190D0).
// Pure logic: loads the cloth handle argument and cloth table global (0x4ECC08)
// and dispatches datum release to 0x16E8A0.
#include <cstdint>

namespace halo2::native_cloth_instance_delete {

inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t cloth_free_target = 0x16e8a0u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

namespace cloth_instance_delete {

enum class Access : unsigned {
    arg_cloth_handle_read,
    cloth_table_read,
};

enum class Outcome : unsigned {
    deleted,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    (void)memory.load32(arg_cloth_handle_read, frame.esp_off(4u));
    (void)memory.load32(cloth_table_read, cloth_table_global);
    frame.call_free(cloth_free_target);
    frame.finish(ret_pop_bytes);
    return Outcome::deleted;
}

} // namespace cloth_instance_delete
} // namespace halo2::native_cloth_instance_delete
