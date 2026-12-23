#pragma once
#include <cstdint>
#include <type_traits>
namespace halo2::physics_world_runtime_detail {
struct WorldState;
}
namespace halo2::native_frame_channel_position {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
enum class Entry { fraction, clamp };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*apply)(const void *, State &, Word *, Entry);
};
template <class Frame> bool prepare(Frame &p, Entry entry) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *owner = Provider::current;
        return owner && !p.trace && p.cursor && owner->apply(owner->context, p.s, p.cursor, entry);
    }
    return false;
}
} // namespace halo2::native_frame_channel_position
