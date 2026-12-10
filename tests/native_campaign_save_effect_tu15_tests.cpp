#include "halo2/native_campaign_save_effect_tu15.hpp"
#include "halo2/native_campaign_save_effect_entry_tu15.hpp"
#include "halo2/native_campaign_save_effect_loop_tu15.hpp"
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
    bool read_only = true;

    std::uint32_t owner(std::uint32_t address, std::size_t extent) const {
        auto bank = banks.upper_bound(address);
        expect(bank != banks.begin(), "Missing effect storage at " + std::to_string(address));
        --bank;
        const auto offset = address - bank->first;
        expect(std::uint64_t(offset) + extent <= bank->second.size(),
            "Effect bank extent differs at " + std::to_string(address) + " width " + std::to_string(extent));
        return bank->first;
    }

    void read(std::uint32_t address, std::span<std::byte> out) const override {
        const auto base = owner(address, out.size());
        std::copy_n(banks.at(base).begin() + address - base, out.size(), out.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> values) override {
        expect(!read_only, "Typed save effect selector modified retained storage");
        const auto base = owner(address, values.size());
        std::ranges::copy(values, banks.at(base).begin() + address - base);
    }
};

void check_raw(const Json &row, const std::string &constants, bool whole_effect = false) {
    const auto name = row.at("name").get<std::string>();
    const auto check = [&](bool condition, std::string_view property) {
        expect(condition, name + " differs in " + std::string(property));
    };
    Memory memory;
    memory.read_only = false;
    memory.banks.emplace(0x46a000u, decode(constants));
    for (const auto &bank : row.at("banks"))
        memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("before_gp");
    abi.xmm = row.at("before_xmm");
    abi.eflags = row.at("before_eflags");
    const auto &before = row.at("before_fp");
    const SourcePhysicsFactoryFloatingPoint fp{before[0], before[2]};
    abi.floating_point = fp;
    abi.x87_status = before[1];
    for (const auto &value : row.at("live_x87")) {
        const auto bytes = decode(value);
        std::memcpy(&abi.x87.at(abi.x87_depth++), bytes.data(), bytes.size());
    }

    std::vector<SourcePhysicsContactRecordStore> stores;
    const auto observe = [&](const auto &store) { stores.push_back(store); };
    const bool populated = !whole_effect && row.at("populated").get<bool>();
    if (whole_effect) {
        using Stage = NativeCampaignSaveEffectStageTu15;
        SourcePhysicsWorldRuntimeServices services;
        std::size_t calls = 0;
        services.required_owner = [&](auto &retained, const auto &call, auto &child, const auto &record) {
            check(call.instruction == 0x17a8bau && call.target == 0x17dce0u && !call.tail,
                "actual encoded location owner");
            ++calls;
            native_weapon_effect_iterator_tu15_run(retained, child.gp, child.eflags, services, record);
        };
        const auto stage = native_campaign_save_effect_stage_tu15(memory, abi, fp, services, observe);
        check((stage == Stage::effect_veto) == row.at("expected"), "native raw veto or next phase");
        check(calls == row.at("location_calls"), "native location iterator call count");
    } else {
        using Stage = NativeCampaignSaveEffectEntryTu15;
        const auto stage = native_campaign_save_effect_entry_tu15(memory, abi, fp, {}, observe);
        check((stage == Stage::effect_loop_pending) == populated, "native raw continuation");
    }
    check(abi.gp == row.at("after_gp").get<decltype(abi.gp)>(), "GP ABI");
    check(abi.xmm == row.at("after_xmm").get<decltype(abi.xmm)>(), "SSE ABI");
    const auto mask = populated ? ~0u : ~0x10u;
    check((abi.eflags & mask) == (row.at("after_eflags").get<unsigned>() & mask), "defined EFLAGS");
    const auto &after = row.at("after_fp");
    check(abi.floating_point->x87_control_word == after[0] && abi.x87_status == after[1] &&
        abi.floating_point->mxcsr == after[2], "FP state");
    check(abi.x87_depth == row.at("live_x87").size(), "retained x87 count");
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto encoded = decode(row.at("live_x87")[lane]);
        check(!std::memcmp(&abi.x87.at(lane), encoded.data(), encoded.size()), "retained x87 value");
    }
    for (const auto &bank : row.at("banks"))
        check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "retained bank including frame");
    const auto &expected = row.at("stores");
    check(stores.size() == expected.size(), "store count");
    for (std::size_t index = 0; index < stores.size(); ++index) {
        const auto &store = stores[index];
        const auto &original = expected[index];
        check(store.instruction == original.at("instruction") && store.address == original.at("address") &&
            store.before == decode(original.at("before")) && store.written == decode(original.at("written")),
            "ordered caller and effect stores");
    }
}
} // namespace

int main(int argc, char **argv) try {
    expect(argc == 2, "Supply physical save effect comparisons");
    std::ifstream input(argv[1]);
    const auto fixture = Json::parse(input);
    std::size_t cases = 0;
    for (const auto &row : fixture.at("cases")) {
        const auto name = row.at("name").get<std::string>();
        const auto check = [&](bool condition, std::string_view property) {
            expect(condition, name + " differs in " + std::string(property));
        };
        Memory memory;
        memory.banks.emplace(0x46a000u, decode(fixture.at("constants")));
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto &before = row.at("before_fp");
        NativeTu15PhysicsFrameFp fp{before[0], before[1], before[2]};
        const bool veto = native_campaign_save_effect_veto_tu15(memory, fp);
        check(veto == row.at("expected"), "effect safety veto");
        const auto &after = row.at("after_fp");
        check(fp.control_word == after[0] && fp.status == after[1] && fp.mxcsr == after[2], "FP controls and state");
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "retained bank and diagnostic");
        ++cases;
    }
    std::cout << cases << " native world effect safety comparisons passed\n";
    const auto &constants = fixture.at("constants").get_ref<const std::string &>();
    for (const auto &row : fixture.at("raw_cases"))
        check_raw(row, constants);
    std::cout << fixture.at("raw_cases").size() << " native effect raw-entry comparisons passed\n";
    for (const auto &row : fixture.at("whole_raw_cases"))
        check_raw(row, constants, true);
    std::cout << fixture.at("whole_raw_cases").size() << " native effect caller comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
