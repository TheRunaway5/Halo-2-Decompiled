#include "halo2/native_campaign_ai_save_actor_tu15.hpp"
#include "halo2/native_campaign_ai_save_timer_tu15.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;
constexpr std::uint32_t none = 0xffffffffu;
constexpr std::uint32_t diagnostic = 0x47c914u;

void expect(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> values;
    for (std::size_t n = 0; n < hex.size(); n += 2)
        values.push_back(std::byte(std::stoul(hex.substr(n, 2), nullptr, 16)));
    return values;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    std::uint32_t base(std::uint32_t address, std::size_t width) const {
        auto row = banks.upper_bound(address);
        expect(row != banks.begin(), "Missing save actor backing at " + std::to_string(address));
        --row;
        expect(std::uint64_t(address - row->first) + width <= row->second.size(),
            "Save actor aperture differs at " + std::to_string(address));
        return row->first;
    }

    void read(std::uint32_t address, std::span<std::byte> values) const override {
        const auto owner = base(address, values.size());
        std::copy_n(banks.at(owner).begin() + address - owner, values.size(), values.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> values) override {
        const auto owner = base(address, values.size());
        std::ranges::copy(values, banks.at(owner).begin() + address - owner);
    }
};

void raw_comparison(const Json &fixture, const Json &row) {
    const auto name = row.at("name").get<std::string>();
    const auto require = [&](bool condition, std::string_view property) {
        expect(condition, name + " differs in raw " + std::string(property));
    };
    const bool parent = row.at("entry") == 0x22cb90u;
    const auto &start = parent ? fixture.at("prefixes").at(std::to_string(row.at("id").get<unsigned>())) : row;
    Memory memory;
    memory.banks.emplace(0x46a000u, decode(fixture.at("constants")));
    for (const auto &bank : start.at("banks"))
        memory.banks.emplace(bank.at("address"), decode(bank.at(parent ? "after" : "before")));

    const auto &before = start.at(parent ? "after_fp" : "before_fp");
    const SourcePhysicsFactoryFloatingPoint controls{before[0], before[2]};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = start.at(parent ? "boundary_gp" : "gp");
    abi.eflags = start.at(parent ? "returned_eflags" : "eflags");
    abi.floating_point = controls;
    abi.x87_status = before[1];
    if (parent) {
        abi.xmm = start.at("returned_xmm");
    } else {
        const auto seed = 0x6b000000u + row.at("id").get<unsigned>() * 37u;
        for (unsigned lane = 0; lane < abi.xmm.size(); ++lane)
            for (unsigned word = 0; word < abi.xmm[lane].size(); ++word)
                abi.xmm[lane][word] = seed + lane * 4u + word;
    }
    for (const auto &live : row.at("live_x87")) {
        const auto value = decode(live);
        std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
    }
    std::vector<SourcePhysicsContactRecordStore> stores;
    const auto observe = [&](const auto &store) { stores.push_back(store); };
    SourcePhysicsWorldRuntimeServices services;
    unsigned world_points = 0;
    services.required_owner = [&](auto &retained, const auto &call, auto &child, const auto &record) {
        require(!call.tail && call.instruction == 0x1d2744u && call.target == 0xbbe00u, "point child identity");
        std::array<std::byte, 4> return_word{};
        retained.read(child.gp[4], return_word);
        require(std::ranges::equal(return_word, decode("49271d00")), "point child return word");
        require(native_weapon_effect_origin_tu15_bridge(retained, child, services, record, false), "native point owner");
        ++world_points;
    };
    if (parent) {
        using Stage = NativeCampaignAiSaveActorStageTu15;
        const auto result = native_campaign_ai_save_safety_actor_stage_tu15(memory, abi, controls, services, observe);
        require((result == Stage::actor_veto) == row.at("completed"), "caller disposition");
    } else {
        native_campaign_ai_save_actor_tu15(memory, abi, controls, services, observe);
    }
    const auto &expected = row.at("writes");
    const auto prefix_count = parent ? start.at("writes").size() : 0u;
    require(stores.size() + prefix_count == expected.size(), "ordered store count");
    unsigned expected_world_points = 0;
    for (std::size_t index = 0; index < stores.size(); ++index) {
        const auto &actual = stores[index];
        const auto &reference = expected[prefix_count + index];
        require(actual.instruction == reference.at("instruction") && actual.address == reference.at("address") &&
            actual.before == decode(reference.at("before")) && actual.written == decode(reference.at("written")),
            "ordered store " + std::to_string(index));
        expected_world_points += reference.at("instruction") == 0x1d2744u;
    }
    require(world_points == expected_world_points, "world point child count");
    require(abi.gp == row.at("boundary_gp").get<decltype(abi.gp)>(), "general registers");
    require(abi.xmm == row.at("returned_xmm").get<decltype(abi.xmm)>(), "SIMD registers");
    // The caller veto ends with XOR BL, whose auxiliary flag is undefined.
    const auto flags = parent && row.at("completed") == true ? ~0x10u : ~0u;
    require((abi.eflags & flags) == (row.at("returned_eflags").get<unsigned>() & flags), "defined flags");
    const auto &after = row.at("after_fp");
    require(abi.floating_point->x87_control_word == after[0] && abi.x87_status == after[1] &&
        abi.floating_point->mxcsr == after[2], "floating point controls and status");
    require(abi.x87_depth == row.at("live_x87").size(), "x87 depth");
    for (unsigned i = 0; i < abi.x87_depth; ++i) {
        const auto value = decode(row.at("live_x87")[i]);
        require(!std::memcmp(&abi.x87[i], value.data(), value.size()), "live x87 value");
    }
    for (const auto &bank : row.at("banks"))
        require(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "retained memory and stack");
}
} // namespace

int main(int argc, char **argv) try {
    expect(argc == 2, "Supply physical save actor fixture");
    std::ifstream stream(argv[1]);
    const auto fixture = Json::parse(stream);
    std::size_t comparisons = 0;
    for (const auto &row : fixture.at("cases")) {
        const auto name = row.at("name").get<std::string>();
        const auto require = [&](bool condition, std::string_view property) {
            expect(condition, name + " differs in " + std::string(property));
        };
        require(row.at("physical_verified") == true && row.at("live_x87_unchanged") == true, "physical reference");
        Memory memory;
        memory.banks.emplace(0x46a000u, decode(fixture.at("constants")));
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));

        const auto &before = row.at("before_fp");
        NativeTu15PhysicsFrameFp fp{before[0], before[1], before[2]};
        const auto depth = unsigned(row.at("live_x87").size());
        const bool parent = row.at("entry") == 0x22cb90u;
        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto &store) {
            if (store.address == diagnostic) stores.push_back(store);
        };
        if (parent) {
            SourcePhysicsWorldRuntimeAbi abi{};
            abi.gp = row.at("gp");
            abi.eflags = row.at("eflags");
            abi.x87_status = fp.status;
            for (const auto &live : row.at("live_x87")) {
                const auto value = decode(live);
                std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
            }
            const SourcePhysicsFactoryFloatingPoint controls{fp.control_word, fp.mxcsr};
            using Stage = NativeCampaignAiSaveSafetyStageTu15;
            require(native_campaign_ai_save_safety_timer_stage_tu15(memory, abi, controls, {}, observe) ==
                Stage::actor_safety_pending, "native timer to actor handoff");
            fp = {abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr};
        }
        const auto actor = native_campaign_ai_save_safety_actor_tu15(memory, fp, depth);
        require(actor.value_or(none) == row.at("expected_actor"), "first eligible actor datum");
        if (parent) {
            const auto selected = native_campaign_ai_publish_save_actor_veto_tu15(memory, actor, observe);
            require(selected.has_value() == row.at("completed"), "actor veto disposition");
            require(selected.value_or(none) == row.at("expected_diagnostic"), "diagnostic unit datum");
            std::size_t index = 0;
            for (const auto &expected : row.at("writes")) {
                if (expected.at("address") != diagnostic) continue;
                const auto &actual = stores.at(index++);
                require(actual.instruction == expected.at("instruction") && actual.before == decode(expected.at("before")) &&
                    actual.written == decode(expected.at("written")), "ordered diagnostic stores");
            }
            require(index == stores.size(), "diagnostic store count");
        }
        const auto &after = row.at("after_fp");
        require(fp.control_word == after[0] && fp.status == after[1] && fp.mxcsr == after[2], "FP state");
        const auto private_stack = row.at("gp")[4].get<std::uint32_t>() - 128u;
        for (const auto &bank : row.at("banks")) {
            const auto address = bank.at("address").get<std::uint32_t>();
            if (address != private_stack)
                require(memory.banks.at(address) == decode(bank.at("after")), "retained data bank");
        }
        raw_comparison(fixture, row);
        ++comparisons;
    }
    std::cout << comparisons << " typed and " << comparisons << " raw native actor provider and caller comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
