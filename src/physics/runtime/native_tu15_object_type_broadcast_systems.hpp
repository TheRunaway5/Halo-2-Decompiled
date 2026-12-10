#pragma once
// Native TU1.5 object-type broadcast (BD8B0).
// Iterates all live objects in the global object iterator (signature 0x86868686,
// type filter 0) via BCEE0 and forwards the caller's message word to each object
// handle via 10DFA0.
#include <cstdint>

namespace halo2::native_object_type_broadcast {

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t iterator_signature = 0x86868686u;

namespace slot {
inline constexpr std::uint32_t init_head = 0x08u;
inline constexpr std::uint32_t init_handle = 0x10u;
inline constexpr std::uint32_t init_signature = 0x18u;
inline constexpr std::uint32_t init_flags = 0x10u;
inline constexpr std::uint32_t init_kind = 0x12u;
inline constexpr std::uint32_t first_object = 0x04u;
inline constexpr std::uint32_t message_arg = 0x20u;
inline constexpr std::uint32_t loop_handle = 0x14u;
inline constexpr std::uint32_t loop_iterator = 0x0cu;
inline constexpr std::uint32_t next_object = 0x08u;
} // namespace slot

enum class Access {
    init_iter_head,
    init_iter_handle,
    init_iter_signature,
    init_iter_flags,
    init_iter_kind,
    store_first_object,
    load_message,
    load_handle,
    store_next_object,
    count,
};

template<class Memory, class Frame>
void broadcast(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    memory.store32(init_iter_head, frame.slot(slot::init_head), none);
    memory.store32(init_iter_handle, frame.slot(slot::init_handle), none);
    frame.prepare_first_iterator();
    memory.store32(init_iter_signature, frame.slot(slot::init_signature), iterator_signature);
    memory.store8(init_iter_flags, frame.slot(slot::init_flags), 0u);
    memory.store16(init_iter_kind, frame.slot(slot::init_kind), 0u);

    const auto first = frame.next_first();
    memory.store32(store_first_object, frame.slot(slot::first_object), first);
    if (frame.has_first()) {
        frame.save_message_register();
        auto message = memory.load32(load_message, frame.slot(slot::message_arg));
        do {
            (void)memory.load32(load_handle, frame.slot(slot::loop_handle));
            frame.notify_object(message);
            const auto next = frame.next_object(message);
            memory.store32(store_next_object, frame.slot(slot::next_object), next);
        } while (frame.continue_iteration());
        frame.restore_message_register();
    }
    frame.finish();
}

} // namespace halo2::native_object_type_broadcast
