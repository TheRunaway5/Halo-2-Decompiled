#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_legacy_virtual_alloc_wrapper.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#ifdef HALO2_TEST_LINK_LEGACY_VIRTUAL_ALLOC
#include "halo2/death_startup_runtime.hpp"
#include "halo2/physics_pool_startup_runtime.hpp"
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Stop {};

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> result;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        result.push_back(std::byte(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return result;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (auto value : bytes) {
        const auto number = std::to_integer<unsigned>(value);
        result += digits[number >> 4];
        result += digits[number & 15u];
    }
    return result;
}

Json run(const Json &row, SourcePhysicsContactImage image, std::string_view provider) {
    const auto &initial = row.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    const SourcePhysicsFactoryFloatingPoint fp{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.floating_point = fp;
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = unsigned(initial.at("x87_values").size());
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }
    Memory memory;
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex")))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const Word stop = row.at("exit_entry");
    Json instructions = Json::array(), writes = Json::array(), calls = Json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    const native_legacy_virtual_alloc_wrapper::Addresses addresses{image};
    const auto instruction = [&](Word pc) {
        if (pc == stop) throw Stop{};
        instructions.push_back(pc);
        if (row.contains("mutation") && row["mutation"]["site"] == pc) {
            for (const auto &word : row["mutation"]["words"])
                memory.put(word.at(0).get<Word>(), word.at(1).get<Word>());
        }
    };
    const auto route = [&](const SourcePhysicsContactRuntimeCall &call, auto &registers, auto set_flags) {
        if (call.tail) throw std::runtime_error("Wrong virtual allocation call form");
        calls.push_back({call.instruction, call.target, call.tail});
        instruction(call.target);
        const Word stack = registers[4];
        if (provider == "fixed" && call.instruction == 0x2d81d8u) {
            if (call.target != row.at("convert_status_target").get<Word>() ||
                memory.get(stack) != 0x2d81deu || memory.get(stack+4u) != row["allocate"]["eax"])
                throw std::runtime_error("Wrong native status conversion frame");
            const auto &reply = row.at("status");
            registers[0] = reply.at("eax");
            registers[1] = reply.at("ecx");
            registers[2] = reply.at("edx");
            set_flags(reply.at("flags").get<Word>());
            registers[4] += 8u;
            return;
        }
        const bool allocation = call.instruction == 0x33786fu;
        const auto &reply = row.at(allocation ? "allocate" : "status");
        if (allocation) {
            if (call.target != row.at("import_target").get<Word>() ||
                memory.get(stack) != addresses.continuation(0x33b3c5u) ||
                memory.get(stack+8u) != 0 || memory.get(stack+16u) != 0x101000u || memory.get(stack+20u) != 4u)
                throw std::runtime_error("Wrong virtual allocation import frame");
            w(memory, observe, call.target, memory.get(stack+4u), 4, reply.at("base").get<Word>());
            w(memory, observe, call.target, memory.get(stack+12u), 4, reply.at("size").get<Word>());
        } else if (call.instruction != 0x33787fu || call.target != addresses.status_target() ||
                   memory.get(stack) != addresses.continuation(0x33b3d4u) || memory.get(stack+4u) != registers[0]) {
            throw std::runtime_error("Wrong virtual allocation status frame");
        }
        registers[0] = reply.at("eax");
        registers[1] = reply.at("ecx");
        registers[2] = reply.at("edx");
        set_flags(reply.at("flags").get<Word>());
        registers[4] += allocation ? 24u : 8u;
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = instruction;
    services.required_owner = [&](auto &bank, const auto &call, auto &state, const auto &) {
        if (&bank != &memory) throw std::runtime_error("Wrong virtual allocation bank");
        route(call, state.gp, [&](Word flags) { state.eflags = (state.eflags & ~0x8d5u) | (flags & 0x8d5u); });
    };
    bool stopped = false;
    try {
#ifdef HALO2_TEST_LINK_LEGACY_VIRTUAL_ALLOC
        if (provider == "pool") {
            source_run_physics_pool_startup_runtime(memory, 0x33785cu, abi, image, fp, services, observe);
        } else if (provider == "fixed") {
            SourceUnitAnimationRuntimeAbi startup{};
            static_cast<SourcePhysicsContactRuntimeAbi &>(startup) = abi;
            SourceDeathWorldSchedulerServices joined;
            joined.runtime.instruction = instruction;
            joined.runtime.required_owner = [&](auto &m, const auto &call, auto &state, const auto &watch) {
                services.required_owner(m, call, state, watch);
            };
            try { source_run_death_startup_1_1(memory, 0x33785cu, startup, fp, joined, observe); }
            catch (...) { abi = startup; throw; }
            abi = startup;
        } else
#else
        (void)provider;
#endif
        {
            const physics_step_detail::FpScope environment{fp};
            WorldState state{memory, observe, services, image};
            state.load(abi);
            try {
                native_legacy_virtual_alloc_wrapper::run(state, image, [&](auto &child, Word target, Word site) {
                    route(SourcePhysicsContactRuntimeCall{site, target, false}, child.gp,
                          [&](Word flags) { child.flags.load(flags); });
                });
            } catch (...) {
                abi = state.save();
                throw;
            }
            abi = state.save();
        }
    } catch (const Stop &) { stopped = true; }
    if (stopped != (stop != row.at("return_address"))) throw std::runtime_error("Wrong virtual allocation endpoint");

    Json banks = Json::array(), x87 = Json::array(), xmm = Json::array();
    for (const auto &bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size()/2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane)
        x87.push_back(encode(std::as_bytes(std::span(&abi.x87[lane], 1)).first(10)));
    for (const auto &lane : abi.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"mxcsr", abi.floating_point->mxcsr},
            {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status},
            {"x87_tag", (1u << ((8u-abi.x87_depth)*2u))-1u}, {"x87_values", x87}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"calls", calls}, {"final_banks", banks}};
}
}

int main(int argc, char **argv) try {
    if (argc != 5) throw std::runtime_error("Supply image, provider, requests and output");
    const auto image = std::string_view(argv[1]) == "mappack11" ? SourcePhysicsContactImage::MapPack11
                                                                 : SourcePhysicsContactImage::TitleUpdate15;
    std::ifstream request(argv[3]);
    Json results = Json::array();
    for (const auto &row : Json::parse(request)) results.push_back(run(row, image, argv[2]));
    std::ofstream output(argv[4]);
    output << results.dump() << '\n';
    if (!output) throw std::runtime_error("Unable to save native virtual allocation observations");
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
