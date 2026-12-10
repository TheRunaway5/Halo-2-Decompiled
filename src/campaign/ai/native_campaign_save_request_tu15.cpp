#include "halo2/native_campaign_save_request_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"

#include <array>
#include <bit>

namespace halo2 {
namespace {
constexpr std::uint32_t request_mode = 0x47c904u;
constexpr std::uint32_t cooldown = 0x47c908u;
constexpr std::uint32_t request_tick = 0x47c90cu;
constexpr std::uint32_t safe_streak = 0x47c910u;
constexpr std::uint32_t game_clock = 0x51df54u;

struct RequestStores {
    std::uint32_t priority, mode, cooldown, tick, streak;
};

constexpr std::array request_stores{
    RequestStores{1u, 0x2b39a5u, 0x2b39acu, 0x2b39b4u, 0x2b39bau},
    RequestStores{2u, 0x2b3a05u, 0x2b3a0cu, 0x2b3a14u, 0x2b3a1au},
    RequestStores{3u, 0x2b3a45u, 0x2b3a4cu, 0x2b3a54u, 0x2b3a5au},
    RequestStores{4u, 0x2b60c5u, 0x2b60ccu, 0x2b60d4u, 0x2b60dau},
};
} // namespace

bool native_campaign_save_request_tu15(SourcePhysicsContactMemory &memory, NativeCampaignSaveRequestTu15 request,
    const SourcePhysicsContactRecordObserver &observe) {
    return native_campaign_publish_save_request_tu15(memory,request,observe).has_value();
}

std::optional<std::uint32_t> native_campaign_publish_save_request_tu15(SourcePhysicsContactMemory &memory,
    NativeCampaignSaveRequestTu15 request, const SourcePhysicsContactRecordObserver &observe,
    const std::function<void(std::uint32_t)> &instruction) {
    using namespace physics_step_detail;
    const auto &stores = request_stores.at(static_cast<std::size_t>(request));
    const auto at=[&](auto site){if(instruction)instruction(site);};
    at(stores.mode-0x15u);
    if (std::bit_cast<std::int32_t>(r(memory, request_mode, 4)) >= std::int32_t(stores.priority))
        return std::nullopt;
    at(stores.mode-6u);
    const auto clock = r(memory, game_clock, 4);
    at(stores.mode);
    w(memory, observe, stores.mode, request_mode, 4, stores.priority);
    at(stores.cooldown);
    w(memory, observe, stores.cooldown, cooldown, 4, 0u);
    at(stores.tick-3u);
    const auto now = r(memory, clock + 8u, 4);
    at(stores.tick);
    w(memory, observe, stores.tick, request_tick, 4, now);
    at(stores.streak);
    w(memory, observe, stores.streak, safe_streak, 2, 0u);
    return now;
}

void native_campaign_cancel_save_request_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    physics_step_detail::w(memory, observe, 0x2b39d6u, request_mode, 4, 0u);
}

} // namespace halo2
