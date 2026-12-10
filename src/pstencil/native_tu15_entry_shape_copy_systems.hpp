#pragma once
// Native TU1.5 entry shape copy, entered at C39B0 (light shape and map world
// support units): copies a scenario light entry's shape into a 124-byte
// light-shape record.
//
//   entry_shape_copy::copy   C39B0(ESI = entry, EDX = record, EBX = light_state)
//
// The record (31 dwords) is cleared as REP STOSD clears it, in the direction
// given by the string direction flag; then it takes the entry's kind (int16
// at +0x3C, widened). A kind-0 shape copies +0x68 into record +4 and +8, and
// when light_state->current_scale (+0x1C) differs from (or is unordered with)
// the neutral reference scalar at 0x46A0E8, scales record +8 by
// (current_scale / base_scale) where base_scale is at light_state +0x18.
// Any other kind copies the five shape dwords at entry +0x58..+0x68 into
// record +4..+0x14.
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_entry_shape_copy {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t record_words = 31u;
inline constexpr std::uint32_t shape_words = 5u;
inline constexpr std::uint32_t neutral_scale_global = 0x46a0e8u;

struct LightEntryLayout {
    std::uint8_t pad0[0x3cu];
    std::int16_t shape_kind;
    std::uint8_t pad1[0x1au];
    std::uint32_t shape_param[shape_words];
};
static_assert(offsetof(LightEntryLayout, shape_kind) == 0x3cu);
static_assert(offsetof(LightEntryLayout, shape_param) == 0x58u);
static_assert(offsetof(LightEntryLayout, shape_param) + 4u * 4u == 0x68u);

struct LightScaleStateLayout {
    std::uint8_t pad0[0x18u];
    std::uint32_t base_scale;
    std::uint32_t current_scale;
};
static_assert(offsetof(LightScaleStateLayout, base_scale) == 0x18u);
static_assert(offsetof(LightScaleStateLayout, current_scale) == 0x1cu);

struct LightShapeRecordLayout {
    std::uint32_t kind;
    std::uint32_t primary_param;
    std::uint32_t secondary_param;
};
static_assert(offsetof(LightShapeRecordLayout, kind) == 0x0u);
static_assert(offsetof(LightShapeRecordLayout, primary_param) == 0x4u);
static_assert(offsetof(LightShapeRecordLayout, secondary_param) == 0x8u);

namespace entry_shape_copy {
enum class Access {
    clear,
    kind,
    kind_store,
    simple_primary,
    simple_primary_store,
    simple_secondary,
    simple_secondary_store,
    current_scale,
    neutral_scale,
    base_scale,
    scaled_secondary_store,
    shape_read,
    shape_write,
};

enum class Outcome {
    simple_unscaled,
    simple_scaled,
    shaped,
};

template<class Memory, class Frame>
Outcome copy(Memory &memory, Frame &frame, std::uint32_t entry, std::uint32_t record, std::uint32_t light_state) {
    using enum Access;
    frame.clear_started();
    const auto step = frame.step();
    for (std::uint32_t word = 0u; word < record_words; ++word) {
        memory.store32(clear, record + word * step, 0u);
    }
    const auto kind_value = widen16(memory.load16(kind, at(entry, offsetof(LightEntryLayout, shape_kind))));
    memory.store32(kind_store, at(record, offsetof(LightShapeRecordLayout, kind)), kind_value);
    frame.pop_edi();
    if (!(kind_value & 0xffffu)) {
        const auto primary = memory.load32(simple_primary, at(entry, offsetof(LightEntryLayout, shape_param) + 4u * 4u));
        memory.store32(simple_primary_store, at(record, offsetof(LightShapeRecordLayout, primary_param)), primary);
        const auto secondary = memory.load32(simple_secondary, at(entry, offsetof(LightEntryLayout, shape_param) + 4u * 4u));
        memory.store32(simple_secondary_store, at(record, offsetof(LightShapeRecordLayout, secondary_param)), secondary);
        (void)memory.load32(current_scale, at(light_state, offsetof(LightScaleStateLayout, current_scale)));
        (void)memory.load32(neutral_scale, neutral_scale_global);
        if (!frame.scale_differs()) {
            return Outcome::simple_unscaled;
        }
        (void)memory.load32(base_scale, at(light_state, offsetof(LightScaleStateLayout, base_scale)));
        const auto scaled = frame.scaled_secondary();
        memory.store32(scaled_secondary_store, at(record, offsetof(LightShapeRecordLayout, secondary_param)), scaled);
        return Outcome::simple_scaled;
    }
    for (std::uint32_t word = 0u; word < shape_words; ++word) {
        const auto value = memory.load32(shape_read, at(entry, offsetof(LightEntryLayout, shape_param) + 4u * word));
        memory.store32(shape_write, at(record, offsetof(LightShapeRecordLayout, primary_param) + 4u * word), value);
    }
    return Outcome::shaped;
}
} // namespace entry_shape_copy
} // namespace halo2::native_entry_shape_copy
