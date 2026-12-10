#include "halo2/native_campaign_cinematic_clone_bind_tu15.hpp"

#include "halo2/native_campaign_cinematic_clone_attachment_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_basis_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_link_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_position_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_wake_tu15.hpp"
#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "gameplay/objects/native_tu15_object_body_source_frame.hpp"
#include "gameplay/objects/native_tu15_placement_request.hpp"

#include <stdexcept>

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

void call_required(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    Word site, Word target, Word stack_bytes) {
    const auto return_sp = abi.gp[4] + stack_bytes;
    services.required_owner(memory, {site, target, false}, abi, observe);
    if (abi.gp[4] != return_sp)
        throw std::runtime_error("Cinematic clone owner returned an unbalanced frame");
}
} // namespace

void native_campaign_clone_attach_unnamed_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (abi.gp[0] != 0u && abi.gp[0] != 0xffffffffu)
        throw std::runtime_error("Cinematic clone named child marker requires the native BB300 owner");
    if (!services.required_owner)
        throw std::runtime_error("Cinematic clone attachment requires native world owners");

    if (native_campaign_clone_attachment_markers_tu15(memory, abi, fp, services, observe) !=
        NativeCampaignCloneMarkerStageTu15::pose_basis_pending)
        throw std::runtime_error("Cinematic clone attachment left the unnamed marker route");

    using Result = NativeCampaignCloneBasisStageTu15;
    using Space = NativeCampaignCloneBasisSpaceTu15;
    if (native_campaign_clone_attachment_basis_tu15(memory, abi, fp, services, observe) == Result::perpendicular_pending)
        native_campaign_clone_attachment_perpendicular_tu15(Space::world_pose, memory, abi, fp, services, observe);
    native_campaign_clone_attachment_position_tu15(memory, abi, fp, services, observe);
    if (native_campaign_clone_attachment_link_tu15(memory, abi, fp, services, observe) ==
        NativeCampaignCloneLinkStageTu15::local_basis_pending) {
        if (native_campaign_clone_attachment_local_basis_tu15(memory, abi, fp, services, observe) == Result::perpendicular_pending)
            native_campaign_clone_attachment_perpendicular_tu15(Space::parent_node_pose, memory, abi, fp, services, observe);
        native_campaign_clone_attachment_local_position_tu15(memory, abi, fp, services, observe);
        native_campaign_clone_attachment_wake_tu15(memory, abi, fp, services, observe);

        call_required(memory, abi, services, observe, 0xbb808u, 0xbf050u, 8u);
        native_campaign_clone_attachment_after_refresh_tu15(memory, abi, fp, services, observe);
    }
    native_campaign_clone_attachment_finish_tu15(memory, abi, fp, services, observe);
}

void native_campaign_clone_birth_call_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (abi.gp[0] == UINT32_MAX || abi.gp[4] > UINT32_MAX - 0xf4u || abi.gp[4] < 0x30u ||
        (abi.eflags & 0x400u) || abi.active_mmx)
        throw std::runtime_error("Cinematic clone placement requires its original selected request frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        auto &gp = frame.gp;
        gp[7] = frame.read(0x13f020u, gp[4] + 0xecu);
        if (gp[7] == UINT32_MAX)
            throw std::runtime_error("Cinematic clone placement requires its selected parent");
        frame.push_word(0x13f027u, 0u);
        frame.push_word(0x13f029u, gp[7]);
        frame.push_word(0x13f02au, gp[0]);
        frame.at(0x13f02bu);
        gp[6] = gp[4] + 0x30u;
        frame.push_word(0x13f02fu, 0x13f034u);
        native_tu15_placement_request::initialize(frame, [](auto &state) {
            native_object_body_detail::run_source_frame(state, [](const auto &) { return true; });
        });
        frame.at(0x13f034u);
        gp[1] = gp[6];
        frame.push_word(0x13f036u, gp[1]);
        frame.push_word(0x13f037u, 0x13f03cu);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
#else
    (void)memory;
    (void)abi;
    (void)fp;
    (void)services;
    (void)observe;
    throw std::runtime_error("Exact native clone placement requires the x86 backend");
#endif
}

bool native_campaign_clone_selected_unnamed_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (!services.required_owner || abi.gp[4] > UINT32_MAX - 0xf4u)
        throw std::runtime_error("Cinematic clone requires the original request and native world owners");
    const auto marker = r(memory, abi.gp[4] + 0xf4u, 4u);
    if (marker && marker != UINT32_MAX)
        throw std::runtime_error("Cinematic clone named child marker requires the native BB300 owner");
    native_campaign_clone_birth_call_tu15(memory, abi, fp, services, observe);
    call_required(memory, abi, services, observe, 0x13f037u, 0xb9b70u, 8u);
    if (native_campaign_clone_after_birth_tu15(memory, abi, fp, services, observe) ==
        NativeCampaignCloneBirthStageTu15::allocation_failed)
        return false;
    native_campaign_clone_attach_unnamed_tu15(memory, abi, fp, services, observe);
    native_campaign_clone_scale_call_tu15(memory, abi, fp, services, observe);
    native_campaign_clone_scale_owner_tu15(memory, abi, fp, services, observe);
    native_campaign_clone_finish_tu15(memory, abi, fp, services, observe);
    return true;
}

bool native_campaign_clone_weapon_unnamed_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    NativeCampaignCinematicCloneSource source, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    constexpr unsigned eax = 0, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;
    constexpr Word none = UINT32_MAX;
    const auto entry_sp = abi.gp[esp];
    if (entry_sp < 0x118u || entry_sp > none - 16u || abi.active_mmx || (abi.eflags & 0x400u))
        throw std::runtime_error("Cinematic clone requires its original three-operand caller frame");

    bool selected = false;
    {
        FpScope controls(abi.floating_point.value_or(fp));
        Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        frame.load(abi);
        try {
            auto &g = frame.gp;
            const auto parent = frame.read(0x13ed30u, entry_sp + 4u);
            g[eax] = parent;
            if (parent != none) {
                const auto parent_marker = r(memory, entry_sp + 8u, 4u);
                const auto child_marker = r(memory, entry_sp + 12u, 4u);
                if (child_marker && child_marker != none)
                    throw std::runtime_error("Cinematic clone named child marker requires the native BB300 owner");
                const auto request = native_campaign_cinematic_clone_weapon_request_tu15(memory,
                    source, parent, parent_marker, child_marker);
                if (request && !services.required_owner)
                    throw std::runtime_error("Cinematic clone requires native World owners for its selected weapon");
                g[eax] = request ? request->definition : none;
                selected = request.has_value();
            }
            frame.at(0x13ed34u);
            g[esp] = frame.flags.minus(g[esp], 0xd8u, 4u);
            if (parent != none) {
                // Selection uses the typed native owner. The retained part of
                // 13ED30's frame carries the callee-saved GP state and inputs
                // into the original placement and final return.
                frame.push_word(0x13ed43u, g[edi]);
                frame.store(0x13ed4cu, g[esp] + 4u, 0u);
                frame.push_word(0x13ed56u, g[esi]);
                frame.push_word(0x13ed6cu, g[ebx]);
                frame.push_word(0x13ed6du, g[ebp]);
            } else {
                frame.at(0x13f06eu);
                g[esp] = frame.flags.plus(g[esp], 0xd8u, 4u);
                frame.finish(0x13f074u, r(memory, entry_sp, 4u), 12u);
            }
            abi = frame.save();
            if (parent == none) return false;
        } catch (...) {
            abi = frame.save();
            throw;
        }
    }
    if (!selected) {
        native_campaign_clone_finish_tu15(memory, abi, fp, services, observe);
        return false;
    }
    return native_campaign_clone_selected_unnamed_tu15(memory, abi, fp, services, observe);
}

} // namespace halo2
