#include "halo2/native_campaign_cinematic_clone_connected_refresh_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "rendering/native_observed_object_hierarchy_root.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;

} // namespace

bool native_campaign_clone_connected_refresh_owner_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0xbb802u || call.target != 0xc0f60u || call.tail)
        return false;
    const auto sp = abi.gp[esp];
    const auto object = abi.gp[esi];
    if (sp < 0x18u || sp > none - 0x1e4u || object == none || abi.active_mmx ||
        r(memory, sp, 4u) != 0xbb807u || r(memory, sp + 0x1e4u, 4u) != 0x13f059u ||
        r(memory, sp + 4u, 4u) != object || r(memory, sp + 8u, 4u) != 0u ||
        r(memory, sp + 12u, 4u) != 1u || r(memory, sp + 16u, 4u) != 0u || r(memory, sp + 20u, 4u) != 0u)
        return false;

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    auto birth = [](Frame &active) {
        native_observed_object_hierarchy_root::run<false>(active, 0xc0fb5u);
    };
    auto pending = [](Frame &) {
        throw std::runtime_error("Cinematic clone connected refresh reached an unqualified attachment or child service");
    };
    try {
        native_object_subtree_detail::run_observed_attachment_refresh<false>(
            frame, birth, pending, pending, pending, pending);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2
