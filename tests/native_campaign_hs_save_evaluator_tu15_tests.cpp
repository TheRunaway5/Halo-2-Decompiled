#include "halo2/native_campaign_ai_save_safety_tu15.hpp"
#include "halo2/native_campaign_hs_save_evaluator_tu15.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <sys/wait.h>
#include <unistd.h>

namespace {
using namespace halo2;
using Json = nlohmann::json;

void expect(bool condition, std::string_view message) {
    if (!condition)
        throw std::runtime_error(std::string(message));
}

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> bytes;
    for (std::size_t n = 0; n < hex.size(); n += 2)
        bytes.push_back(std::byte(std::stoul(hex.substr(n, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2u);
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        hex.push_back(digits[value >> 4u]);
        hex.push_back(digits[value & 15u]);
    }
    return hex;
}

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    std::uint32_t owner(std::uint32_t address, std::size_t width) const {
        auto bank = banks.upper_bound(address);
        expect(bank != banks.begin(), "Missing save evaluator bank");
        --bank;
        expect(std::uint64_t(address - bank->first) + width <= bank->second.size(), "Retained save evaluator bank extent");
        return bank->first;
    }

    void read(std::uint32_t address, std::span<std::byte> target) const override {
        const auto base = owner(address, target.size());
        std::copy_n(banks.at(base).begin() + address - base, target.size(), target.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> source) override {
        const auto base = owner(address, source.size());
        std::ranges::copy(source, banks.at(base).begin() + address - base);
    }
};

void load_control_state(SourcePhysicsWorldRuntimeAbi &abi, const Json &fp) {
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{fp[0], fp[2]};
    abi.x87_status = fp[1];
}

Json live_stack(const SourcePhysicsWorldRuntimeAbi &abi) {
    auto values = Json::array();
    for (unsigned n = 0; n < abi.x87_depth; ++n)
        values.push_back(encode(std::as_bytes(std::span(&abi.x87[n], 1)).first(10u)));
    return values;
}

bool same_packet(const SourcePhysicsWorldRuntimeAbi &abi, const Json &reference, std::uint32_t flags_mask) {
    return abi.gp == reference.at("gp").get<decltype(abi.gp)>() &&
        abi.xmm == reference.at("xmm").get<decltype(abi.xmm)>() &&
        (abi.eflags & flags_mask) == (reference.at("eflags").get<std::uint32_t>() & flags_mask) &&
        Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr}) == reference.at("fp") &&
        live_stack(abi) == reference.at("live_x87");
}

SourcePhysicsContactRecordStore report_store(const Json &reference) {
    return {reference.at("instruction"), reference.at("address"), decode(reference.at("before")), decode(reference.at("written"))};
}

// Run the unmodified original 211DA0 from the native callback's actual
// packet and memory. This physical process exists only in this verifier.
void original_sink(Memory &memory, SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe,
    const std::filesystem::path &scratch, unsigned id) {
    const auto tag = std::to_string(id);
    const auto inputs = scratch / ("sink-" + tag + "-input.json");
    const auto outputs = scratch / ("sink-" + tag + "-output.json");
    auto banks = Json::array();
    for (const auto &[address, bytes] : memory.banks) {
        // These immutable pages are loaded from the original ELF image.
        if (address != 0x450000u && address != 0x46a000u)
            banks.push_back({{"address", address}, {"before", encode(bytes)}});
    }
    const auto controls = *abi.floating_point;
    const Json packet{{"id", id}, {"entry", 0x211da0u}, {"gameplay_entry", 0x211da0u}, {"return_pc", 0x2b392cu},
        {"banks", std::move(banks)}, {"gp", abi.gp}, {"eflags", abi.eflags}, {"initial_xmm", abi.xmm},
        {"before_fp", Json::array({controls.x87_control_word, abi.x87_status, controls.mxcsr})},
        {"live_x87", live_stack(abi)}};
    std::ofstream(inputs) << Json::array({packet});
    const auto observer = scratch / "observer";
    const auto reference = scratch / "reference";
    const auto metadata = scratch / "metadata.json";
    const auto pid = ::fork();
    expect(pid >= 0, "Could not start physical result sink");
    if (pid == 0) {
        ::execl(observer.c_str(), observer.c_str(), reference.c_str(), metadata.c_str(), inputs.c_str(),
            outputs.c_str(), static_cast<char *>(nullptr));
        ::_exit(127);
    }
    int status{};
    pid_t finished{};
    do {
        finished = ::waitpid(pid, &status, 0);
    } while (finished == -1 && errno == EINTR);
    expect(finished == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0, "Physical result sink failed");
    std::ifstream stream(outputs);
    const auto report = Json::parse(stream);
    const auto &result = report.at("cases").at(0);
    expect(report.at("instruction_patches").empty() && report.at("supplied_original_outcomes") == false &&
        result.at("completed") == true && result.at("live_x87_unchanged") == true &&
        result.at("pending_x87_temporaries") == 0, "Physical result sink return provenance");
    for (const auto &store : result.at("writes")) {
        const auto event = report_store(store);
        std::vector<std::byte> previous(event.before.size());
        memory.read(event.address, previous);
        expect(previous == event.before, "Physical result sink store preimage");
        memory.write(event.address, event.written);
        if (observe)
            observe(event);
    }
    for (const auto &bank : result.at("banks"))
        expect(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "Physical result sink memory journal");
    abi.gp = result.at("boundary_gp");
    abi.xmm = result.at("returned_xmm");
    abi.eflags = result.at("returned_eflags");
    load_control_state(abi, result.at("after_fp"));
}
} // namespace

int main(int argc, char **argv) try {
    expect(argc == 3, "Supply the save evaluator fixture and its owned physical reference directory");
    const std::filesystem::path scratch = argv[2];
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        const auto check = [&](bool condition, std::string_view aspect) {
            expect(condition, row.at("name").get<std::string>() + " differs in " + std::string(aspect));
        };
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto &before = row.at("before");
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = before.at("gp");
        abi.xmm = before.at("xmm");
        abi.eflags = before.at("eflags");
        load_control_state(abi, before.at("fp"));
        for (const auto &live : before.at("live_x87")) {
            const auto value = decode(live);
            std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
        }
        SourcePhysicsWorldRuntimeServices services;
        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto &store) { stores.push_back(store); };
        unsigned predicate_calls = 0;
        unsigned sink_calls = 0;
        services.required_owner = [&](auto &retained, const auto &call, auto &child, const auto &record) {
            check(&retained == &memory && !call.tail, "actual owner transport");
            if (call.instruction == 0x2b3918u && call.target == 0x22cb90u) {
                check(++predicate_calls == 1 && sink_calls == 0, "predicate owner order");
                const auto safe = native_campaign_ai_save_safety_tu15(retained, child, *child.floating_point, services, record);
                check(unsigned(safe) == row.at("expected"), "native predicate decision");
            } else if (call.instruction == 0x2b3927u && call.target == 0x211da0u) {
                check(++sink_calls == 1 && predicate_calls == 1, "result sink owner order");
                check(same_packet(child, row.at("sink"), ~0x10u), "genuine result-sink entry packet");
                original_sink(memory, child, record, scratch, row.at("id"));
            } else if (call.instruction == 0x1d2744u && call.target == 0xbbe00u) {
                check(native_weapon_effect_origin_tu15_bridge(retained, child, services, record, false), "native world-point child");
            } else if (call.instruction == 0x17a8bau && call.target == 0x17dce0u) {
                native_weapon_effect_iterator_tu15_run(retained, child.gp, child.eflags, services, record);
            } else {
                check(false, "unexpected child");
            }
        };
        native_campaign_hs_save_evaluator_tu15(memory, abi, services, observe);
        check(predicate_calls == 1 && sink_calls == 1, "one actual call to each immediate child");
        check(same_packet(abi, row.at("after"), ~0u), "complete dispatcher return packet");
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "final retained bank and stack bytes");
        const auto &expected = row.at("stores");
        check(stores.size() == expected.size(), "store count");
        for (std::size_t n = 0; n < stores.size(); ++n)
            check(stores[n] == report_store(expected[n]), "ordered source store " + std::to_string(n));
    }
    std::cout << rows.size() << " native evaluator returns matched with the composed native predicate and physical HS sink\n";
    return 0;
} catch (const std::exception &problem) {
    std::cerr << problem.what() << '\n';
    return 1;
}
