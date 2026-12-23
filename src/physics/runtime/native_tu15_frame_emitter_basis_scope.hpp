#pragma once
#include "physics/runtime/native_tu15_frame_emitter_basis.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix.hpp"
#include "rendering/renderer/native_tu15_rotation_product.hpp"
#include <cstdio>

namespace halo2::native_frame_emitter_basis {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using native_frame_inputs::load;
using native_frame_inputs::Bytes;
namespace euler = native_effect_particle_frame_euler_angles_to_rotation_matrix_detail;
namespace product = native_rotation_product_detail;
using Matrix = std::array<Word, product::logic::words>;
static_assert(sizeof(Matrix) == 36 && euler::logic::kFrameSize == 12);
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, euler{}, product{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame emitter basis: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu writes=%llu euler=%llu product=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, euler, product, stores);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_EMITTER_BASIS", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_PARTICLE_EMITTER_ORIENTATION", "HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER",
                "HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX",
                "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX",
                "HALO2_REFERENCE_ROTATION_PRODUCT", "HALO2_VERIFY_ROTATION_PRODUCT",
                "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

enum class Result { done, inputs, writes };
inline bool overlaps_cursor(const Owner &owner, Bytes region) {
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const std::less<const std::byte *> before;
    return before(region.data(), cursor.data() + cursor.size()) &&
           before(cursor.data(), region.data() + region.size());
}
inline void store(Window &window, Word address, Word value) {
    if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
}

// 1458A0 overwrites all three arguments with rounded trigonometric
// values. Use host words for the six loads of the original angles and
// all subsequent reloads. Each spill still reaches the original stack.
struct Scratch {
    Window &window;
    Word base;
    std::array<Word, 7> words;
    Word load32(euler::Access, Word at) const { return words[(at - base) / 4]; }
    void store32(euler::Access, Word at, Word value) {
        if (at - base < sizeof(words)) words[(at - base) / 4] = value;
        store(window, at, value);
    }
};
struct EulerFrame : euler::Adapter<State> {
    using Adapter::Adapter;
    void finish() {
        gp[4] = flags.plus(gp[4], 12, 4) + 16;
        publish(0x1459a0);
    }
};
inline Result evaluate(const Owner &owner, State &s, Angles a, Counts *stats) {
    const Word sp = s.gp[4];
    // 250780 reserves 4C and saves EBX and ESI. 250911 pushes
    // zero, pitch and roll. The correction matrix is at EBP-3C.
    if (sp < 12 || sp - 12 < owner.low || std::uint64_t(sp) + 0x64 != s.gp[5] ||
        s.gp[5] > owner.high || a.output != sp + 0x28 || a.output != s.gp[0] ||
        a.roll != s.gp[2]) return Result::inputs;
    const auto stack = owner.bank.try_read_view(sp - 12, 0x70);
    if (!stack || overlaps_cursor(owner, *stack) ||
        load<std::array<Word, 3>>(*stack, 16) != std::array<Word, 3>{a.roll, a.pitch, 0})
        return Result::inputs;
    if (!owner.unwatched(owner.receipts, sp - 12, 0x70)) return Result::writes;
    const std::array ranges{Range{sp-12, 12}, Range{sp+4, 12}, Range{a.output, 36}};
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return Result::writes;
    Scratch scratch{window, sp - 12, {0, 0, 0, 0, a.roll, a.pitch, 0}};
    EulerFrame frame(s, &owner.cursor, nullptr);
    frame.load();
    s.fp.status = s.fp.word();
    const auto outcome = euler::logic::effect_particle_frame_euler_angles_to_rotation_matrix::run(scratch, frame);
    s.fp.status = s.fp.word();
    euler::coverage().fetch_or(1ull << unsigned(outcome), std::memory_order_relaxed);
    if (stats) stats->stores += window.writes();
    return Result::done;
}

// 250937 always aliases its output with the left factor. A competing
// right-factor alias, a descending REP or a changed emitter keeps the
// checked owner. The nine right words come from the current frame,
// after 1458A0 and both intervening caller reads.
inline Result evaluate(const Owner &owner, State &s, Product a, Counts *stats) {
    const Word sp = s.gp[4];
    if (sp < 48 || sp - 48 < owner.low || std::uint64_t(sp) + 0x58 != s.gp[5] ||
        s.gp[5] > owner.high || a.right != sp + 0x1c || a.right != s.gp[1] ||
        a.left != a.output || a.output != s.gp[0] || a.left != s.gp[2] ||
        std::uint64_t(a.output) + sizeof(Matrix) > (1ull << 32)) return Result::inputs;
    const auto stack = owner.bank.try_read_view(sp - 48, 0x88);
    if (!stack || overlaps_cursor(owner, *stack)) return Result::inputs;
    const auto emitter = native_frame_inputs::Inputs{owner.bank, *stack}.view(a.output, sizeof(Matrix));
    if (emitter.empty() || overlaps_cursor(owner, emitter)) return Result::inputs;
    if (!owner.unwatched(owner.receipts, sp - 48, 52) ||
        !owner.unwatched(owner.receipts, a.output, sizeof(Matrix))) return Result::writes;
    const std::array ranges{Range{sp-48, 48}, Range{a.output, 36}};
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return Result::writes;

    const auto left = load<Matrix>(emitter);
    const auto right = load<Matrix>(*stack, 48 + 0x1c);
    store(window, sp - 40, s.gp[3]);
    store(window, sp - 44, s.gp[6]);
    store(window, sp - 48, s.gp[7]);
    if (!window.store_words(sp - 36, left)) std::terminate(); // REP MOVSD

    // Reuse the exact per-element term order and MOVSS, MULSS, ADDSS
    // operand order. Both the final product and sum survive in XMM.
    Word term{}, sum{};
    for (const auto &element : product::logic::elements) {
        for (unsigned i = 0; i < 3; ++i) {
            const auto t = element.terms[i];
            term = product::logic::sse::multiply((t.left_first ? left : right)[t.first / 4],
                                                  (t.left_first ? right : left)[t.second / 4]);
            sum = i ? product::logic::sse::add(sum, term) : term;
        }
        store(window, a.output + element.out, sum);
    }
    s.xmm[0] = product::lane0(sum);
    s.xmm[1] = product::lane0(term);
    s.gp[1] = 0;
    s.gp[2] = sp - 36;
    s.gp[4] = s.flags.plus(sp - 36, 36, 4) + 4;
    s.fp.status = s.fp.word();
    owner.cursor = 0x145b64;
    product::coverage().fetch_or(1ull << product::left_aliased, std::memory_order_relaxed);
    if (stats) stats->stores += window.writes();
    return Result::done;
}

template<class World> class Scope {
    const Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *p, State &s, Word *pc, Angles a) {
            return static_cast<const Scope *>(p)->invoke(s, pc, a);
        },
        [](const void *p, State &s, Word *pc, Product a) {
            return static_cast<const Scope *>(p)->invoke(s, pc, a);
        }};
    template<class Input>
    bool invoke(State &s, Word *cursor, Input a) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        constexpr bool rotation = std::is_same_v<Input, Product>;
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (owner_.cursor != (rotation ? compose : angles) ||
            !native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            s.fp.top > 7 || (s.other_flags & 0x8d5u) || (rotation && (s.other_flags & 0x400u))) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = evaluate(owner_, s, a, stats);
        if (stats) {
            switch (result) {
            case Result::inputs: ++stats->inputs; break;
            case Result::writes: ++stats->writes; break;
            case Result::done:
                ++stats->direct;
                if (rotation) ++stats->product;
                else ++stats->euler;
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
          const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_emitter_basis
