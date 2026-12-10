#include "halo2/native_campaign_ai_behavior_score_92_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
constexpr Word entry = 0x1c4e80u, descriptor = 0x48b268u;
constexpr Word actor_pool = 0x5020c8u, target_pool = 0x50eef0u;
constexpr Word object_pool = 0x4ecbd0u, default_behavior = 0x47c1a4u, none = 0xffffffffu;

bool within_target_segment(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0x1c4f15u, esi + 0x368u);
    edx = s.read(0x1c4f1bu, target_pool);
    eax = s.read(0x1c4f21u, edx + 0x44u);
    s.at(0x1c4f24u); ecx = s.flags.logic(ecx & 0xffffu, 4);
    s.at(0x1c4f2au); ecx = s.flags.product(ecx, 0x3cu);
    s.flags.minus(s.read(0x1c4f2du, eax + ecx + 0x24u, 2), 1, 2);
    s.at(0x1c4f33u);
    if (s.flags.sf != s.flags.of) return false;

    s.xmm[0] = s.scalar(0x1c4f35u, esi + 0x388u);
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.scalar(0x1c4f3du, esi + 0x370u));
    s.at(0x1c4f45u); ecx = esi + 0x370u;
    s.store(0x1c4f4bu, esp + 0xcu, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x1c4f51u, esi + 0x38cu);
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.scalar(0x1c4f59u, ecx + 4u));
    s.store(0x1c4f5eu, esp + 0x10u, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x1c4f64u, esi + 0x390u);
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.scalar(0x1c4f6cu, ecx + 8u));
    s.store(0x1c4f71u, esp + 0x14u, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x1c4f77u, esi + 0x36cu);
    s.at(0x1c4f7fu); edx = esi + 0x238u;
    s.at(0x1c4f85u); eax = esp + 0xcu;
    s.store(0x1c4f89u, esp + 0x1cu, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.call(0x1c4f8fu, 0x1209c0u, 0x1c4f94u);
    s.at(0x1c4f94u); s.xmm[1] = s.xmm[0];
    s.xmm[0] = s.scalar(0x1c4f97u, esp + 0x1cu);
    s.at(0x1c4f9du); s.xmm[2] = s.xmm[0];
    s.at(0x1c4fa0u); s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
    s.at(0x1c4fa4u); s.flags.scalar_compare(s.xmm[2], s.xmm[1], false);
    s.at(0x1c4fa7u);
    return !s.flags.cf && !s.flags.zf;
}

bool needs_action(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.flags.minus(s.read(0x1c4ee4u, edi + 0x248u), none, 4);
    s.at(0x1c4eebu);
    if (s.flags.zf) {
        s.flags.minus(s.read(0x1c4ef1u, edi + 0x12cu), none, 4);
        s.at(0x1c4ef8u);
        if (s.flags.zf) {
            s.set(0, s.read(0x1c4efeu, esi + 0x358u, 2), 2);
            s.at(0x1c4f05u); s.flags.minus(eax, 2, 2);
            s.at(0x1c4f09u);
            bool check_segment = s.flags.zf;
            if (!check_segment) {
                s.at(0x1c4f0bu); s.flags.minus(eax, 4, 2);
                s.at(0x1c4f0fu); check_segment = s.flags.zf;
            }
            if (check_segment && within_target_segment(s)) return true;
            s.xmm[0] = s.scalar(0x1c4fa9u, 0x46a178u);
            const auto vitality = s.scalar(0x1c4fb1u, edi + 0xecu);
            s.flags.scalar_compare(s.xmm[0], vitality, false);
            s.at(0x1c4fb8u);
            if (!s.flags.cf && !s.flags.zf) return true;
        }
    }

    s.flags.minus(s.read(0x1c4fbau, esi + 0x358u, 2), 2, 2);
    s.at(0x1c4fc2u);
    if (!s.flags.zf) return false;
    eax = s.read(0x1c4fc4u, esi + 0x360u);
    s.push_word(0x1c4fcau, none);
    s.call(0x1c4fccu, 0xbcdf0u, 0x1c4fd1u, 4);
    s.at(0x1c4fd1u); s.flags.logic(eax, 4);
    s.at(0x1c4fd3u);
    if (s.flags.zf) return false;
    eax = s.read(0x1c4fd5u, eax + 0x14u);
    s.flags.minus(eax, s.read(0x1c4fd8u, esi + 0x18u), 4);
    s.at(0x1c4fdbu);
    if (s.flags.zf) return true;
    s.at(0x1c4fddu); s.flags.minus(eax, ebx, 4);
    s.at(0x1c4fdfu);
    return s.flags.zf;
}

void check_tracked_object(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ebx = s.read(0x1c4eafu, esi + 0x26cu);
    s.at(0x1c4eb5u); s.flags.minus(ebx, none, 4);
    s.at(0x1c4eb8u);
    if (s.flags.zf) return;
    s.set(0, s.read(0x1c4ebeu, esi + 0x269u, 1), 1);
    s.at(0x1c4ec4u); s.flags.logic(eax, 1);
    s.at(0x1c4ec6u);
    if (!s.flags.zf) return;
    edx = s.read(0x1c4eccu, object_pool);
    s.at(0x1c4ed2u); eax = ebx;
    s.at(0x1c4ed4u); eax = s.flags.logic(eax & 0xffffu, 4);
    s.at(0x1c4ed9u); ecx = eax * 3u;
    eax = s.read(0x1c4edcu, edx + 0x44u);
    s.push_word(0x1c4edfu, edi);
    edi = s.read(0x1c4ee0u, eax + ecx * 4u + 8u);
    if (needs_action(s)) {
        ecx = s.read(0x1c4fe1u, esi + 0x18u);
        s.push_word(0x1c4fe4u, ecx);
        s.at(0x1c4fe5u); ecx = 0x1du;
        s.call(0x1c4feau, 0xe8e10u, 0x1c4fefu, 4);
    }
    edi = s.pop_word(0x1c4fefu);
}

void run_score(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(entry, actor_pool);
    ecx = s.read(0x1c4e85u, eax + 0x44u);
    s.at(0x1c4e88u); esp = s.flags.minus(esp, 0xcu, 4);
    s.push_word(0x1c4e8bu, esi);
    esi = s.read(0x1c4e8cu, esp + 0x14u);
    s.at(0x1c4e90u); esi = s.flags.logic(esi & 0xffffu, 4);
    s.at(0x1c4e96u); esi = s.flags.product(esi, 0x888u);
    eax = s.read(0x1c4e9cu, esi + ecx + 0x858u);
    s.at(0x1c4ea3u); esi = s.flags.plus(esi, ecx, 4);
    s.at(0x1c4ea5u); s.flags.minus(eax, none, 4);
    s.at(0x1c4ea8u);
    if (s.flags.zf) {
        s.push_word(0x1c4eaeu, ebx);
        check_tracked_object(s);
        ebx = s.pop_word(0x1c4ff0u);
    }
    s.set(0, s.read(0x1c4ff1u, default_behavior, 2), 2);
    esi = s.pop_word(0x1c4ff7u);
    s.at(0x1c4ff8u); esp = s.flags.plus(esp, 0xcu, 4);
    s.finish(0x1c4ffbu, 0x1b012bu, 8);
}
}

bool native_campaign_ai_behavior_score_92_tu15_try_run(SourcePhysicsContactMemory &memory,
    SourcePhysicsContactImage image, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint controls,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (image != SourcePhysicsContactImage::TitleUpdate15 || call.instruction != 0x1b0128u ||
        call.target != entry || call.tail || abi.gp[7] != descriptor)
        return false;

    FpScope scope(abi.floating_point.value_or(controls));
    Frame state(memory, observe, services, image);
    state.load(abi);
    try {
        run_score(state);
    } catch (...) {
        abi = state.save();
        throw;
    }
    abi = state.save();
    return true;
}
}
