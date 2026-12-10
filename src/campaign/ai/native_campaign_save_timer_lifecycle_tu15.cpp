#include "halo2/native_campaign_save_timer_lifecycle_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_tu15_crc32.hpp"

#include <limits>

namespace halo2 {
namespace {
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t arena_base = 0x4f2950u;
constexpr std::uint32_t arena_cursor = 0x4f2954u;
constexpr std::uint32_t arena_checksum = 0x4f295cu;
constexpr std::uint32_t crc_initialized = 0x56e225u;
constexpr std::uint32_t crc_table = 0x56e258u;
constexpr std::uint32_t timer_binding = 0x52d688u;
constexpr std::uint32_t request_mode = 0x47c904u;
constexpr std::uint32_t size = 4u;

class TimerAllocationBytes final : public NativeTu15CrcInput {
public:
    std::uint8_t byte(std::uint32_t index) const override {
        return std::uint8_t(size >> (index * 8u));
    }
};
} // namespace

void native_campaign_save_timer_initialize_tu15(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    const auto cursor = r(memory, arena_cursor);
    const auto base = r(memory, arena_base);
    constexpr auto address_limit = std::uint64_t(std::numeric_limits<std::uint32_t>::max()) + 1u;
    if (!base || std::uint64_t(base) + cursor + size > address_limit)
        throw std::out_of_range("Campaign save timer allocation exceeds its game arena");
    memory.validate_mutable_view(base, std::size_t(cursor) + size);
    memory.validate_mutable_view(arena_cursor, size);
    memory.validate_mutable_view(arena_checksum, size);
    memory.validate_mutable_view(timer_binding, size);
    if (r(memory, crc_initialized, 1u))
        static_cast<void>(memory.view(crc_table, 256u * size));
    else {
        memory.validate_mutable_view(crc_initialized, 1u);
        memory.validate_mutable_view(crc_table, 256u * size);
    }

    // The allocation accounts for the size as a little-endian DWORD. The
    // timer storage still contains its original arena bytes until new-map.
    w(memory, observe, 0x22c998u, arena_cursor, size, cursor + size);
    native_tu15_crc32_update(memory, TimerAllocationBytes{}, size, arena_checksum, observe);
    w(memory, observe, 0x22c9b0u, timer_binding, size, base + cursor);
}

void native_campaign_save_timer_new_map_tu15(SourceRuntimeMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    const auto timer = r(memory, timer_binding);
    if (!timer)
        throw std::out_of_range("Campaign save timer requires its original startup allocation");
    memory.validate_mutable_view(timer, size);
    memory.validate_mutable_view(request_mode, size);

    w(memory, observe, 0x22c9c5u, timer, size, 0xffffffffu);
    w(memory, observe, 0x22c9cbu, request_mode, size, 0u);
}

} // namespace halo2
