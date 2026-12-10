#pragma once

#include "campaign/native_campaign_bsp_trigger_point_tu15.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_campaign_bsp_trigger_named_point_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace point = native_campaign_bsp_trigger_point_tu15;

inline constexpr Word object_pool = 0x4ecbd0u;
inline constexpr Word tag_table = 0x4f0414u;
inline constexpr Word none = 0xffffffffu;

inline Word signed_word(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

inline bool resident_named_parent(const SourcePhysicsContactMemory &memory, Word volume) {
    const auto scenario = r(memory, point::scenario, 4u);
    if (!scenario || volume > 0x7fffu ||
        std::bit_cast<std::int32_t>(r(memory, scenario + 0x108u, 4u)) <= std::int32_t(volume))
        return false;
    const auto rows = r(memory, scenario + 0x10cu, 4u);
    if (!rows || rows > UINT32_MAX - (volume * point::trigger_stride + point::trigger_stride))
        return false;
    const auto name = r(memory, rows + volume * point::trigger_stride + 4u, 2u);
    const auto names = name < 0x280u ? r(memory, point::names, 4u) : 0u;
    if (!names)
        return false;
    const auto handle = r(memory, names + name * 4u, 4u);
    const auto pool = handle != none ? r(memory, object_pool, 4u) : 0u;
    const auto slot = handle & 0xffffu;
    if (!pool || slot >= r(memory, pool + 0x38u, 4u) || r(memory, pool + 0x24u, 4u) != 12u)
        return false;
    const auto headers = r(memory, pool + 0x44u, 4u);
    if (!headers)
        return false;
    const auto header = headers + slot * 12u;
    const auto salt = r(memory, header, 2u);
    const auto body = r(memory, header + 8u, 4u);
    if (!salt || salt != handle >> 16u || !body)
        return false;
    const auto tags = r(memory, tag_table, 4u);
    if (!tags)
        return false;
    const auto definition = r(memory, tags + (r(memory, body, 4u) & 0xffffu) * 16u + 8u, 4u);
    if (!definition)
        return false;
    const auto model = r(memory, definition + 0x38u, 4u);
    if (model == none)
        return true;
    const auto model_data = r(memory, tags + (model & 0xffffu) * 16u + 8u, 4u);
    if (!model_data)
        return false;
    const auto count = std::bit_cast<std::int32_t>(r(memory, model_data + 0x78u, 4u));
    if (count <= 0)
        return true;
    return count <= 0x8000 && r(memory, model_data + 0x7cu, 4u) &&
        std::bit_cast<std::int16_t>(std::uint16_t(r(memory, body + 0x116u, 2u))) > 0;
}

inline void find_model_node(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1708f0u);
    eax = flags.logic(none, 4u);
    flags.minus(ecx, none, 4u);
    if (!flags.zf) {
        edx = s.read(0x1708f8u, tag_table);
        ecx = flags.logic(ecx & 0xffffu, 4u);
        ecx = flags.shift(ecx, 4u, 4u);
        ecx = s.read(0x170907u, ecx + edx + 8u);
        s.push_word(0x17090bu, esi);
        esi = s.read(0x17090cu, ecx + 0x78u);
        edx = flags.logic(0u, 4u);
        flags.logic(esi, 4u);
        if (!flags.zf && !flags.sf) {
            ecx = s.read(0x170915u, ecx + 0x7cu);
            do {
                flags.minus(s.read(0x170918u, ecx), edi, 4u);
                if (flags.zf) {
                    eax = edx;
                    esi = s.pop_word(0x170928u);
                    s.finish(0x170929u, 0x11eb35u);
                    return;
                }
                edx = flags.increment(edx, 4u, false);
                ecx = flags.plus(ecx, 0x5cu, 4u);
                flags.minus(edx, esi, 4u);
            } while (flags.sf != flags.of);
            esi = s.pop_word(0x170924u);
            s.finish(0x170925u, 0x11eb35u);
            return;
        }
        esi = s.pop_word(0x170928u);
    }
    s.finish(0x170929u, 0x11eb35u);
}

inline void compose_parent_pose(Frame &s) {
    using Machine = native_tu15_leaves::Machine<decltype(s.flags)>;
    Machine machine{};
    machine.gp = s.gp;
    std::copy_n(s.xmm, 8u, machine.x);
    struct MatrixOperands {
        Frame &s;
        Machine &machine;
        void publish() {
            s.gp = machine.gp;
            std::copy_n(machine.x, 8u, s.xmm);
        }
        Word rd(Word pc, Word address, unsigned width) {
            publish();
            return s.read(pc, address, width);
        }
        __m128 half(Word pc, Word address, __m128 lanes, unsigned offset) {
            publish();
            s.at(pc);
            std::array<std::byte, 8> bytes{};
            s.memory.read(address, bytes);
            std::memcpy(reinterpret_cast<std::byte *>(&lanes) + offset, bytes.data(), bytes.size());
            return lanes;
        }
        void st(Word pc, Word address, unsigned width, std::uint64_t value) {
            publish();
            s.at(pc);
            w(s.memory, s.observe, pc, address, width, value);
        }
    } operands{s, machine};
    native_tu15_leaves::kernel_145560(operands, machine);
    operands.publish();
}

inline void construct_named_frame(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x11eab0u, esi);
    esi = eax;
    eax = s.read(0x11eab3u, point::scenario);
    esi = flags.product(esi, point::trigger_stride);
    s.push_word(0x11eabbu, edi);
    edi = s.read(0x11eabcu, eax + 0x10cu);
    s.set(0, s.read(0x11eac2u, esi + edi + 4u, 2u), 2u);
    esi = flags.plus(esi, edi, 4u);
    s.set(1, flags.logic(0u, 1u), 1u);
    flags.minus(eax, 0xffffu, 2u);
    flags.logic(eax & 0xffffu, 2u);
    flags.minus(eax, 0x280u, 2u);
    if (flags.sf == flags.of || (eax & 0x8000u))
        throw std::runtime_error("BSP trigger lost its authored named parent");
    edx = signed_word(eax);
    eax = s.read(0x11eaebu, point::names);
    eax = s.read(0x11eaf0u, eax + edx * 4u);
    flags.minus(eax, none, 4u);
    if (flags.zf)
        throw std::runtime_error("BSP trigger named object disappeared");
    ecx = s.read(0x11eafcu, object_pool);
    edx = s.read(0x11eb02u, ecx + 0x44u);
    edi = s.read(0x11eb05u, esi + 8u);
    eax = flags.logic(eax & 0xffffu, 4u);
    s.push_word(0x11eb0du, ebp);
    ebp = flags.shift(eax * 3u, 2u, 4u);
    eax = s.read(0x11eb14u, edx + ebp + 8u);
    ecx = s.read(0x11eb18u, eax);
    edx = s.read(0x11eb1au, tag_table);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    ecx = flags.shift(ecx, 4u, 4u);
    eax = s.read(0x11eb29u, ecx + edx + 8u);
    ecx = s.read(0x11eb2du, eax + 0x38u);
    s.push_word(0x11eb30u, 0x11eb35u);
    find_model_node(s);
    edi = eax;
    flags.minus(edi, none, 4u);
    if (flags.zf) {
        ebp = s.pop_word(0x11eb92u);
        edi = s.pop_word(0x11eb93u);
        s.set(0, flags.logic(0u, 1u), 1u);
        esi = s.pop_word(0x11eb96u);
        s.finish(0x11eb97u, 0x11ebb5u);
        return;
    }
    eax = esi + 0x18u;
    ecx = esi + 0xcu;
    esi = flags.plus(esi, 0x24u, 4u);
    edx = ebx;
    s.push_word(0x11eb47u, 0x11eb4cu);
    const auto *cursor = s.live_instruction_cursor();
    native_basis_matrix_detail::Basis<Frame> basis(s, cursor ? cursor->position : nullptr, nullptr);
    basis.load();
    basis.run();
    ecx = s.read(0x11eb4cu, object_pool);
    edx = s.read(0x11eb52u, ecx + 0x44u);
    ebp = s.read(0x11eb55u, edx + ebp + 8u);
    eax = signed_word(s.read(0x11eb59u, ebp + 0x116u, 2u));
    ecx = flags.product(signed_word(edi), 0x34u);
    eax = flags.plus(eax, ebp, 4u);
    s.push_word(0x11eb68u, ebx);
    ecx = flags.plus(ecx, eax, 4u);
    edx = ebx;
    s.push_word(0x11eb6du, 0x11eb72u);
    compose_parent_pose(s);
    ebp = s.pop_word(0x11eb72u);
    edi = s.pop_word(0x11eb73u);
    s.set(0, 1u, 1u);
    esi = s.pop_word(0x11eb76u);
    s.finish(0x11eb77u, 0x11ebb5u);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.instruction != point::call_site || call.target != point::entry || abi.active_mmx ||
        !native_basis_matrix_detail::backend || r(memory, abi.gp[4], 4u) != point::continuation ||
        !resident_named_parent(memory, abi.gp[0]))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        point::test_point(frame, construct_named_frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_bsp_trigger_named_point_tu15
