#include "halo2/native_campaign_cinematic_clone_attachment_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_basis_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_bind_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_link_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_marker_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_position_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_wake_tu15.hpp"
#include "halo2/native_tu15_object_scale.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;
constexpr std::uint32_t stop = 0x3000000u;

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < hex.size(); index += 2u)
        bytes.push_back(std::byte(std::stoul(hex.substr(index, 2u), nullptr, 16)));
    return bytes;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    std::uint32_t base(std::uint32_t address, std::size_t width) const {
        auto region = banks.upper_bound(address);
        if (region == banks.begin())
            throw std::runtime_error("Unmapped cinematic attachment read at " + std::to_string(address));
        --region;
        if (std::uint64_t(address - region->first) + width > region->second.size())
            throw std::runtime_error("Cinematic attachment access escapes declared memory at " + std::to_string(address));
        return region->first;
    }

    void read(std::uint32_t address, std::span<std::byte> target) const override {
        const auto owner = base(address, target.size());
        std::copy_n(banks.at(owner).begin() + (address - owner), target.size(), target.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        const auto owner = base(address, bytes.size());
        std::ranges::copy(bytes, banks.at(owner).begin() + (address - owner));
    }
};

SourcePhysicsContactRecordStore store_from_original(const Json &event) {
    return {event.at("instruction"), event.at("address"), decode(event.at("before")), decode(event.at("written"))};
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2)
        throw std::runtime_error("Supply the physical clone attachment fixtures");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        const auto check = [&](bool condition, std::string_view aspect) {
            if (!condition)
                throw std::runtime_error(row.at("name").get<std::string>() + " differs in " + std::string(aspect));
        };
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = row.at("gp");
        abi.eflags = row.at("eflags");
        const auto &before = row.at("before_fp");
        const SourcePhysicsFactoryFloatingPoint fp{before[0], before[2]};
        abi.floating_point = fp;
        abi.x87_status = before[1];
        const auto seed = 0x6b000000u + row.at("id").get<unsigned>() * 37u;
        for (unsigned lane = 0; lane < abi.xmm.size(); ++lane)
            for (unsigned word = 0; word < abi.xmm[lane].size(); ++word)
                abi.xmm[lane][word] = seed + lane * 4u + word;
        for (const auto &live : row.at("live_x87")) {
            const auto value = decode(live);
            std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
        }
        const auto stack_bank = abi.gp[4] - 1024u;
        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto &store) { stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices services;
        const auto mode = row.at("mode").get<std::string>();
        const bool needs_basis = mode == "basis" || mode == "basis_perpendicular";
        const bool marker_return = mode == "marker_parent_return" || mode == "marker_child_return";
        unsigned markers = 0;
        struct ServicePending { std::uint32_t target; };
        services.required_owner = [&](auto &retained, const auto &call, auto &child, const auto &record) {
            if (call.target == 0xb9b70u) {
                check(call.instruction == 0x13f037u && !call.tail, "actual selected clone factory caller");
                throw ServicePending{call.target};
            }
            if (call.target == 0xbf050u) {
                check((call.instruction == 0xb959cu || call.instruction == 0xb9757u) && !call.tail,
                    "actual relocation or scale rebuild caller");
                throw ServicePending{call.target};
            }
            if (call.target == 0xbc380u) {
                check(call.instruction == 0xb9708u && !call.tail, "actual scale interpolation caller");
                throw ServicePending{call.target};
            }
            if (call.target == 0xc0f60u || call.target == 0x1496f0u) {
                const auto site = call.target == 0xc0f60u ? 0xbb802u : 0xbb894u;
                check(call.instruction == site && !call.tail, "actual wake or contact callback");
                throw ServicePending{call.target};
            }
            check(call.target == 0xbad60u && call.instruction == (markers ? 0xbaf7bu : 0xbaf69u),
                "actual ordered marker caller");
            check(native_campaign_clone_attachment_marker_owner_tu15(retained, call, child, services, record),
                "exact native marker frame admission");
            ++markers;
            if (marker_return && call.instruction + 5u == row.at("expected_stop"))
                throw ServicePending{call.instruction + 5u};
        };
        const auto check_reaches_rebuild = [&](auto relocate) {
            bool reached_rebuild = false;
            try {
                relocate(memory, abi, fp, services, observe);
            } catch (const ServicePending &service) {
                reached_rebuild = service.target == 0xbf050u;
            }
            check(reached_rebuild, "native relocation reached actual rebuild");
        };
        if (mode == "placement") {
            bool reached_factory = false;
            try {
                native_campaign_clone_selected_unnamed_tu15(memory, abi, fp, services, observe);
            } catch (const ServicePending &service) {
                reached_factory = service.target == 0xb9b70u;
            }
            check(reached_factory, "native selected clone reached its actual factory frame");
        } else if (mode == "birth" || mode == "markers" || mode == "position" || needs_basis || marker_return) {
            using Birth = NativeCampaignCloneBirthStageTu15;
            const auto result = native_campaign_clone_after_birth_tu15(memory, abi, fp, services, observe);
            check((result == Birth::allocation_failed) == (row.at("expected_stop") == stop), "factory return disposition");
            if (marker_return) {
                std::uint32_t reached{};
                try {
                    native_campaign_clone_attachment_markers_tu15(memory, abi, fp, services, observe);
                } catch (const ServicePending &service) {
                    reached = service.target;
                }
                check(reached == row.at("expected_stop") && markers == (mode == "marker_parent_return" ? 1u : 2u),
                    "immediate marker caller return");
            }
            if (mode == "markers" || needs_basis) {
                using Marker = NativeCampaignCloneMarkerStageTu15;
                const auto next = native_campaign_clone_attachment_markers_tu15(memory, abi, fp, services, observe);
                check((next == Marker::pose_basis_pending) == (row.at("expected_stop") != 0xbb300u), "pose branch");
                check(markers == 2u, "both native marker callees");
            }
            if (needs_basis) {
                using Basis = NativeCampaignCloneBasisStageTu15;
                const auto stage = native_campaign_clone_attachment_basis_tu15(memory, abi, fp, services, observe);
                check((stage == Basis::position_pending) == (mode == "basis" && row.at("expected_stop") == 0xb9460u),
                    "position or perpendicular tail");
                if (mode == "basis_perpendicular")
                    native_campaign_clone_attachment_perpendicular_tu15(NativeCampaignCloneBasisSpaceTu15::world_pose,
                        memory, abi, fp, services, observe);
            }
            if (mode == "position") {
                check_reaches_rebuild(native_campaign_clone_attach_unnamed_tu15);
                check(markers == 2u, "composed attachment uses both native marker callees");
            }
        } else if (mode == "link" || mode == "local_basis" || mode == "local_position") {
            using Link = NativeCampaignCloneLinkStageTu15;
            const auto stage = native_campaign_clone_attachment_link_tu15(memory, abi, fp, services, observe);
            check((stage == Link::local_basis_pending) == (row.at("expected_stop") != 0xbb1e5u),
                "link rejection or child-local basis call");
            if (mode != "link") {
                using Basis = NativeCampaignCloneBasisStageTu15;
                check(native_campaign_clone_attachment_local_basis_tu15(memory, abi, fp, services, observe) == Basis::position_pending,
                    "child-local basis prepares relocation");
            }
            if (mode == "local_position")
                check_reaches_rebuild(native_campaign_clone_attachment_local_position_tu15);
        } else if (mode == "wake" || mode == "refresh" || mode == "refresh_scale") {
            std::uint32_t reached = mode == "wake" ? 0xbf050u : 0xbb1e5u;
            try {
                const auto resume = mode == "wake" ? native_campaign_clone_attachment_wake_tu15 :
                    native_campaign_clone_attachment_after_refresh_tu15;
                resume(memory, abi, fp, services, observe);
                if (mode == "refresh_scale") {
                    native_campaign_clone_attachment_finish_tu15(memory, abi, fp, services, observe);
                    native_campaign_clone_scale_call_tu15(memory, abi, fp, services, observe);
                    reached = 0xb96b0u;
                }
            } catch (const ServicePending &service) {
                reached = service.target;
            }
            check(reached == row.at("expected_stop"), "real wake, node rebuild or contact boundary");
        } else if (mode == "finish") {
            native_campaign_clone_finish_tu15(memory, abi, fp, services, observe);
        } else if (mode == "scale_raw") {
            native_campaign_clone_scale_call_tu15(memory, abi, fp, services, observe);
            std::uint32_t boundary = 0;
            try {
                native_campaign_clone_scale_owner_tu15(memory, abi, fp, services, observe);
            } catch (const ServicePending &service) {
                boundary = service.target;
            }
            check(boundary == row.at("expected_stop"), "actual native scale service continuation");
        } else {
            native_campaign_clone_scale_call_tu15(memory, abi, fp, services, observe);
        }

        if (mode == "scale_store") {
            const auto &original = row.at("writes");
            check(stores.size() == 2u && stores[0] == store_from_original(original[0]) &&
                stores[1] == store_from_original(original[1]), "genuine scale call stack");
            NativeTu15ObjectScaleServices scale;
            bool reached_refresh = false;
            struct RefreshPending {};
            scale.refresh = [&](std::uint32_t object, auto &) {
                check(object == abi.gp[0], "original new weapon at rebuild");
                reached_refresh = true;
                throw RefreshPending{};
            };
            NativeTu15PhysicsFrameFp controls{abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr};
            std::vector<std::pair<std::uint32_t, std::vector<std::byte>>> writes;
            try {
                native_tu15_object_scale(memory, abi.gp[0], abi.xmm[3][0], 0, controls, scale,
                    [&](auto address, auto bytes) {
                        memory.write(address, bytes);
                        writes.emplace_back(address, std::vector<std::byte>(bytes.begin(), bytes.end()));
                    });
            } catch (const RefreshPending &) {
            }
            check(reached_refresh && writes.size() == 1u, "native scale reached actual rebuild frontier");
            const auto published = std::ranges::find_if(original, [](const auto &event) { return event.at("instruction") == 0xb96eau; });
            check(published != original.end() && writes[0].first == published->at("address") &&
                writes[0].second == decode(published->at("written")), "original scale publication");
            const auto &expected_fp = row.at("after_fp");
            check(controls.control_word == expected_fp[0] && controls.status == expected_fp[1] &&
                controls.mxcsr == expected_fp[2], "scale FP state");
        } else {
            check(abi.gp == row.at("boundary_gp").get<decltype(abi.gp)>(), "GP boundary");
            check(abi.xmm == row.at("returned_xmm").get<decltype(abi.xmm)>(), "SIMD boundary");
            const auto mask = row.at("flags_mask").get<unsigned>();
            check(((abi.eflags ^ row.at("returned_eflags").get<unsigned>()) & mask) == 0, "defined flags");
            const auto &after = row.at("after_fp");
            check(abi.floating_point->x87_control_word == after[0] && abi.x87_status == after[1] &&
                abi.floating_point->mxcsr == after[2], "FP controls and status");
            check(abi.x87_depth == row.at("live_x87").size(), "x87 depth");
            for (unsigned slot = 0; slot < abi.x87_depth; ++slot) {
                const auto bits = decode(row.at("live_x87")[slot]);
                check(!std::memcmp(&abi.x87[slot], bits.data(), bits.size()), "x87 retained value");
            }
            const auto &expected = row.at("writes");
            check(stores.size() == expected.size(), "ordered store count (native " + std::to_string(stores.size()) +
                ", original " + std::to_string(expected.size()) + ")");
            for (std::size_t index = 0; index < stores.size(); ++index)
                check(stores[index] == store_from_original(expected[index]), "ordered store " + std::to_string(index));
        }
        for (const auto &bank : row.at("banks")) {
            const auto base = bank.at("address").get<std::uint32_t>();
            if (mode != "scale_store" || base != stack_bank)
                check(memory.banks.at(base) == decode(bank.at("after")), "retained bank at " + std::to_string(base));
        }
    }
    std::cout << rows.size() << " native factory-return, attachment-marker, basis, relocation, hierarchy and scale comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
