#include "halo2/native_campaign_save_projectile_tu15.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;

void expect(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> values;
    for (std::size_t index = 0; index < hex.size(); index += 2)
        values.push_back(std::byte(std::stoul(hex.substr(index, 2), nullptr, 16)));
    return values;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    std::uint32_t owner(std::uint32_t address, std::size_t width) const {
        auto row = banks.upper_bound(address);
        expect(row != banks.begin(), "Missing projectile bank at " + std::to_string(address));
        --row;
        expect(std::uint64_t(address - row->first) + width <= row->second.size(),
            "Projectile bank extent differs at " + std::to_string(address));
        return row->first;
    }

    void read(std::uint32_t address, std::span<std::byte> values) const override {
        const auto base = owner(address, values.size());
        std::copy_n(banks.at(base).begin() + address - base, values.size(), values.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> values) override {
        const auto base = owner(address, values.size());
        std::ranges::copy(values, banks.at(base).begin() + address - base);
    }
};
} // namespace

int main(int argc, char **argv) try {
    expect(argc == 2, "Supply physical projectile comparisons");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        const auto name = row.at("name").get<std::string>();
        const auto check = [&](bool condition, std::string_view property) {
            expect(condition, name + " differs in " + std::string(property));
        };
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto &before = row.at("before");
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = before.at("gp");
        abi.xmm = before.at("xmm");
        abi.eflags = before.at("eflags");
        const auto &before_fp = before.at("fp");
        const SourcePhysicsFactoryFloatingPoint controls{before_fp[0], before_fp[2]};
        abi.floating_point = controls;
        abi.x87_status = before_fp[1];
        for (const auto &live : before.at("live_x87")) {
            const auto value = decode(live);
            std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
        }
        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto &store) { stores.push_back(store); };
        const bool direct = row.at("direct");
        const bool veto = row.at("veto");
        if (direct) {
            native_campaign_save_projectile_tu15(memory, abi, controls, {}, observe);
            check((abi.gp[0] & 255u) == unsigned(veto), "provider result");
        } else {
            using Stage = NativeCampaignSaveProjectileStageTu15;
            const auto result = native_campaign_save_projectile_stage_tu15(memory, abi, controls, {}, observe);
            check((result == Stage::projectile_veto) == veto, "parent continuation");
        }

        check(abi.gp == row.at("expected_gp").get<decltype(abi.gp)>(), "GP ABI");
        check(abi.xmm == row.at("expected_xmm").get<decltype(abi.xmm)>(), "SSE ABI");
        // The provider's final ADD defines AF. The parent ends with TEST/XOR,
        // whose AF is undefined on both the early return and continuation.
        const auto flags = direct ? ~0u : ~0x10u;
        check((abi.eflags & flags) == (row.at("expected_eflags").get<unsigned>() & flags), "defined EFLAGS");
        const auto &fp = row.at("expected_fp");
        check(abi.floating_point->x87_control_word == fp[0] && abi.x87_status == fp[1] &&
            abi.floating_point->mxcsr == fp[2], "FP state");
        check(abi.x87_depth == before.at("live_x87").size(), "retained x87 count");
        for (unsigned i = 0; i < abi.x87_depth; ++i) {
            const auto value = decode(before.at("live_x87")[i]);
            check(!std::memcmp(&abi.x87[i], value.data(), value.size()), "retained x87 value");
        }
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "retained bank and stack bytes");
        const auto &expected = row.at("stores");
        check(stores.size() == expected.size(), "store count");
        for (std::size_t i = 0; i < stores.size(); ++i) {
            const auto &actual = stores[i];
            const auto &reference = expected[i];
            check(actual.instruction == reference.at("instruction") && actual.address == reference.at("address") &&
                actual.before == decode(reference.at("before")) && actual.written == decode(reference.at("written")),
                "ordered store " + std::to_string(i));
        }
    }
    std::cout << rows.size() << " native projectile provider/parent comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
