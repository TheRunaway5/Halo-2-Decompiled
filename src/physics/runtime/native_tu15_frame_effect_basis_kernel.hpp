#pragma once

#include "physics/runtime/native_tu15_frame_effect_transfer.hpp"
#include "physics/runtime/native_tu15_frame_marker_product.hpp"

namespace halo2::native_frame_effect_transfer {
struct BasisCounts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, aliases{}, writes{}, views{}, stores{};
    ~BasisCounts() {
        if (calls) std::fprintf(stderr, "Native effect basis transfer: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu aliases=%llu writes=%llu views=%llu stores=%llu\n",
            calls, direct, policy, inputs, aliases, writes, views, stores);
    }
};
inline BasisCounts *basis_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local BasisCounts totals;
    return &totals;
}

// The two PUSHes precede every matrix read. 145560 writes the position
// before loading the remaining right-hand coefficients and reads its return
// address last. Keep the ordinary schedule if any of those bytes may alias.
inline bool basis_product(const native_frame_tick::Owner &owner, BasisInput args, bool permitted) {
    namespace gather = native_frame_gather;
    static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_EFFECT_BASIS") ||
        std::getenv("HALO2_REFERENCE_FRAME_EFFECT_BASIS_FIELDS") || std::getenv("HALO2_REFERENCE_MATRIX_INPUTS") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") || gather::gather_reference();
    if (reference) return false;
    auto *stats = basis_metrics();
    if (stats) ++stats->calls;
    const auto decline = [&](unsigned long long BasisCounts::*reason) {
        if (stats) ++(stats->*reason);
        return false;
    };
    if (!permitted || !owner.receipts || !owner.unwatched || std::endian::native != std::endian::little ||
        (_mm_getcsr() & 0x1f80u) != 0x1f80u) return decline(&BasisCounts::policy);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    if ((control & 63u) != 63u) return decline(&BasisCounts::policy);
#else
    return decline(&BasisCounts::policy);
#endif
    const Word sp = args.stack, size = gather::transform_size;
    if (sp < 8u || sp - 8u < owner.low || std::uint64_t(sp) + 64u > owner.high || args.left != sp + 12u)
        return decline(&BasisCounts::inputs);
    const auto scratch = gather::view(owner.bank, sp - 8u, 8u);
    const auto left = gather::view(owner.bank, args.left, size);
    const auto right = gather::view(owner.bank, args.right, size);
    const auto output = gather::view(owner.bank, args.output, size);
    if (scratch.empty() || left.empty() || right.empty() || output.empty()) return decline(&BasisCounts::inputs);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    for (auto bytes : {scratch, left, right, output})
        if (gather::overlaps(bytes, cursor) || gather::overlaps(bytes, args.vectors)) return decline(&BasisCounts::aliases);
    if (gather::overlaps(scratch, output)) return decline(&BasisCounts::aliases);
    for (auto input : {left, right})
        if (gather::overlaps(input, output) || gather::overlaps(input, scratch)) return decline(&BasisCounts::aliases);
    const std::array ranges{gather::Range{sp - 8u, 8u}, gather::Range{args.output, size}};
    for (auto range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return decline(&BasisCounts::policy);
    gather::Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts},
                          gather::Window::PinPhysicalPages{});
    if (!window) return decline(&BasisCounts::writes);
    gather::Product product{window};
    product.word(sp - 4u, args.output);
    product.word(sp - 8u, 0x17ba8au);
    // The caller owns the active MXCSR. This same kernel overwrites all
    // eight XMM registers and leaves the resulting sticky flags live.
    __m128 result[8];
    native_tu15_leaves::compose_transform(product, result, left.data(), right.data(), args.output);
    static_assert(sizeof(result) == decltype(args.vectors)::extent);
    std::memcpy(args.vectors.data(), result, sizeof(result));
    owner.cursor = 0x14566eu;
    if (stats) {
        ++stats->direct;
        stats->views += 2;
        stats->stores += window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_effect_transfer
