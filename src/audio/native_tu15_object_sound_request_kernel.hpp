#pragma once

#include "audio/native_tu15_object_sound_request.hpp"
#include "halo2/source_loop_sound_request_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <thread>
#include <xmmintrin.h>

namespace halo2::native_object_sound_transfer {

inline bool audio_reference() {
    static const bool disabled = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_OBJECT_AUDIO", "HALO2_REFERENCE_FRAME_OBJECT_SOUND",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *value = std::getenv(name); value && *value) return true;
        return std::getenv("HALO2_NATIVE_OBJECT_LOOP_PARTS") != nullptr;
    }();
    return disabled;
}

struct AudioCounts {
    unsigned long long emitters{}, requests{}, stores{}, inputs{}, returns{}, declined{}, faults{};
    ~AudioCounts() {
        std::fprintf(stderr, "Native frame object audio: emitters=%llu requests=%llu stores=%llu inputs=%llu "
                     "returns=%llu declined=%llu faults=%llu\n", emitters, requests, stores, inputs,
                     returns, declined, faults);
    }
};
inline AudioCounts *audio_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local AudioCounts total;
    return &total;
}

inline bool audio_caller(const Memory &memory, const Services &services, const Abi &abi,
                         const native_frame_tick::Owner &owner) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto &live = services.instruction_cursor;
    const auto &fp = abi.floating_point;
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    return &memory == &owner.bank && owner.receipts && owner.unwatched &&
           services.instruction && services.required_owner && live.position == &owner.cursor &&
           live.callback_type && services.instruction.target_type() == *live.callback_type &&
           live.executor == std::this_thread::get_id() &&
           physics_contact_runtime_detail::State::has_literal_service_sites(live) &&
           !(live.first_trace && *live.first_trace) && !(live.second_trace && *live.second_trace) &&
           native_required_owner_policy_detail::preserves_instruction_policy(services) &&
           std::endian::native == std::endian::little && !abi.active_mmx && !abi.x87_depth &&
           !(abi.eflags & 0x400u) && fp && (fp->x87_control_word & 0xe0ffu) == 0x7fu &&
           (fp->mxcsr & 0xffff1f80u) == 0x1f80u &&
           (control & 63u) == 63u && (_mm_getcsr() & 0x1f80u) == 0x1f80u;
#else
    return false;
#endif
}

inline bool private_words(const native_frame_tick::Owner &owner, Word address, Word bytes) {
    if (!owner.unwatched(owner.receipts, address, bytes)) return false;
    const auto stack = owner.bank.try_write_extent(address, bytes);
    if (!stack) return false;
    const auto cursor = reinterpret_cast<std::uintptr_t>(&owner.cursor);
    const auto first = reinterpret_cast<std::uintptr_t>(stack->data());
    return first >= cursor + sizeof(Word) || cursor >= first + bytes;
}

// The audio frame runs outside the simulation root. Only the original
// World owner may deliver this call and the mixer notifications around it.
template<class World>
class RequestScope {
    using Owner = native_frame_tick::Owner;
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    Owner owner_;
    const Services &services_;
    World &world_;
    SourcePhysicsFactoryFloatingPoint fp_;
    Word frame_sp_;
    const RequestProvider *previous_ = RequestProvider::current;
    const RequestProvider provider_{this, [](const void *context, Memory &m, const Services &services,
                                            Abi &a, const RequestWords &words) {
        return static_cast<const RequestScope *>(context)->run(m, services, a, words);
    }, [](const void *context, Memory &m, const Services &services, Abi &a, FrameCall call) {
        return static_cast<const RequestScope *>(context)->frame(m, services, a, call);
    }};

    struct Restore {
        const RequestProvider *previous = std::exchange(RequestProvider::current, nullptr);
        ~Restore() { RequestProvider::current = previous; }
    };
    bool frame(Memory &, const Services &, Abi &, FrameCall) const;

    std::optional<bool> run(Memory &m, const Services &services, Abi &a, const RequestWords &words) const {
        auto *stats = audio_metrics();
        const auto decline = [stats]() -> std::optional<bool> {
            if (stats) ++stats->declined;
            return {};
        };
        const auto &g = a.gp;
        const Word sp = g[4];
        // Nine caller words, 220C60's locals and four saves, and the
        // three words passed to the first channel lookup at 220CF5.
        constexpr Word depth = 36u + 0x3cu + 16u + 12u;
        if (&services != &services_ || world_.execution_depth || world_.nested_caller_frame ||
            !world_.loop_sound_request_observer || !World::valid_frame_transfer(&world_, owner_, services) ||
            !audio_caller(m, services, a, owner_) || sp < depth || sp - depth < owner_.low ||
            std::uint64_t(sp) + 0x34u + 68u > owner_.high || (sp & 3u) ||
            words[4] != sp + 0x34u || g[0] != words[4] || g[1] != words[2] || g[2] != words[0] ||
            g[3] != words[1] || g[6] != words[3] || g[7] != words[6] || words[5] > 1u || words[7] != 0u ||
            !private_words(owner_, sp - depth, depth)) return decline();

        std::optional<Window> held(std::in_place, owner_.bank, Range{sp - depth, depth}, owner_.serial,
                                   std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!*held) return decline();
        const Restore restore;
        SourceLoopSoundRequestTu15 request{};
        request.arguments = words;
        const RequestPrefix prefix{words, sp - 36u, *held, &held,
            [](void *p) noexcept { static_cast<std::optional<Window> *>(p)->reset(); }};
        const auto push = [&](Word value) {
            a.gp[4] -= 4u;
            prefix.store(a.gp[4], value);
        };
        for (auto i = words.size(); i-- > 0;) push(words[i]);
        push(0x18d7ffu);
        if (stats) {
            ++stats->requests;
            stats->stores += 9u;
            stats->inputs += words.size();
        }
        try {
            // The shared World helper first captures the location and
            // verifies the emitter owner using only ordinary reads. Release
            // the stack permission before the first child or mixer callback.
            world_.deliver_loop_sound_request(m, a, 0x18d7fau, request, [&] {
                submit_request(m, a, fp_, services, prefix);
                held.reset(); // A disabled mixer or NONE can return before the lookup.
            });
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) ++stats->returns;
        return (a.gp[0] & 0xffu) != 0u;
    }

public:
    RequestScope(Owner frame, const Services &services, World &world, SourcePhysicsFactoryFloatingPoint fp,
                 Word frame_sp = 0)
        : owner_(frame), services_(services), world_(world), fp_(fp), frame_sp_(frame_sp) {
        RequestProvider::current = audio_reference() ? nullptr : &provider_;
    }
    ~RequestScope() { RequestProvider::current = previous_; }
    RequestScope(const RequestScope &) = delete;
    RequestScope &operator=(const RequestScope &) = delete;
};
} // namespace halo2::native_object_sound_transfer
