#include "halo2/native_campaign_cinematic_clone_active_cluster_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "physics/runtime/native_tu15_object_activate.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;

void activate_without_component(Frame &frame, Word target, Word site) {
    if (target != 0x1cc3f0u || site != 0xb930bu)
        throw std::runtime_error("Cinematic clone activation reached an unqualified owner");
    auto &g = frame.gp;
    g[edx] = frame.read(0x1cc3f0u, 0x4ecbd0u);
    g[edx] = frame.read(0x1cc3f6u, g[edx] + 0x44u);
    frame.at(0x1cc3f9u);
    g[eax] = g[ecx];
    frame.at(0x1cc3fbu);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    frame.at(0x1cc400u);
    g[eax] *= 3u;
    g[eax] = frame.read(0x1cc403u, g[edx] + g[eax] * 4u + 8u);
    g[eax] = frame.read(0x1cc407u, g[eax] + 0xb4u);
    frame.at(0x1cc40du);
    frame.flags.minus(g[eax], none, 4u);
    frame.at(0x1cc410u);
    if (!frame.flags.zf)
        throw std::runtime_error("Cinematic clone activation reached a populated physics component");
    frame.finish(0x1cc439u, 0xb9310u);
}
} // namespace

bool native_campaign_clone_active_cluster_owner_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0xbb861u || call.target != 0xb92c0u || call.tail)
        return false;
    const auto sp = abi.gp[esp];
    const auto root = abi.gp[edi];
    if (sp < 0x10u || sp > none - 0x1d0u || abi.active_mmx || root == none ||
        r(memory, sp, 4u) != 0xbb866u || r(memory, sp + 0x1d0u, 4u) != 0x13f059u)
        return false;

    const auto pool = r(memory, 0x4ecbd0u, 4u);
    const auto header = r(memory, pool + 0x44u, 4u) + (root & 0xffffu) * 12u;
    const auto cluster = r(memory, header + 4u, 2u);
    if ((r(memory, header + 2u, 1u) & native_object_activate::active) || cluster >= 512u ||
        r(memory, header + 3u, 1u) != 0u)
        return false;
    const auto game = r(memory, 0x4f3218u, 4u);
    const auto root_body = r(memory, header + 8u, 4u);
    if (!game || !(r(memory, game + 0x11b8u + (cluster >> 5u) * 4u, 4u) & (1u << (cluster & 31u))) ||
        !root_body || r(memory, root_body + 0x14u, 4u) != none || r(memory, root_body + 0xb4u, 4u) != none)
        return false;

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    auto notify = activate_without_component;
    try {
        using namespace native_object_activate_detail;
        ObjectActivate activate(frame, services.instruction_cursor.position,
            static_cast<Trace<Frame> *>(nullptr), notify);
        activate.load();
        activate.run();
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2
