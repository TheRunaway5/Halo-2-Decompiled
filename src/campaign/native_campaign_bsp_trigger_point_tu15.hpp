#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_basis_matrix.hpp"

namespace halo2::native_campaign_bsp_trigger_point_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace sse = native_basis_matrix::sse;

inline constexpr Word entry = 0x11eba0u;
inline constexpr Word call_site = 0xd796bu;
inline constexpr Word continuation = 0xd7970u;
inline constexpr Word scenario = 0x4ecc20u;
inline constexpr Word names = 0x4eaba0u;
inline constexpr Word trigger_stride = 0x44u;

inline bool can_resolve_trigger(const SourcePhysicsContactMemory &memory, Word index) {
    const auto definition = r(memory, scenario, 4u);
    if (!definition || index > 0x7fffu ||
        std::bit_cast<std::int32_t>(r(memory, definition + 0x108u, 4u)) <= std::int32_t(index))
        return false;
    const auto rows = r(memory, definition + 0x10cu, 4u);
    if (!rows || rows > UINT32_MAX - (index * trigger_stride + trigger_stride))
        return false;
    const auto name = r(memory, rows + index * trigger_stride + 4u, 2u);
    if (name >= 0x280u)
        return true;
    const auto table = r(memory, names, 4u);
    return table && r(memory, table + name * 4u, 4u) == 0xffffffffu;
}

inline void construct_frame(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x11eab0u, esi);
    esi = eax;
    eax = s.read(0x11eab3u, scenario);
    esi = flags.product(esi, trigger_stride);
    s.push_word(0x11eabbu, edi);
    edi = s.read(0x11eabcu, eax + 0x10cu);
    s.set(0, s.read(0x11eac2u, esi + edi + 4u, 2u), 2u);
    esi = flags.plus(esi, edi, 4u);
    s.set(1, flags.logic(0u, 1u), 1u);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf) {
        eax = esi + 0x18u;
        ecx = esi + 0xcu;
        esi = flags.plus(esi, 0x24u, 4u);
        edx = ebx;
        s.push_word(0x11eb83u, 0x11eb88u);
        const auto *cursor = s.live_instruction_cursor();
        native_basis_matrix_detail::Basis<Frame> basis(s, cursor ? cursor->position : nullptr, nullptr);
        basis.load();
        basis.run();
        edi = s.pop_word(0x11eb88u);
        s.set(0, 1u, 1u);
        esi = s.pop_word(0x11eb8bu);
        s.finish(0x11eb8cu, 0x11ebb5u);
        return;
    }
    flags.logic(eax & 0xffffu, 2u);
    if (!flags.sf) {
        flags.minus(eax, 0x280u, 2u);
        if (flags.sf != flags.of) {
            edx = std::uint16_t(eax);
            eax = s.read(0x11eaebu, names);
            eax = s.read(0x11eaf0u, eax + edx * 4u);
            flags.minus(eax, 0xffffffffu, 4u);
            if (!flags.zf)
                throw std::runtime_error("The trigger's named node became live during BSP membership");
        }
    }
    edi = s.pop_word(0x11eb8du);
    s.set(0, ecx, 1u);
    esi = s.pop_word(0x11eb90u);
    s.finish(0x11eb91u, 0x11ebb5u);
}

inline bool parity_after_scalar_test(Frame &s, Word compare_site, Word ah_site, Word test_site,
    __m128 left, __m128 right) {
    s.at(compare_site);
    s.flags.scalar_compare(left, right, true);
    s.at(ah_site);
    s.set(0, s.flags.bits() | 2u, 1u, 8u);
    s.at(test_site);
    s.flags.logic((s.gp[0] >> 8u) & 0x44u, 1u);
    return s.flags.pf;
}

inline void project_point(Frame &s) {
    auto &x = s.xmm;
    const auto matrix = s.gp[4] + 0xcu;
    const auto point = s.gp[7];
    x[3] = s.scalar(0x11ebe3u, 0x46a0d0u);
    x[0] = s.scalar(0x11ebebu, point);
    x[1] = s.scalar(0x11ebefu, point + 4u);
    x[2] = s.scalar(0x11ebf4u, point + 8u);
    x[0] = sse::scalar(sse::subtract(sse::bits(x[0]), s.read(0x11ebf9u, matrix + 0x28u)));
    x[1] = sse::scalar(sse::subtract(sse::bits(x[1]), s.read(0x11ebffu, matrix + 0x2cu)));
    x[2] = sse::scalar(sse::subtract(sse::bits(x[2]), s.read(0x11ec05u, matrix + 0x30u)));
    if (parity_after_scalar_test(s, 0x11ec0bu, 0x11ec0eu, 0x11ec0fu, x[4], x[3])) {
        s.at(0x11ec14u);
        x[3] = sse::scalar(sse::divide(sse::bits(x[3]), sse::bits(x[4])));
        x[4] = sse::scalar(sse::multiply(sse::bits(x[3]), sse::bits(x[0])));
        x[0] = x[4];
        x[4] = sse::scalar(sse::multiply(sse::bits(x[3]), sse::bits(x[1])));
        x[3] = sse::scalar(sse::multiply(sse::bits(x[3]), sse::bits(x[2])));
        x[1] = x[4];
        x[2] = x[3];
    }
}

inline bool measure_open_bounds(Frame &s) {
    auto &x = s.xmm;
    auto &flags = s.flags;
    const auto esp = s.gp[4];
    const auto row = s.gp[6];
    const auto mul = [](auto a, auto b) { return sse::scalar(sse::multiply(sse::bits(a), sse::bits(b))); };
    const auto add = [](auto a, auto b) { return sse::scalar(sse::add(sse::bits(a), sse::bits(b))); };
    const auto compare = [&](Word site, auto a, auto b) {
        s.at(site);
        flags.scalar_compare(a, b, false);
    };

    // Keep the original interleave: COMISS on the first projection precedes
    // computation of the other two, whose scalar operations preserve CF/ZF.
    x[3] = s.scalar(0x11ec33u, esp + 0x18u);
    x[4] = s.scalar(0x11ec39u, esp + 0x14u);
    x[5] = s.scalar(0x11ec3fu, esp + 0x20u);
    x[4] = mul(x[4], x[1]);
    x[3] = mul(x[3], x[2]);
    x[3] = add(x[3], x[4]);
    x[4] = s.scalar(0x11ec51u, esp + 0x10u);
    x[5] = mul(x[5], x[1]);
    x[4] = mul(x[4], x[0]);
    x[3] = add(x[3], x[4]);
    compare(0x11ec63u, x[3], x[6]);
    x[4] = s.scalar(0x11ec66u, esp + 0x24u);
    x[4] = add(mul(x[4], x[2]), x[5]);
    x[5] = s.scalar(0x11ec74u, esp + 0x1cu);
    x[5] = mul(x[5], x[0]);
    x[4] = add(x[4], x[5]);
    x[5] = s.scalar(0x11ec82u, esp + 0x30u);
    x[5] = mul(x[5], x[2]);
    x[2] = s.scalar(0x11ec8cu, esp + 0x2cu);
    x[2] = mul(x[2], x[1]);
    x[1] = s.scalar(0x11ec96u, esp + 0x28u);
    x[5] = add(x[5], x[2]);
    x[1] = mul(x[1], x[0]);
    x[5] = add(x[5], x[1]);
    if (flags.cf || flags.zf)
        return false;
    compare(0x11ecaau, x[4], x[6]);
    if (flags.cf || flags.zf)
        return false;
    compare(0x11ecafu, x[5], x[6]);
    if (flags.cf || flags.zf)
        return false;
    constexpr std::array<Word, 3> loads{0x11ecb4u, 0x11ecbeu, 0x11ecc8u};
    constexpr std::array<Word, 3> tests{0x11ecb9u, 0x11ecc3u, 0x11eccdu};
    for (unsigned axis = 0; axis < loads.size(); ++axis) {
        x[0] = s.scalar(loads[axis], row + 0x30u + axis * 4u);
        compare(tests[axis], x[0], x[3u + axis]);
        if (flags.cf || flags.zf)
            return false;
    }
    return true;
}

inline void test_point(Frame &s, void (*build_frame)(Frame &) = construct_frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(entry);
    esp = flags.minus(esp, 0x38u, 4u);
    s.push_word(0x11eba3u, ebx);
    s.push_word(0x11eba4u, esi);
    ebx = esp + 0xcu;
    esi = eax;
    s.at(0x11ebabu);
    w(s.memory, s.observe, 0x11ebabu, esp + 0xbu, 1u, 0u);
    s.push_word(0x11ebb0u, 0x11ebb5u);
    build_frame(s);
    flags.logic(eax & 0xffu, 1u);
    bool inside = false;
    if (!flags.zf) {
        eax = s.read(0x11ebbdu, scenario);
        esi = flags.product(esi, trigger_stride);
        edx = s.read(0x11ebc5u, eax + 0x10cu);
        s.xmm[4] = s.scalar(0x11ebcbu, esp + 0xcu);
        s.xmm[6] = _mm_setzero_ps();
        esi = flags.plus(esi, edx, 4u);
        if (parity_after_scalar_test(s, 0x11ebd6u, 0x11ebd9u, 0x11ebdau, s.xmm[4], s.xmm[6])) {
            project_point(s);
            inside = measure_open_bounds(s);
        }
    }
    if (inside)
        s.set(0, 1u, 1u);
    else
        s.set(0, s.read(0x11ecd4u, esp + 0xbu, 1u), 1u);
    esi = s.pop_word(0x11ecd8u);
    ebx = s.pop_word(0x11ecd9u);
    s.at(0x11ecdau);
    esp = flags.plus(esp, 0x38u, 4u);
    s.finish(0x11ecddu, continuation);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.instruction != call_site || call.target != entry || abi.active_mmx ||
        !native_basis_matrix_detail::backend || r(memory, abi.gp[4], 4u) != continuation ||
        !can_resolve_trigger(memory, abi.gp[0]))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        test_point(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_bsp_trigger_point_tu15
