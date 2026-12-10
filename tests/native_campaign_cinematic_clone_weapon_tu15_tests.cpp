#include "halo2/native_campaign_cinematic_clone_weapon_tu15.hpp"
#include "halo2/native_object_factory_core_tu15.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;
constexpr std::uint32_t placement_base = 0x3300000u;

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < hex.size(); index += 2u)
        bytes.push_back(std::byte(std::stoul(hex.substr(index, 2u), nullptr, 16)));
    return bytes;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    void read(std::uint32_t address, std::span<std::byte> target) const override {
        auto region = banks.upper_bound(address);
        if (region == banks.begin())
            throw std::runtime_error("Missing cinematic clone memory");
        --region;
        if (std::uint64_t(address - region->first) + target.size() > region->second.size())
            throw std::runtime_error("Cinematic clone memory extent differs");
        std::copy_n(region->second.begin() + (address - region->first), target.size(), target.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        if (auto placement = banks.find(placement_base); placement != banks.end() && address >= placement_base &&
                std::uint64_t(address - placement_base) + bytes.size() <= placement->second.size()) {
            std::ranges::copy(bytes, placement->second.begin() + (address - placement_base));
            return;
        }
        throw std::runtime_error("Cinematic weapon selection unexpectedly mutated retained memory");
    }
};
}

int main(int argc, char **argv) try {
    if (argc != 2)
        throw std::runtime_error("Supply the paired physical cinematic clone selection fixture");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto source = row.at("mcc") == true ? NativeCampaignCinematicCloneSource::mcc_pc
                                                  : NativeCampaignCinematicCloneSource::title_update_15;
        const auto request = native_campaign_cinematic_clone_weapon_request_tu15(memory, source,
            row.at("parent"), row.at("parent_marker"), row.at("child_marker"));
        const auto &expected = row.at("expected");
        if (request.has_value() == expected.is_null() ||
            (request && (request->definition != expected || request->parent != row.at("parent") ||
                request->parent_marker != row.at("parent_marker") || request->child_marker != row.at("child_marker"))))
            throw std::runtime_error(row.at("name").get<std::string>() + " differs from original cinematic weapon selection");
        const auto &placement = row.at("placement");
        if (!placement.is_null()) {
            auto &addressed = memory.banks[placement_base];
            addressed.assign(0xc4u, std::byte{0x93});
            native_object_factory_tu15::placement_data_new(memory, placement_base, request->definition, request->parent, 0);
            if (addressed != decode(placement))
                throw std::runtime_error(row.at("name").get<std::string>() + " differs from the original Xbox placement record");
        }
    }
    std::cout << rows.size() << " native cinematic weapon selections and Xbox placement records matched original execution\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
