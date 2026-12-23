#pragma once
#include <cstdio>
#include "audio/native_tu15_portal_selection_seed.hpp"

// The portal walk, sort and attenuation run in the original scene unit.
// The sort owns a comparator and can replace the working list. The gain
// conversion also returns through the live service ABI. Never keep a view
// into the caller's data across either operation.
namespace halo2::native_portal_selection_seed {
enum class Progress { reference, linked, sorted, converted, complete };

struct OutputCounts {
    std::uint64_t links{}, publications{}, resumed{}, declined{};
    ~OutputCounts() {
        if (links || publications || resumed || declined)
            std::fprintf(stderr, "Native portal output: links=%llu publications=%llu resumed=%llu declined=%llu\n",
                         (unsigned long long)links, (unsigned long long)publications,
                         (unsigned long long)resumed, (unsigned long long)declined);
    }
};
inline OutputCounts *output_counts() {
    static const bool active = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!active) return nullptr;
    thread_local OutputCounts counts;
    return &counts;
}

namespace detail {
using Word = std::uint32_t;
namespace step = physics_step_detail;

inline bool output_reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_AUDIO_PORTAL_OUTPUT");
        return value && *value;
    }();
    return walk_reference_enabled() || reference;
}

template<class State>
bool output_admitted(State &s, Word *&cursor) {
    return !s.active_mmx && s.fp.count <= 6 &&
           admitted(s, 0x19062a, 0x190a71, cursor, output_reference_enabled()) &&
           (!cursor || s.live_instruction_cursor() == s.instruction_cursor);
}

// Each frame has 64 slots. The original sort consumes the visited mask,
// an index vector and the gain vector. Optional output streams can alias
// one another, so emit each row before consulting the next index.
namespace output {
inline constexpr Word count = 0xd4;
inline constexpr Word indices = 0x238;
inline constexpr Word argument_indices = 0x44c, argument_gains = 0x450;
inline constexpr Word argument_previous = 0x454, argument_source = 0x458;
inline constexpr Word argument_count = 0x45c;
inline constexpr Word source_delta = 0x14, previous_delta = 0x1c, index_delta = 0x34;
inline constexpr Word no_gain = 0xc2800000u; // -64 dB
}

template<auto Log2E, auto Round, auto ExpMinusOne, auto Scale, auto Spill>
struct GainMath {
    // FRNDINT follows the current x87 control word. Keep both terms
    // extended through FSCALE, with a single binary32 spill at the end.
    template<class Stack, class WhileLoaded>
    static Word exponential(Stack &fp, WhileLoaded prepare) {
        std::uint16_t status{};
        fp.push(Log2E());
        fp.status &= ~0x200u;
        prepare();
        fp.st(1) = step::mul(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(fp.st(0));
        fp.st(0) = Round(fp.st(0), status);
        std::swap(fp.st(0), fp.st(1));
        fp.st(0) = ExpMinusOne(step::sub(fp.st(0), fp.st(1)), status);
        fp.push(1.L);
        fp.st(1) = step::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = Scale(fp.st(0), fp.st(1), status);
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        return Spill(fp.st(0), fp.status);
    }
};

template<class State, class Services, class Math>
struct Output : Walk<State> {
    using Walk<State>::state;
    using Walk<State>::position;
    using Walk<State>::read;
    using Walk<State>::write;
    using Walk<State>::scalar;
    using Walk<State>::scalar_bits;
    Services &services;

    Word local(Word site, Word offset) const { return read(site, state.gp[esp] + offset); }
    void save(Word site, Word offset, Word value) const { write(site, state.gp[esp] + offset, value); }

    void push(Word pc, Word value) const {
        position(pc);
        state.push(pc, value);
    }
    bool invoke(Word pc, Word target) {
        push(pc, pc + 5);
        services(state, target, pc);
        return output_admitted(state, this->cursor);
    }

    // The selection is a signed subscript into the original bitset.
    // Keep arithmetic shifts for negative sentinels.
    void test_slot(Word site) const {
        auto &g = state.gp;
        g[ecx] = g[edx] & 31;
        g[edi] = 1u << g[ecx];
        g[ecx] = state.flags.right(g[edx], 5, 4, true);
        state.flags.logic(local(site, layout::visited + 4 * g[ecx]) & g[edi], 4);
    }
    bool sort() {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[eax] = read(0x19072f, g[esi] + output::count);
        g[edx] = 0;
        flags.logic(g[eax], 4);
        while (std::bit_cast<std::int32_t>(g[edx]) < std::bit_cast<std::int32_t>(g[eax])) {
            test_slot(0x190751);
            save(0x190755, output::indices + 4 * g[edx], g[edx]);
            if (flags.zf) save(0x19075e, layout::gain + 4 * g[edx], scalar_bits(state.xmm[0]));
            ++g[edx];
            flags.minus(g[edx], g[eax], 4);
        }
        g[edx] = g[esp] + layout::gain;
        push(0x19076d, g[edx]);
        push(0x19076e, 0x18dc40); // original gain comparator
        g[ecx] = g[esp] + 0x34;
        push(0x190777, g[ecx]);
        g[ecx] = g[esp] + output::indices + 12;
        return invoke(0x19077f, 0x140910);
    }

    bool begin_rows() const {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[eax] = local(0x190784, output::argument_count);
        if (flags.logic(g[eax], 4)) write(0x19078f, g[eax], 0);
        g[eax] = read(0x190795, g[esi] + output::count);
        flags.minus(g[eax], 64, 4);
        save(0x19079e, 0x30, 0);
        if (flags.sf == flags.of) save(0x19080f, 0x20, 64);
        else {
            flags.logic(g[eax], 4);
            save(0x1907aa, 0x20, g[eax]);
            if (flags.zf || flags.sf != flags.of) return false;
        }
        g[ebx] = local(0x1907b4, output::argument_gains);
        g[ecx] = local(0x1907bb, output::argument_previous);
        g[eax] = local(0x1907c2, output::argument_indices);
        state.xmm[7] = scalar(0x1907c9, 0x46a180);
        state.xmm[4] = scalar(0x1907d1, 0x46a0d0);
        state.xmm[5] = scalar(0x1907d9, 0x46a0e4);
        state.xmm[6] = scalar(0x1907e1, 0x46a11c);
        g[ecx] = flags.minus(g[ecx], g[ebx], 4);
        g[ebp] = g[esp] + output::indices;
        save(0x1907f2, output::previous_delta, g[ecx]);
        g[ecx] = local(0x1907f6, output::argument_source);
        g[ebp] -= g[eax];
        g[eax] -= g[ebx];
        g[ecx] = flags.minus(g[ecx], g[ebx], 4);
        g[esi] = g[ebx];
        save(0x190805, output::index_delta, g[eax]);
        save(0x190809, output::source_delta, g[ecx]);
        return true;
    }

    bool above(__m128 left, __m128 right) const {
        state.flags.scalar_compare(left, right, false);
        return !state.flags.cf && !state.flags.zf;
    }
    void push_real(Word site, Word address) const {
        state.fp.push(step::ext(std::bit_cast<float>(read(site, address))));
        state.fp.status &= ~0x200u;
    }
    void multiply(Word site, Word address) const {
        const auto scale = std::bit_cast<float>(read(site, address));
        state.fp.st(0) = step::mul(state.fp.st(0), step::ext(scale));
    }
    void normalize_gain() const {
        using namespace layout;
        auto &g = state.gp;
        auto &x = state.xmm;
        auto &flags = state.flags;
        g[ecx] = local(0x190853, structure_argument);
        g[edi] = read(0x19085a, g[ecx] + structure_portal_parameters);
        g[eax] = flags.product(g[edx], parameter_bytes);
        x[0] = scalar(0x190865, g[eax] + g[edi] + parameter_gain);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        if (!above(x[0], x[7])) x[0] = x[7];
        x[2] = scalar(0x190877, g[esp] + gain + 4 * g[edx]);
        x[3] = _mm_setzero_ps();
        save(0x190880, 0x18, scalar_bits(x[0]));

        // Near-zero authored gains use a comparison instead of division.
        push_real(0x190886, g[esp] + 0x18);
        state.fp.st(0) = std::fabs(state.fp.st(0));
        push_real(0x19088c, 0x46a0ec);
        state.compare_and_pop(state.fp.st(1));
        state.fp.status &= ~0x200u;
        state.fp.pop();
        if (!flags.cf && !flags.zf) {
            x[2] = above(x[0], x[2]) ? x[4] : _mm_setzero_ps();
        } else {
            x[1] = x[3];
            x[2] = _mm_sub_ss(x[2], x[0]);
            x[1] = _mm_sub_ss(x[1], x[0]);
            x[2] = _mm_div_ss(x[2], x[1]);
            if (above(x[3], x[2])) { x[2] = x[3]; return; }
            if (above(x[2], x[4])) { x[2] = x[4]; return; }
        }
        if (above(x[3], x[2])) x[2] = x[3];
        else if (above(x[2], x[4])) x[2] = x[4];
    }

    void attenuation() const {
        auto &g = state.gp;
        auto &x = state.xmm;
        auto &fp = state.fp;
        auto &flags = state.flags;
        x[1] = scalar(0x1908d7, 0x455b0c);
        save(0x1908df, 0x10, output::no_gain);
        x[0] = scalar(0x1908e7, g[esp] + 0x10);
        g[eax] = above(x[1], x[0]) || !above(x[0], x[3]) ? output::no_gain : flags.logic(0, 4);
        save(0x190900, 0x10, g[eax]);
        push_real(0x190904, g[esp] + 0x10);
        multiply(0x190908, 0x46a12c);
        save(0x19090e, 0x10, 0);
        const bool silent = above(x[1], scalar(0x190916, g[esp] + 0x10));
        multiply(0x19091b, 0x455b14);
        position(0x190937);
        save(0x190937, 0x2c, Math::exponential(fp, [] {}));
        fp.pop();

        g[eax] = silent ? output::no_gain : flags.logic(0, 4);
        save(0x190946, 0x10, g[eax]);
        push_real(0x19094a, g[esp] + 0x10);
        multiply(0x19094e, 0x46a12c);
        x[0] = _mm_mul_ss(x[2], x[2]);
        x[1] = x[0];
        multiply(0x19095e, 0x455b14);
        const Word endpoint = Math::exponential(fp, [&] {
            // Smoothstep in the original SSE order, without reassociating
            // the products or contracting them into a fused operation.
            x[0] = _mm_mul_ss(x[0], x[2]);
            x[1] = _mm_mul_ss(x[1], x[5]);
            x[0] = _mm_mul_ss(x[0], x[6]);
            x[1] = _mm_sub_ss(x[1], x[0]);
            above(x[3], x[1]);
        });
        save(0x19098d, 0x10, endpoint);
        fp.pop();
        if (!flags.cf && !flags.zf) x[1] = x[3];
        else if (above(x[1], x[4])) x[1] = x[4];
        x[2] = scalar(0x1909a0, g[esp] + 0x2c);
        x[0] = scalar(0x1909a6, g[esp] + 0x10);
        x[0] = _mm_sub_ss(x[0], x[2]);
        x[0] = _mm_mul_ss(x[0], x[1]);
        x[0] = _mm_add_ss(x[0], x[2]);
    }

    bool selected_row() {
        auto &g = state.gp;
        auto &flags = state.flags;
        flags.logic(g[ebx], 4);
        write(0x190842, g[eax], g[edx]);
        if (!flags.zf) {
            flags.minus(g[edx], ~0u, 4);
            if (flags.zf) write(0x1909c1, g[esi], output::no_gain);
            else {
                normalize_gain();
                attenuation();
                if (!invoke(0x1909b8, 0x220200)) return false;
                write(0x1909bd, g[esi], g[eax]);
            }
        }
        g[eax] = local(0x1909c7, output::argument_previous);
        if (flags.logic(g[eax], 4)) {
            g[eax] = local(0x1909d2, layout::previous_portal + 4 * g[edx]);
            g[ecx] = local(0x1909d9, output::previous_delta);
            write(0x1909dd, g[ecx] + g[esi], g[eax]);
        }
        g[eax] = local(0x1909e0, output::argument_source);
        if (flags.logic(g[eax], 4)) {
            g[edx] = local(0x1909eb, layout::source_portal + 4 * g[edx]);
            g[eax] = local(0x1909f2, output::source_delta);
            write(0x1909f6, g[eax] + g[esi], g[edx]);
        }
        g[eax] = local(0x1909f9, output::argument_count);
        if (flags.logic(g[eax], 4)) {
            const Word count = read(0x190a04, g[eax]);
            write(0x190a04, g[eax], flags.increment(count, 4, false));
        }
        return true;
    }

    bool absent_row() const {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[ecx] = local(0x190a08, output::argument_count);
        if (flags.logic(g[ecx], 4)) return false;
        flags.logic(g[ebx], 4);
        write(0x190a15, g[eax], ~0u);
        if (!flags.zf) write(0x190a1d, g[esi], output::no_gain);
        g[eax] = local(0x190a23, output::argument_previous);
        if (flags.logic(g[eax], 4)) {
            g[ecx] = local(0x190a2e, output::previous_delta);
            write(0x190a32, g[ecx] + g[esi], ~0u);
        }
        g[eax] = local(0x190a39, output::argument_source);
        if (flags.logic(g[eax], 4)) {
            g[edx] = local(0x190a44, output::source_delta);
            write(0x190a48, g[edx] + g[esi], ~0u);
        }
        return true;
    }

    Progress run() {
        auto &g = state.gp;
        auto &flags = state.flags;
        if (!sort()) return Progress::sorted;
        if (begin_rows()) {
            for (;;) {
                g[eax] = flags.plus(g[eax], g[esi], 4);
                g[edx] = read(0x190822, g[eax] + g[ebp]);
                test_slot(0x190836);
                if (flags.zf) {
                    if (!absent_row()) break;
                } else if (!selected_row()) return Progress::converted;
                g[eax] = local(0x190a4f, 0x30);
                g[ecx] = local(0x190a53, 0x20);
                ++g[eax];
                g[esi] += 4;
                flags.minus(g[eax], g[ecx], 4);
                save(0x190a5d, 0x30, g[eax]);
                if (flags.sf == flags.of) break;
                g[eax] = local(0x190819, output::index_delta);
            }
        }
        position(0x190a67); g[edi] = state.pop();
        position(0x190a68); g[esi] = state.pop();
        position(0x190a69); g[ebp] = state.pop();
        position(0x190a6a); g[ebx] = state.pop();
        g[esp] = flags.plus(g[esp], layout::frame_bytes, 4);
        position(0x190a71);
        state.pop();
        g[esp] += 36;
        return Progress::complete;
    }
};
} // namespace detail

template<class State, class Evaluate, class Resolve>
Progress evaluate_link(State &s, Evaluate evaluate, Resolve resolve) {
    std::uint32_t *cursor;
    if (!detail::output_admitted(s, cursor)) return Progress::reference;
    if (auto *counts = output_counts()) ++counts->links;
    detail::Frame<State> frame{s, cursor};
    auto &g = s.gp;
    g[0] = frame.read(0x19062a, g[4] + 0x440);
    g[2] = frame.read(0x190631, g[4] + layout::structure_argument);
    frame.position(0x190638);
    s.push(0x190638, 0x19063d);
    evaluate(s);
    if (!detail::output_admitted(s, frame.cursor)) return Progress::linked;
    g[2] = frame.read(0x19063d, g[4] + 0x444);
    g[1] = g[7];
    g[7] = frame.read(0x190646, g[4] + layout::structure_argument);
    g[0] = g[7];
    s.xmm[7] = s.xmm[0];
    frame.position(0x190652);
    s.push(0x190652, 0x190657);
    resolve(s);
    return Progress::complete;
}

template<class Math, class State, class Services>
Progress publish(State &s, Services services) {
    std::uint32_t *cursor;
    auto *counts = output_counts();
    if (!detail::output_admitted(s, cursor)) {
        if (counts) ++counts->declined;
        return Progress::reference;
    }
    const auto progress = detail::Output<State, Services, Math>{{{s, cursor}}, services}.run();
    if (counts) {
        if (progress == Progress::complete) ++counts->publications;
        else ++counts->resumed;
    }
    return progress;
}
} // namespace halo2::native_portal_selection_seed
