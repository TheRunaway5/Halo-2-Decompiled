#pragma once

#include "physics/runtime/native_tu15_frame_body_snapshot.hpp"
#include "physics/runtime/native_tu15_frame_motion_vector_scope.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include "rendering/renderer/native_tu15_item_light_place.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_acceleration {
namespace motion = native_frame_motion_vector;
using native_frame_body_snapshot::Acceleration;
using native_frame_body_snapshot::State;
using native_frame_body_snapshot::Word;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using motion::aliases;
using motion::Owner;
using motion::Services;

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ACCELERATION", "HALO2_REFERENCE_BODY_UPDATES",
                "HALO2_REFERENCE_PHANTOM_ISLAND", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return motion::reference();
    }();
    return disabled;
}

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, target{}, writes{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame acceleration: calls=%llu direct=%llu policy=%llu inputs=%llu "
            "target=%llu writes=%llu stores=%llu\n", calls, direct, policy, inputs, target, writes, stores);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

// The last virtual motion-type test has returned. Re-read the live component,
// row, body and island after that call. 1D92C0 and 1D9080 can share these
// fields only when the intervening saves and spills cannot touch them.
template<class World, class Pin>
bool apply(const Owner &owner, const World &world, const Services &services, State &s,
           Word *cursor, Acceleration input, Pin pin) {
    using Range = SourceRuntimeNativeWriteRange;
    using Vector = std::array<Word, 3>;
    namespace place = native_item_light_detail::item_light_place;
    auto *stats = counts();
    if (stats) ++stats->calls;
    const auto decline = [stats](auto reason) {
        if (stats) ++(stats->*reason);
        return false;
    };
    if (cursor != &owner.cursor || *cursor != 0x1d7222u || s.flags.zf || s.gp[0] == 6u ||
        s.fp.top || (s.fp.status & 0x8080u) || (s.other_flags & 0xcd5u) || world.body_pose_publication_active ||
        !motion::Scope<World>::covers(owner, services, world) ||
        !native_motion_transfer::admit(world, owner, services, s, cursor)) return decline(&Counts::policy);

    auto &g = s.gp;
    const Word top = g[4];
    if (std::endian::native != std::endian::little || top < 88u || (top & 3u) ||
        std::uint64_t(top) + 60 > owner.high || input.delta != top + 0x30u ||
        g[7] != input.component || g[5] != input.index || std::uint64_t(input.index) * 0x60u != g[3])
        return decline(&Counts::inputs);
    const Word frame = ((top - 36u) & ~15u) - 32u, start = frame - 8u;
    if (start < owner.low) return decline(&Counts::inputs);

    Word object{}, table{};
    std::uint8_t active{};
    Vector velocity{}, delta{};
    {
        const auto stack = owner.bank.try_read_view(start, top + 60 - start);
        const auto pc = std::as_bytes(std::span(cursor, 1));
        const auto state = std::as_bytes(std::span(&s, 1));
        if (!stack || aliases(*stack, pc) || aliases(*stack, state)) return decline(&Counts::inputs);
        const native_frame_inputs::Inputs fields{owner.bank, *stack};
        const auto view = [&](std::uint64_t at, Word count) -> Bytes {
            if (at + count > 0x100000000ull) return {};
            const auto v = fields.view(Word(at), count);
            return !v.empty() && !aliases(v, pc) && !aliases(v, state) ? v : Bytes{};
        };
        const auto rows = view(std::uint64_t(input.component) + 0x70, 4);
        if (rows.empty()) return decline(&Counts::inputs);
        const auto slot = view(std::uint64_t(load<Word>(rows)) + g[3] + 0x40, 4);
        if (slot.empty()) return decline(&Counts::inputs);
        const auto body = view(std::uint64_t(load<Word>(slot)) + 0x3c, 12);
        if (body.empty() || body[4] != std::byte{}) return decline(&Counts::inputs);
        const Word island = load<Word>(body, 8);
        if (!island) return decline(&Counts::inputs);
        const auto enabled = view(std::uint64_t(island) + 0x29, 1);
        if (enabled.empty() || enabled[0] == std::byte{}) return decline(&Counts::inputs);
        object = load<Word>(body);
        const auto row = view(object, 0x50);
        if (row.empty() || (object & 15u)) return decline(&Counts::inputs);
        table = load<Word>(row);
        const auto method = view(std::uint64_t(table) + 0x50, 4);
        if (method.empty() || load<Word>(method) != 0x3239f0u) return decline(&Counts::target);
        for (const auto span : {rows, slot, body, enabled, method})
            if (aliases(span, row.subspan(0x40))) return decline(&Counts::inputs);
        active = load<std::uint8_t>(enabled);
        velocity = load<Vector>(row, 0x40);
        delta = load<Vector>(*stack, input.delta - start);
    }

    // Three exact stack ranges. The gap above saved ESI and the alignment
    // padding below saved EBP must never count as touched.
    const Word out = object + 0x40u;
    const std::array ranges{Range{top - 36u, 36}, Range{start, 12}, Range{frame + 15u, 17}, Range{out, 16}};
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline(&Counts::writes);
    {
        auto window = pin(ranges);
        if (!window) return decline(&Counts::writes);
        const auto store = [&](Word site, Word at, auto value) {
            *cursor = site;
            if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        store(0x1d723a, top - 4, 0x1d723fu);
        store(0x1d92c3, top - 20, g[3]);
        store(0x1d92c7, top - 24, g[7]);
        // These ADDSS are the first arithmetic in the child. Keep the
        // source order and NaN payload preference, after all refusals.
        const auto scalar = [](Word bits) { return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(bits))); };
        std::array<Word, 4> vector{};
        for (unsigned i = 0; i < 3; ++i) {
            s.xmm[3-i] = native_scalar_sse::add_scalar(scalar(delta[i]), scalar(velocity[i]));
            vector[i] = Word(_mm_cvtsi128_si32(_mm_castps_si128(s.xmm[3-i])));
        }
        store(0x1d9335, top - 28, input.component);
        store(0x1d933a, top - 16, vector[0]);
        store(0x1d9340, top - 12, vector[1]);
        store(0x1d9346, top - 8, vector[2]);
        store(0x1d934c, top - 32, 0x1d9351u);
        store(0x1d9080, top - 36, g[5]);
        store(0x1d9095, frame, input.component);
        store(0x1d90a5, frame + 16, vector[0]);
        store(0x1d90b0, frame + 20, vector[1]);
        store(0x1d90bf, frame + 24, vector[2]);
        store(0x1d90c8, frame - 4, frame + 15);
        store(0x1d90cb, frame + 28, vector[3]);
        store(0x1d90d1, frame - 8, 0x1d90d6u);
        store(0x315ca8, frame + 15, active);
        motion::commit(s, owner, {0x1d90f3u, frame, object, table, frame + 16u}, window,
                       0x3239f0u, out, std::as_bytes(std::span(vector)));
        g[0] = frame + 16;
        g[1] = object;
        g[2] = table;
        g[6] = input.component;
        s.flags.plus(top - 16, 12, 4);
        *cursor = 0x1d9356u;
        if (stats) {
            ++stats->direct;
            stats->stores += window.writes();
        }
    }
    place::coverage().fetch_or(1ull << place::placed, std::memory_order_relaxed);
    place::summary().hit = place::coverage().load();
    if (auto *v = motion::counts()) {
        ++v->calls;
        motion::count_direct(*v, 0x1d90f3u);
    }
    return true;
}
} // namespace halo2::native_frame_acceleration
