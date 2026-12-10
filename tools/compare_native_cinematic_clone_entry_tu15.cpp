#include "halo2/native_campaign_cinematic_clone_bind_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;
using physics_step_detail::r;
constexpr std::uint32_t entry_sp = 0x200f000u;
constexpr std::uint32_t stack_base = entry_sp - 0x400u;

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < hex.size(); index += 2u)
        bytes.push_back(std::byte(std::stoul(hex.substr(index, 2u), nullptr, 16)));
    return bytes;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        auto owner = banks.upper_bound(address);
        if (owner == banks.begin()) throw std::runtime_error("Clone entry read has no owner");
        --owner;
        const auto offset = address - owner->first;
        if (std::uint64_t(offset) + output.size() > owner->second.size())
            throw std::runtime_error("Clone entry read escapes its owner");
        std::copy_n(owner->second.begin() + offset, output.size(), output.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        auto &bytes = banks.at(stack_base);
        if (address < stack_base || std::uint64_t(address - stack_base) + input.size() > bytes.size())
            throw std::runtime_error("Clone selection published outside its original call stack");
        std::ranges::copy(input, bytes.begin() + (address - stack_base));
    }
};

struct FactoryPending {};

void compare(const Json &row) {
    const auto check = [&](bool valid, const char *part) {
        if (!valid) throw std::runtime_error(row.at("name").get<std::string>() + " differs in " + part);
    };
    Memory memory;
    for (const auto &bank : row.at("banks"))
        memory.banks.emplace(bank.at(0), decode(bank.at(1)));
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("initial_gp");
    abi.eflags = row.at("initial_flags");
    const auto &raw_fp = row.at("initial_fp");
    const SourcePhysicsFactoryFloatingPoint controls{raw_fp.at(0), raw_fp.at(2)};
    abi.floating_point = controls;
    abi.x87_status = raw_fp.at(1);
    const auto xmm = decode(row.at("initial_xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());

    const auto &definition = row.at("expected_definition");
    const auto name = row.at("source").get<std::string>();
    const auto source = name == "mcc_pc" ? NativeCampaignCinematicCloneSource::mcc_pc :
        name == "prepared_mcc_tu15" ? NativeCampaignCinematicCloneSource::prepared_mcc_tu15 :
        NativeCampaignCinematicCloneSource::title_update_15;
    const bool compare_tu15_frame = source != NativeCampaignCinematicCloneSource::mcc_pc;
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &) {
        check(call.instruction == 0x13f037u && call.target == 0xb9b70u && !call.tail,
            "the genuine selected factory call");
        check(child.gp[4] == entry_sp - 0xf0u && r(bank, child.gp[4], 4u) == 0x13f03cu,
            "the original B9B70 stack and return");
        const auto request = r(bank, child.gp[4] + 4u, 4u);
        check(request == child.gp[6] && request == child.gp[4] + 0x2cu &&
            r(bank, request, 4u) == definition && r(bank, request + 0x60u, 4u) == row.at("parent"),
            "the chosen weapon and parent passed to B9B70");
        if (compare_tu15_frame) {
            const auto expected = decode(row.at("placement"));
            std::vector<std::byte> actual(expected.size());
            bank.read(request, actual);
            check(actual == expected, "the physically observed placement bytes");
        }
        throw FactoryPending{};
    };
    bool reached_factory = false;
    try {
        check(!native_campaign_clone_weapon_unnamed_tu15(memory, abi, controls, source, services),
            "the void path with no created weapon");
    } catch (const FactoryPending &) {
        reached_factory = true;
    }
    check(reached_factory == !definition.is_null(), "the selection disposition");
    const auto registers = row.at("original_gp").get<decltype(abi.gp)>();
    if (reached_factory) {
        const auto initial = row.at("initial_gp").get<decltype(abi.gp)>();
        constexpr std::array save_order{5u, 3u, 6u, 7u};
        for (unsigned index = 0; index < save_order.size(); ++index)
            check(r(memory, abi.gp[4] + 8u + index * 4u, 4u) == initial[save_order[index]],
                "saved nonvolatile registers at the selected factory entry");
        if (compare_tu15_frame) {
            for (auto index : {0u, 1u, 2u, 4u, 6u, 7u})
                check(abi.gp[index] == registers[index], "original consumed factory registers");
        }
    } else {
        check(abi.gp[4] == entry_sp + 16u, "the balanced 13ED30 return");
        if (compare_tu15_frame)
            for (auto index : {0u, 3u, 4u, 5u, 6u, 7u})
                check(abi.gp[index] == registers[index], "original result and nonvolatile registers");
    }
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream file(argv[1]);
    const auto rows = Json::parse(file);
    for (const auto &row : rows) compare(row);
    std::cout << rows.size() << " native clone entries matched their original selection or factory frame\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
