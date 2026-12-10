#include "halo2/native_campaign_cinematic_clone_physics_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_interpolation_tu15.hpp"
#include "halo2/native_campaign_checkpoint_prepare_physics_tu15.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2u)
        bytes.push_back(std::byte(std::stoul(hex.substr(i, 2u), nullptr, 16)));
    return bytes;
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string output;
    for (const auto byte : bytes) {
        const auto bits = std::to_integer<unsigned>(byte);
        output.push_back(digits[bits >> 4u]);
        output.push_back(digits[bits & 15u]);
    }
    return output;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    std::uint32_t base(std::uint32_t address, std::size_t width) const {
        auto it = banks.upper_bound(address);
        if (it != banks.begin()) {
            --it;
            if (std::uint64_t(address - it->first) + width <= it->second.size()) return it->first;
        }
        throw std::runtime_error("Clone physics entered an unmapped bank");
    }
    void read(std::uint32_t address, std::span<std::byte> output) const override {
        const auto at = base(address, output.size());
        std::copy_n(banks.at(at).begin() + (address - at), output.size(), output.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> input) override {
        const auto at = base(address, input.size());
        std::ranges::copy(input, banks.at(at).begin() + (address - at));
    }
};
struct Boundary {};

void compare(const Json &row) {
    const auto check = [&](bool good, const char *part) {
        if (!good) throw std::runtime_error(row.at("name").get<std::string>() + " differs in " + part);
    };
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank.at(0), decode(bank.at(1)));
    const auto &initial = row.at("before");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("flags");
    abi.x87_status = initial.at("fp").at(1);
    const SourcePhysicsFactoryFloatingPoint fp{initial.at("fp").at(0), initial.at("fp").at(2)};
    abi.floating_point = fp;
    const auto xmm = decode(initial.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    Json writes = Json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        writes.push_back(Json::array({store.instruction, store.address, hex(store.written)}));
    };
    SourcePhysicsWorldRuntimeServices services;
    Json calls = Json::array();
    const bool stop_at_pressure = row.at("pressure_boundary");
    services.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &record) {
        calls.push_back(Json::array({call.instruction, call.target}));
        if (stop_at_pressure) throw Boundary{};
        check(native_tu15_clone_object_physics_maintenance(bank, call, child, fp, services, record),
            "active original memory pressure or dirty gate owner");
    };
    bool reached_boundary = false;
    try {
        const SourcePhysicsContactRuntimeCall call{row.at("caller"), row.at("target"), false};
        check(native_campaign_clone_scale_zero_time_interpolation_tu15(memory, call, abi, fp, services, observe) ||
            native_campaign_clone_weapon_physics_owner_tu15(memory, call, abi, fp, services, observe), "owner admission");
    } catch (const Boundary &) {
        reached_boundary = true;
    }
    check(reached_boundary == stop_at_pressure, "pressure disposition");
    check(calls == row.at("maintenance_calls"), "ordered nested maintenance owners");
    const auto &after = row.at("after");
    check(abi.gp == after.at("gp").get<decltype(abi.gp)>(), "registers");
    check(((abi.eflags ^ after.at("flags").get<std::uint32_t>()) & row.at("flag_mask").get<std::uint32_t>()) == 0,
        "defined flags");
    check(abi.x87_status == after.at("fp").at(1).get<std::uint16_t>() &&
        abi.floating_point->x87_control_word == after.at("fp").at(0).get<std::uint16_t>() &&
        abi.floating_point->mxcsr == after.at("fp").at(2).get<std::uint32_t>() &&
        hex(std::as_bytes(std::span(abi.xmm))) == after.at("xmm").get<std::string>(), "floating-point state");
    check(writes == row.at("stores"), "ordered stores");
    for (const auto &bank : row.at("retained"))
        check(memory.banks.at(bank.at(0)) == decode(bank.at(1)), "the retained memory banks");
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream file(argv[1]);
    const auto rows = Json::parse(file);
    for (const auto &row : rows) compare(row);
    std::cout << rows.size() << " original clone weapon physics and interpolation cases matched\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
