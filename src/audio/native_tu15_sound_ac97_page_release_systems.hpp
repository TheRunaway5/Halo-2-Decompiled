#pragma once
// Native TU1.5 AC97 sound page release wrapper, entered at 387A1A
// (source_sound_ac97_page_release_tu15_generated.cpp): forwards stack arg
// [ESP+4] to [0x41B644] (query page count), subtracts the returned EAX from
// the counter pointed to by [0x3912A0], and tail-calls [0x41B60C].
//
//   sound_ac97_page_release::release   387A1A([ESP+4] = page_ptr) -> tail [0x41B60C]
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstdint>

namespace halo2::native_sound_ac97_page_release {

inline constexpr std::uint32_t query_pages_fn_global = 0x41b644u;
inline constexpr std::uint32_t page_counter_ptr_global = 0x3912a0u;
inline constexpr std::uint32_t free_pages_fn_global = 0x41b60cu;

namespace sound_ac97_page_release {
enum class Access {
    page_ptr_arg,
    query_pages_fn,
    page_counter_ptr,
    page_counter_read,
    page_counter_write,
    free_pages_fn,
};

enum class Outcome {
    released,
};

template<class Memory, class Frame>
Outcome release(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t page_ptr = memory.load32(page_ptr_arg, frame.page_ptr_arg_addr());
    frame.push_page_ptr(page_ptr);
    const std::uint32_t query_fn = memory.load32(query_pages_fn, query_pages_fn_global);
    const std::uint32_t released_pages = frame.call_query_pages(query_fn);
    const std::uint32_t counter_ptr = memory.load32(page_counter_ptr, page_counter_ptr_global);
    const std::uint32_t prev_count = memory.load32(page_counter_read, counter_ptr);
    const std::uint32_t next_count = frame.sub_page_count(prev_count, released_pages);
    memory.store32(page_counter_write, counter_ptr, next_count);
    const std::uint32_t free_fn = memory.load32(free_pages_fn, free_pages_fn_global);
    frame.tail_call_free(free_fn);
    return Outcome::released;
}
} // namespace sound_ac97_page_release
} // namespace halo2::native_sound_ac97_page_release
