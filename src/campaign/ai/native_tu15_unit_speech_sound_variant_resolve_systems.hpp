#pragma once
// Native TU1.5 unit speech sound variant resolver (1D4400).
// Pure logic: resolves the dialogue sound tag definition from the speech request,
// dispatches the variant lookup (0x1E3F30) with request filter fields, copies
// the resolved variant handle into the caller's output pointer, and returns it.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_sound_variant_resolve {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t variant_query_flags = 0x400004cu;
inline constexpr std::uint32_t variant_lookup_target = 0x1e3f30u;

struct SpeechRequest {
    std::uint8_t reserved0[0x68];
    std::uint32_t dialogue_tag_datum;
    std::uint32_t reserved1;
    std::uint32_t filter_a;
    std::uint32_t filter_b;
    std::uint32_t filter_c;
};
static_assert(offsetof(SpeechRequest, dialogue_tag_datum) == 0x68u);
static_assert(offsetof(SpeechRequest, filter_a) == 0x70u);
static_assert(offsetof(SpeechRequest, filter_b) == 0x74u);
static_assert(offsetof(SpeechRequest, filter_c) == 0x78u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

namespace unit_speech_sound_variant_resolve {

enum class Access : unsigned {
    filter_c_read,
    filter_b_read,
    filter_a_read,
    dialogue_datum_read,
    tag_instances_read,
    tag_definition_read,
    local_result_read,
    out_variant_write,
};

enum class Outcome : unsigned {
    resolved,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t req = frame.push_local_slot();
    const std::uint32_t filter_c = memory.load32(filter_c_read, req + offsetof(SpeechRequest, filter_c));
    const std::uint32_t filter_b = memory.load32(filter_b_read, req + offsetof(SpeechRequest, filter_b));
    frame.push_zeros_and_filter_c(filter_c);
    const std::uint32_t filter_a = memory.load32(filter_a_read, req + offsetof(SpeechRequest, filter_a));
    const std::uint32_t datum = memory.load32(dialogue_datum_read, req + offsetof(SpeechRequest, dialogue_tag_datum));
    frame.push_filters_b_a(filter_b, filter_a);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.push_out_slot_and_tag_offset(datum, datum_index_mask, tag_entry_shift);
    const std::uint32_t def_ptr = memory.load32(tag_definition_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    frame.call_variant_lookup(def_ptr, variant_query_flags, variant_lookup_target);
    const std::uint32_t result = memory.load32(local_result_read, frame.esp_off(0u));
    memory.store32(out_variant_write, frame.out_ptr(), result);
    frame.finish();
    return Outcome::resolved;
}

} // namespace unit_speech_sound_variant_resolve
} // namespace halo2::native_unit_speech_sound_variant_resolve
