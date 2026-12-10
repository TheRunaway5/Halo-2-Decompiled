#pragma once
// Native TU1.5 AI actor contact selector, entered at 272200
// (source_ai_actor_contact_selector_tu15_generated.cpp): loads the actor's
// contact handle at [EAX+0x338]. If valid (!= -1), dispatches 267410 to
// resolve the contact record and returns its uint16 selector at +0x00 in AX
// (or 0 in AX on invalid handle / null record).
//
//   ai_actor_contact_selector::select   272200(EAX = actor_ptr) -> AX
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_contact_selector {
using native_object_update::at;

inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t lookup_contact_target = 0x267410u;

struct ActorContactLayout {
    std::uint8_t pad0[0x338u];
    std::uint32_t contact_handle;
};
static_assert(offsetof(ActorContactLayout, contact_handle) == 0x338u);

namespace ai_actor_contact_selector {
enum class Access {
    contact_handle,
    selector_word,
};

enum class Outcome {
    no_contact,
    null_record,
    selected,
};

template<class Memory, class Frame>
Outcome select(Memory &memory, Frame &frame, std::uint32_t actor_ptr) {
    using enum Access;
    const std::uint32_t handle = memory.load32(contact_handle, at(actor_ptr, offsetof(ActorContactLayout, contact_handle)));
    if (handle == invalid_handle) {
        frame.clear_ax();
        return Outcome::no_contact;
    }
    const std::uint32_t record = frame.lookup_contact();
    if (record == 0u) {
        frame.clear_ax();
        return Outcome::null_record;
    }
    (void)memory.load16(selector_word, record);
    return Outcome::selected;
}
} // namespace ai_actor_contact_selector
} // namespace halo2::native_ai_actor_contact_selector
