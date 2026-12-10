#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include "physics/runtime/native_tu15_page_retire_abi.hpp"
#include "platform/native_tu15_physical_protection_abi.hpp"

namespace halo2::native_campaign_checkpoint_resource_retire_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word record_pool = 0x4f2d24u;
inline constexpr Word physical_head = 0x4f2d2cu;
inline constexpr Word partition = 0x4f2d34u;

inline bool unassociated(const Frame &s) {
    const auto datum = r(s.memory, s.gp[4] + 4u, 4u);
    const auto pool = r(s.memory, record_pool, 4u);
    const auto rows = r(s.memory, pool + 0x44u, 4u);
    return !r(s.memory, rows + (datum & 0xffffu) * 40u + 0x10u, 4u);
}

inline void retire_unassociated(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x12fd10u, esp + 4u);
    s.push_word(0x12fd14u, ebx);
    s.at(0x12fd15u);
    eax = s.flags.logic(eax & 0xffffu, 4u);
    s.push_word(0x12fd1au, ebp);
    s.at(0x12fd1bu);
    ebp = eax * 5u;
    eax = s.read(0x12fd1eu, record_pool);
    s.push_word(0x12fd23u, esi);
    esi = s.read(0x12fd24u, eax + 0x44u);
    s.at(0x12fd27u);
    ebp = s.flags.shift(ebp, 3u, 4u);
    eax = s.read(0x12fd2au, esi + ebp + 0x10u);
    s.at(0x12fd2eu);
    esi = s.flags.plus(esi, ebp, 4u);
    s.at(0x12fd30u);
    ebx = s.flags.logic(0, 4u);
    s.at(0x12fd32u);
    s.flags.minus(eax, ebx, 4u);
    s.at(0x12fd34u);
    if (!s.flags.zf)
        throw std::runtime_error("Checkpoint record association changed during native retirement");
    eax = s.read(0x12fde9u, esp + 0x10u);
    edx = s.read(0x12fdedu, record_pool);
    s.push_word(0x12fdf3u, 0x12fdf8u);
    native_datum_delete_detail::run_source_abi(s);
    esi = s.pop_word(0x12fdf8u);
    ebp = s.pop_word(0x12fdf9u);
    ebx = s.pop_word(0x12fdfau);
    s.finish(0x12fdfbu, 0x14032eu, 4u);
}

inline void route_page_child(Frame &s, Word target, Word site, bool tail) {
    if (target == 0x12fd10u && site == 0x14032cu && !tail && unassociated(s)) {
        retire_unassociated(s);
        return;
    }
    if (target == 0x16e8a0u && tail) {
        native_datum_delete_detail::run_source_abi(s);
        return;
    }
    s.required(site, target, tail);
}

inline void retire_page(Frame &s, Word site, Word continuation) {
    const auto expected_sp = s.gp[4];
    s.push_word(site, continuation);
    const auto mark = [](Frame &frame, Word pc) { frame.at(pc); };
    if (!native_page_retire_detail::run(s, route_page_child, mark))
        throw std::runtime_error("Checkpoint staging requires its native page retirement owner");
    if (s.gp[4] != expected_sp)
        throw std::runtime_error("Checkpoint staging page retirement returned an unbalanced frame");
}

inline void protect_released_pages(Frame &s) {
    const auto expected_sp = s.gp[4];
    s.push_word(0x13004fu, 0x404u);
    s.push_word(0x130054u, s.gp[0]);
    s.push_word(0x130055u, s.gp[1]);
    s.push_word(0x130056u, 0x13005bu);
    const auto route = [](Frame &frame, Word target, Word site, bool tail) {
        frame.required(site, target, tail);
    };
    if (!native_physical_protection_detail::run(s, route) || s.gp[4] != expected_sp)
        throw std::runtime_error("Checkpoint staging protection returned an unbalanced frame");
}

inline void retire(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x130030u, esi - 0x24u);
    ecx = s.read(0x130033u, record_pool);
    edx = s.read(0x130039u, ecx + 0x44u);
    ecx = s.read(0x13003cu, esi - 0x1cu);
    s.push_word(0x13003fu, ebx);
    s.at(0x130040u);
    eax = s.flags.logic(eax & 0xffffu, 4u);
    s.push_word(0x130045u, edi);
    s.at(0x130046u);
    eax *= 5u;
    s.at(0x130049u);
    edi = edx + eax * 8u;
    eax = s.read(0x13004cu, esi - 0x18u);
    protect_released_pages(s);
    const auto status = s.read(0x13005bu, edi + 2u, 1u);
    w(s.memory, s.observe, 0x13005bu, edi + 2u, 1u, s.flags.logic(status & 0xfeu, 1u));
    eax = s.read(0x13005fu, esi - 4u);
    s.at(0x130062u);
    s.flags.logic(eax, 4u);
    ecx = s.read(0x130064u, esi - 8u);
    s.store(0x130067u, esi - 0x20u, 0u);
    s.at(0x13006eu);
    if (!s.flags.zf)
        s.store(0x130070u, eax + 0x1cu, ecx);
    s.at(0x130073u);
    s.flags.logic(ecx, 4u);
    s.at(0x130075u);
    if (!s.flags.zf) {
        edi = s.read(0x130077u, partition);
        s.store(0x13007du, ecx + 0x20u, eax);
        ebx = s.read(0x130080u, esi - 0x24u);
        retire_page(s, 0x130083u, 0x130088u);
        edi = s.pop_word(0x130088u);
        ebx = s.pop_word(0x130089u);
        s.finish(0x13008au, continuation);
    } else {
        ebx = s.read(0x13008bu, esi - 0x24u);
        edi = s.read(0x13008eu, partition);
        s.store(0x130094u, physical_head, eax);
        retire_page(s, 0x130099u, 0x13009eu);
        edi = s.pop_word(0x13009eu);
        ebx = s.pop_word(0x13009fu);
        s.finish(0x1300a0u, continuation);
    }
}
} // namespace halo2::native_campaign_checkpoint_resource_retire_tu15
