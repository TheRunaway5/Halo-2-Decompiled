#pragma once

#include "physics/runtime/native_tu15_frame_body_matrix.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "rendering/renderer/native_tu15_body_matrix.hpp"
#include <bit>
#include <cstdio>

namespace halo2::native_frame_body_matrix {
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
namespace body = native_body_matrix;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, offset{}, writes{}, marker{}, row{}, stores{}, presented{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame body matrix: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu offset=%llu writes=%llu marker=%llu row=%llu stores=%llu presented=%llu\n",
            calls, direct, policy, inputs, offset, writes, marker, row, stores, presented);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_BODY_MATRIX", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_BODY_MATRIX", "HALO2_VERIFY_BODY_MATRIX", "HALO2_REFERENCE_RECORD_FRAME",
                "HALO2_VERIFY_RECORD_FRAME", "HALO2_REFERENCE_OBJECT_MOTION_TAIL", "HALO2_VERIFY_OBJECT_MOTION_TAIL",
                "HALO2_REFERENCE_VEHICLE_TRANSFORMS", "HALO2_REFERENCE_VEHICLE_MOTION_UPDATES",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

inline bool overlaps(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

// The model, table, body, motion and scale must all survive the register
// save and the transform stores, including through a second mapping.
struct Fields {
    native_frame_inputs::Inputs input;
    Bytes cursor;
    Bytes view(std::uint64_t address, Word n) const {
        if (address + n > (1ull << 32)) return {};
        const auto field = input.view(Word(address), n);
        return !field.empty() && !overlaps(cursor, field) ? field : Bytes{};
    }
    bool word(std::uint64_t address, Word &value) const {
        const auto field = view(address, 4);
        if (field.empty()) return false;
        value = load<Word>(field);
        return true;
    }
};

enum class Result { done, inputs, offset, writes };

struct Placement {
    const SourceRuntimeNativeWriteLease &lease;
    const void *journal;
    Word entry, component;
};

// On the plain path 1D8B90 only copies bits. Its four 16-byte rows
// and scale are host inputs. No conversions, including for NaNs and -0.
inline Result plain(const Owner &owner, State &s, Arguments a, const std::optional<Placement> &placement,
                    Counts *stats) {
    const Word sp = s.gp[4];
    const Word output_offset = a.site == marker ? 8 : 0xb0;
    constexpr Word row_bytes = body::row_size * body::rows;
    constexpr Word matrix_words = 1 + body::columns * body::rows;
    static_assert(matrix_words == 13 && row_bytes == 64);
    const auto high = std::uint64_t(a.matrix) + matrix_words * 4;
    if (sp < row_bytes + 16 || (sp & 3) || std::uint64_t(sp) + output_offset != a.matrix ||
        high > owner.high || a.index != s.gp[0] || a.model != s.gp[1] || a.matrix != s.gp[6])
        return Result::inputs;
    const Word saved = sp - 4, local = (saved & ~15u) - row_bytes;
    if (local < owner.low) return Result::inputs;
    const auto stack = owner.bank.try_read_view(local, high - local);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (!stack || overlaps(*stack, cursor)) return Result::inputs;
    Fields fields{{owner.bank, *stack}, cursor};
    Word flags{}, entries{}, rigid{}, motion{}, scale{};
    if (!fields.word(std::uint64_t(a.model) + body::model::flags, flags)) return Result::inputs;
    // The other branch calls 2E4650, which can change its output, saved
    // registers and floating-point state. Keep its full original route.
    if ((flags >> body::model::offset_bit) & 1) return Result::offset;
    if (placement) {
        // 1DC270 reserves 13C and saves EBX and EDI. The row loop
        // saves ESI then calls us. The marker goes through 1DC610
        // with one argument, its own 34-byte matrix and saved ESI.
        const auto &p = *placement;
        const Word depth = a.site == marker ? 0x188 : 0x14c;
        Word count{};
        if (!p.journal || p.journal == owner.receipts || !p.lease || p.entry > owner.high ||
            std::uint64_t(sp) + depth != p.entry || p.component != a.model || s.gp[7] != p.component ||
            (flags & 0x600) || !fields.word(std::uint64_t(a.model) + 0x74, count) ||
            a.index >= count || count > 32) return Result::inputs;
    }
    if (!fields.word(std::uint64_t(a.model) + body::model::bodies, entries) ||
        !fields.word(std::uint64_t(a.index) * body::body::size + entries + body::body::entry, rigid) ||
        !fields.word(std::uint64_t(rigid) + body::body::motion, motion) ||
        !fields.word(body::globals::one, scale)) return Result::inputs;
    const auto address = std::uint64_t(motion) + body::body::transform;
    const auto transform = fields.view(address, row_bytes);
    if (transform.empty() || (address & 15)) return Result::inputs;
    const std::array writes{Range{saved,4}, Range{local,row_bytes}, Range{a.matrix,matrix_words * 4}};
    if (!owner.unwatched(owner.receipts, local, high - local)) return Result::writes;
    std::optional<Window> access;
    if (placement) {
        // The enclosing placement lease owns this entire stack. Recheck
        // the range, including unused local bytes, against the same journal.
        const Range range{local, high - local};
        access.emplace(owner.bank, range, owner.serial, std::array{owner.receipts, placement->journal},
                       Window::WithinCall{placement->lease});
    } else {
        access.emplace(owner.bank, writes, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    }
    auto &window = *access;
    if (!window) return Result::writes;

    // No callback or further access can fail after all three disjoint
    // extents are pinned. The original CALL word is already in place.
    const auto rows = load<std::array<Word, 16>>(transform);
    const auto bytes = std::as_bytes(std::span(rows));
    if (!window.store(saved, std::as_bytes(std::span(&s.gp[5], 1)))) std::terminate();
    std::array<Word, matrix_words> output{scale};
    for (unsigned i = 0; i < body::rows; ++i) {
        // The checked owner publishes the low and high halves separately.
        if (!window.store(local + 16 * i, bytes.subspan(16 * i, 8)) ||
            !window.store(local + 16 * i + 8, bytes.subspan(16 * i + 8, 8))) std::terminate();
        for (unsigned j = 0; j < body::columns; ++j) output[1 + 3*i + j] = rows[4*i + j];
    }
    if (!window.store_words(a.matrix, output)) std::terminate();

    s.gp[0] = Word(address);
    s.gp[2] = flags >> body::model::offset_bit;
    s.flags.logic(s.gp[2] & 1u, 1);
    s.gp[4] += 4;
    s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(output.back())));
    s.fp.status = s.fp.word();
    owner.cursor = 0x1d8c7e;
    native_body_matrix_detail::coverage().fetch_or(1ull << native_body_matrix_detail::plain,
                                                   std::memory_order_relaxed);
    if (stats) stats->stores += window.writes();
    return Result::done;
}

template<class World> class Scope {
    const Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const std::optional<Placement> placement_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *pc, Arguments args) {
        return static_cast<const Scope *>(p)->invoke(s, pc, args);
    }};
    bool invoke(State &s, Word *cursor, Arguments a) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        if ((a.site != marker && a.site != row) || owner_.cursor != a.site ||
            !native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = plain(owner_, s, a, placement_, stats);
        if (stats) {
            switch (result) {
            case Result::inputs: ++stats->inputs; break;
            case Result::offset: ++stats->offset; break;
            case Result::writes: ++stats->writes; break;
            case Result::done:
                ++stats->direct;
                if (placement_) ++stats->presented;
                if (a.site == marker) ++stats->marker;
                else ++stats->row;
                break;
            }
        }
        return result == Result::done;
#else
        return false;
#endif
    }
public:
    Scope(const Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
          const World &world, SourcePhysicsFactoryFloatingPoint fp, std::optional<Placement> placement = {})
        : owner_(owner), services_(services), world_(world), placement_(placement) {
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_body_matrix
