#pragma once
#include "audio/native_tu15_frame_audio_root.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_frame_audio_root {
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

// 18EE50's native audio update calls 14DD70 from the pan, per-listener
// gain and background-sound routines. The live data is sampled anew on
// each visit, after any preceding listener/portal callback.
struct DistanceCounts {
    unsigned long long calls{}, direct{}, pan{}, gain{}, background{}, inside{}, outside{}, stores{},
                       policy{}, inputs{}, writes{};
    ~DistanceCounts() {
        if (calls) std::fprintf(stderr, "Native frame audio distance: calls=%llu direct=%llu pan=%llu gain=%llu "
            "background=%llu inside=%llu outside=%llu stores=%llu policy=%llu inputs=%llu writes=%llu\n",
            calls, direct, pan, gain, background, inside, outside, stores, policy, inputs, writes);
    }
};
inline DistanceCounts *distance_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local DistanceCounts stats;
    return &stats;
}

inline bool distance_reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_AUDIO_DISTANCE") != nullptr;
    return disabled || native_tu15_leaves::reference_mode() || native_tu15_leaves::verify_mode() ||
           native_tu15_leaves::bypass();
}

// The 18EE50 frame (18h and four saves), time argument and CALL,
// 18E970's 148h and four saves, then each distinct child frame.
inline constexpr Word distance_depth(Word resume) {
    constexpr Word update = 0x18 + 16 + 8 + 0x148 + 16;
    switch (resume) {
        case 0x18d9b1: return update + 12 + 4 + 0x14 + 8;
        case 0x190bb7: return update + 36 + 4 + 0x428 + 16;
        case 0x18de27: return update + 24 + 4 + 0x4e0 + 16;
        default: return 0;
    }
}

struct DistanceIo {
    struct Span {
        Bytes bytes;
        Word base;
        Word get(Word at) const {
            const Word offset = at - base;
            if (bytes.size() < 4 || offset > bytes.size() - 4) std::terminate();
            return load<Word>(bytes, offset);
        }
    };
    Span point, portal, normal, stack;
    Word collision, planes;
    SourceRuntimeNativeWriteWindow &window;
    Word &cursor;

    Word rd(Word site, Word at, unsigned width) const {
        if (width != 4) std::terminate();
        cursor = site;
        switch (site) {
            case 0x14dd73: case 0x14dd7d: case 0x14dd87: return point.get(at);
            case 0x14dd78: case 0x14dd82: case 0x14dd8b: case 0x14dd94:
            case 0x14de29: case 0x14de63: case 0x14de68: return portal.get(at);
            case 0x14dd91: return collision;
            case 0x14dd98: return planes;
            case 0x14dd9e: case 0x14dda4: case 0x14ddaa: case 0x14ddb0:
            case 0x14ddc4: case 0x14ddd0: case 0x14ddeb: case 0x14ddf4: case 0x14de01: return normal.get(at);
            default: return stack.get(at);
        }
    }
    void st(Word site, Word at, unsigned width, Word value) const {
        cursor = site;
        if (width != 4 || !window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    }
};

template<class Fields>
inline bool deliver_distance(const native_frame_tick::Owner &owner, Abi &a, Vectors &xm,
                             Distance input, DistanceCounts *stats) {
    using Window = SourceRuntimeNativeWriteWindow;
    using Range = SourceRuntimeNativeWriteRange;
    const auto decline = [stats](auto reason) {
        if (stats) ++(stats->*reason);
        return false;
    };
    const Word sp = a.gp[4];
    const auto stack = owner.bank.try_read_view(sp - 20, 20);
    if (!stack) return decline(&DistanceCounts::inputs);
    const Fields fields{{owner.bank, *stack}, std::as_bytes(std::span(&owner.cursor, 1))};
    const auto point = fields.view(input.point, 12);
    const auto portal = fields.view(std::uint64_t(input.portal) + 4, 20);
    Word collision{}, planes{};
    if (point.empty() || portal.empty() || fields.overlaps_cursor(*stack) ||
        !fields.word(std::uint64_t(input.structure) + 0x18, collision) ||
        !fields.word(std::uint64_t(collision) + 0xc, planes)) return decline(&DistanceCounts::inputs);
    const auto row = std::uint64_t(planes) + 16ull * load<Word>(portal);
    const auto normal = fields.view(row, 12);
    if (normal.empty()) return decline(&DistanceCounts::inputs);
    if (!owner.unwatched(owner.receipts, sp - 20, 20)) return decline(&DistanceCounts::writes);
    Window window(owner.bank, Range{sp - 20, 20}, owner.serial, std::array{owner.receipts},
                  Window::PinPhysicalPages{});
    if (!window) return decline(&DistanceCounts::writes);

    // Six physical stores. The same kernel reads back the saved registers,
    // spills and return address. No service can observe intermediate state.
    DistanceIo io{{point, input.point}, {portal, input.portal + 4}, {normal, Word(row)},
                  {*stack, sp - 20}, collision, planes, window, owner.cursor};
    native_tu15_leaves::Machine<physics_contact_runtime_detail::Flags> machine{a.gp, {}, {}};
    machine.flags.load(a.eflags);
    machine.x[7] = xm[7]; // MOVSS defines XMM0..6 before their first uses.
    machine.gp[4] -= 4;
    // ext_call publishes its unobserved return word at the resume PC.
    io.st(input.resume, sp - 4, 4, input.resume);
    native_tu15_leaves::kernel_14dd70(io, machine);
    a.gp = machine.gp;
    a.eflags = (a.eflags & ~0x8d5u) | machine.flags.bits();
    a.x87_status = std::uint16_t((a.x87_status & ~0x200u) | machine.x87_c1);
    for (int i = 0; i < 8; ++i) xm[i] = machine.x[i];
    if (stats) {
        ++stats->direct;
        stats->pan += input.resume == 0x18d9b1;
        stats->gain += input.resume == 0x190bb7;
        stats->background += input.resume == 0x18de27;
        stats->inside += owner.cursor == 0x14de5a;
        stats->outside += owner.cursor == 0x14de82;
        stats->stores += window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_audio_root
