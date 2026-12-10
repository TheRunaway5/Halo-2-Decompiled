#include "halo2/native_campaign_cinematic_clone_connected_refresh_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;

void read_deleting_ancestor(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0xbbd10u, 0x4ecbd0u);
    frame.push_word(0xbbd15u, g[esi]);
    g[esi] = frame.read(0xbbd16u, g[eax] + 0x44u);
    frame.at(0xbbd19u);
    frame.set(eax, 1u, 1u);
    for (;;) {
        frame.at(0xbbd20u);
        g[ecx] = frame.flags.logic(g[ecx] & 0xffffu, 4u);
        frame.at(0xbbd26u);
        g[ecx] *= 3u;
        const auto row = g[esi] + g[ecx] * 4u;
        const auto pending = frame.flags.logic(frame.read(0xbbd29u, row + 2u, 1u) & 0x10u, 1u);
        g[edx] = frame.read(0xbbd2eu, row + 8u);
        frame.at(0xbbd32u);
        g[ecx] = row;
        frame.at(0xbbd35u);
        if (pending)
            break;
        const auto blocked = frame.flags.logic(frame.read(0xbbd37u, g[edx] + 4u, 1u) & 1u, 1u);
        frame.at(0xbbd3au);
        if (blocked)
            break;
        g[ecx] = frame.read(0xbbd3cu, g[edx] + 0x14u);
        frame.at(0xbbd3fu);
        frame.flags.minus(g[ecx], none, 4u);
        frame.at(0xbbd42u);
        if (frame.flags.zf) {
            frame.at(0xbbd44u);
            frame.set(eax, frame.flags.logic(0u, 1u), 1u);
            break;
        }
    }
    g[esi] = frame.pop_word(0xbbd46u);
    frame.finish(0xbbd47u, 0xc0fb5u);
}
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
    auto birth = read_deleting_ancestor;
    auto pending = [](Frame &) {
        throw std::runtime_error("Cinematic clone connected refresh reached an unqualified attachment or child service");
    };
    try {
        using namespace native_object_subtree_detail;
        AttachmentRefreshBoundary refresh(frame, services.instruction_cursor.position,
            static_cast<Trace<Frame> *>(nullptr), birth, pending, pending, pending, pending);
        refresh.load();
        refresh.run();
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2
