#include "halo2/native_object_factory_birth_tu15.hpp"
#include "halo2/native_object_factory_weapon_tu15.hpp"
#include "halo2/native_tu15_object_scale.hpp"
#if defined(HALO2_COMPARE_CARBINE_FULL)
#include "halo2/native_object_factory_attachments_tu15.hpp"
#include "halo2/native_object_factory_services_tu15.hpp"
#endif

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;
namespace factory = native_object_factory_tu15;
constexpr std::uint32_t data_base = 0x1000000u;
constexpr std::uint32_t stack_base = 0x200df00u;

std::vector<std::byte> unhex(const std::string &value) {
    std::vector<std::byte> bytes;
    for (std::size_t at = 0; at < value.size(); at += 2u)
        bytes.push_back(std::byte(std::stoul(value.substr(at, 2u), nullptr, 16)));
    return bytes;
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string output;
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        output.push_back(digits[value >> 4u]);
        output.push_back(digits[value & 15u]);
    }
    return output;
}

void check(bool test, const char *reason) {
    if (!test) throw std::runtime_error(reason);
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    Json writes = Json::array();

    std::uint32_t owner(std::uint32_t address, std::size_t bytes) const {
        auto at = banks.upper_bound(address);
        if (at != banks.begin()) {
            --at;
            if (std::uint64_t(address - at->first) + bytes <= at->second.size()) return at->first;
        }
        throw std::runtime_error("Unmapped Carbine factory data at " + std::to_string(address));
    }

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        const auto base = owner(address, output.size());
        std::copy_n(banks.at(base).begin() + (address - base), output.size(), output.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        const auto base = owner(address, input.size());
        std::ranges::copy(input, banks.at(base).begin() + (address - base));
        if (base != stack_base) writes.push_back(Json::array({address, hex(input)}));
    }
};

struct NodeRebuildPending {};
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto row = Json::parse(input);
    Memory memory;
    for (const auto &bank : row.at("banks"))
        memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    for (const auto &region : row.at("canonical_regions")) {
        auto &bytes = memory.banks[region.at("address").get<std::uint32_t>()];
        bytes.resize(region.at("bytes"));
        std::ifstream backing(region.at("path").get<std::string>(), std::ios::binary);
        check(bool(backing.read(reinterpret_cast<char *>(bytes.data()), bytes.size())),
            "Missing canonical cache bytes for the original factory input");
    }
    const auto &gold = row.at("original");
    const auto &factory_entry = gold.at("factory_entry");
    const SourcePhysicsFactoryFloatingPoint controls{factory_entry.at("fp").at(0), factory_entry.at("fp").at(2)};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = factory_entry.at("gp");
    abi.eflags = factory_entry.at("flags");
    abi.floating_point = controls;
#if defined(HALO2_COMPARE_CARBINE_FULL)
    const factory::ObjectFunctionNamespace function_names(true);
    const factory::weapon_animation::QueryNamespace animation_names(true);
    const auto services = factory::native_object_factory_services(controls.x87_control_word, controls.mxcsr);
    factory::object_new_at_cinematic_clone_call(memory, abi, services);
    check(abi.gp[0] == gold.at("child"), "Carbine factory returned a different allocation datum");
    const auto returned = gold.at("returned_gp").get<decltype(abi.gp)>();
    for (const auto index : {0u, 3u, 4u, 5u, 6u, 7u})
        check(abi.gp[index] == returned[index], "Carbine factory returned a different source stack or nonvolatile register");
#else
    factory::ObjectFactoryServices services;
    services.construct[0xfa820u] = [&](auto &bank, auto object, auto, auto) {
        check(object == gold.at("child"), "Item constructor received a different allocation datum");
        const factory::ItemScaleService scale = [&](auto owner, auto value, auto seconds) {
            check(owner == object && value == gold.at("item_scale") && seconds == 0u,
                "Item scale received a different object, value or time");
            NativeTu15ObjectScaleServices scale_services;
            scale_services.refresh = [&](auto changed, auto &) {
                check(changed == owner, "Node rebuild received a different created item");
                throw NodeRebuildPending{};
            };
            NativeTu15PhysicsFrameFp fp{controls.x87_control_word, abi.x87_status, controls.mxcsr};
            native_tu15_object_scale(bank, owner, value, seconds, fp, scale_services);
        };
        return factory::item_new(bank, object, {controls.x87_control_word, controls.mxcsr}, scale);
    };
    bool reached_rebuild = false;
    try {
        factory::object_new_at_cinematic_clone_call(memory, abi, services);
    } catch (const NodeRebuildPending &) {
        reached_rebuild = true;
    }
    check(reached_rebuild, "Positive native Carbine missed the genuine item node rebuild");
#endif
    const auto &stores = gold.at("stores");
    std::size_t index = 0;
    while (index < stores.size() && index < memory.writes.size() &&
            memory.writes.at(index) == Json::array({stores.at(index).at(1), stores.at(index).at(2)})) ++index;
    if (index != stores.size() || index != memory.writes.size())
        throw std::runtime_error("Carbine factory ordered store " + std::to_string(index) + ", original " +
            (index < stores.size() ? stores.at(index).dump() : "end") + ", native " +
            (index < memory.writes.size() ? memory.writes.at(index).dump() : "end"));
    check(memory.banks.at(data_base) == unhex(gold.at("retained")), "Carbine factory retained data differs");
    std::cout << stores.size() << " positive Carbine factory and item scale writes matched through "
              << row.at("stop").get<std::string>() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
