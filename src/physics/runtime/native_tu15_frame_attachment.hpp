#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "physics/runtime/native_tu15_frame_attachment_lens.hpp"
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace halo2::native_frame_tick { struct Owner; }
namespace halo2::native_object_sound_transfer { struct MarkerInput; }

namespace halo2::native_frame_attachment {
using Word = std::uint32_t;
using Abi = SourcePhysicsContactRuntimeAbi;
using Services = SourcePhysicsContactRuntimeServices;

inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ATTACHMENTS", "HALO2_REFERENCE_PAGE_ALLOCATOR",
                                "HALO2_REFERENCE_ATTACHMENT_SCHEDULE", "HALO2_VERIFY_ATTACHMENT_SCHEDULE",
                                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        const auto *dispatch = std::getenv("HALO2_REFERENCE_LIVE_RENDER_DISPATCH");
        if (dispatch && *dispatch && *dispatch != '0') return true;
        return false;
    }();
    return enabled;
}

// Values passed directly from the 41C10 walk. The World method owns
// the complete caller and publishes its actual stack before entry.
struct Arguments { Word mode, object; };

// 41A21 hands only the original object to BAD65. The marker name and
// capacity are read after callbacks and must remain live stack words.
struct MarkerWindow {
    using Enter = void (*)(LensState &, const MarkerWindow &);
    Enter enter;
    const native_frame_tick::Owner &owner;
    const native_object_sound_transfer::MarkerInput &input;
    const void *world;
    bool (*valid)(const void *, const native_frame_tick::Owner &, const Services &) noexcept;
};
struct MarkerBinding {
    using Invoke = void (*)(void *, const MarkerWindow &);
    const void *context{};
    bool (*admit)(const void *, const LensState &, Word *, Word, Word, Word, void *, Invoke){};
};

// Called after 41A31 has published its original return and registers.
struct ScaleBinding {
    const void *context{};
    bool (*enter)(const void *, LensState &, Word *){};
};

inline constexpr Word resume = 0x4197au;
struct Reservation {
    bool accepted{};
    Arguments arguments{};
    Word last_test{};
    LensBinding lens{};
    MarkerBinding marker{};
    ScaleBinding scale{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    void *context;
    Reservation (*reserve)(void *, const SourcePhysicsContactMemory &, const Services &, Word *,
                           Word top, Word bytes, Word counter, Word saved_edi);
};

template<class Frame>
Reservation reserve(Frame &frame, Word bytes) {
    // A refusal also consumes the invitation. A fallback child must never
    // inherit its caller's permission to enter a later 41970.
    const auto *provider = std::exchange(Provider::current, nullptr);
    if (!provider || !frame.cursor || frame.trace || reference()) return {};
    const auto &state = frame.s;
    if (state.image != SourcePhysicsContactImage::TitleUpdate15 || state.observe || state.active_mmx ||
        state.fp.count || (state.other_flags & 0x400u)) return {};
    const auto *pc = state.live_instruction_cursor();
    if (!pc || frame.cursor != pc->position || !state.has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace)) return {};
    return provider->reserve(provider->context, state.memory, state.services, frame.cursor,
                             frame.gp[4], bytes, frame.gp[1], frame.gp[7]);
}
} // namespace halo2::native_frame_attachment
